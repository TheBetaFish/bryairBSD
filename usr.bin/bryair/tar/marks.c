/* SPDX-License-Identifier: 0BSD */
/* What FreeBSD knows about files besides the usual: flags such as "uchg", lists of who
 * may do what (ACLs), and attributes with any name */
#include <sys/param.h>
#include <sys/acl.h>
#include <sys/extattr.h>

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdlib.h>
#include <unistd.h>

#include "archive.h"

static const struct {
	int space;
	const char *name;
} spaces[] = {
	{ EXTATTR_NAMESPACE_USER, "user." }, { EXTATTR_NAMESPACE_SYSTEM, "system." }
};

static void
notes_read(int fd, struct entry *e)
{
	for (size_t i = 0; i < KNOWN(spaces); i++) {
		ssize_t n = extattr_list_fd(fd, spaces[i].space, NULL, 0);
		uint8_t *list;

		if (n <= 0)
			continue;
		list = get((size_t)n);
		n = extattr_list_fd(fd, spaces[i].space, list, (size_t)n);
		/* Each has its length in front. */
		for (ssize_t at = 0; at < n; at += 1 + list[at]) {
			char *name = copy_n((char *)list + at + 1, list[at]), *full;
			ssize_t size = extattr_get_fd(fd, spaces[i].space, name,
			    NULL, 0);
			uint8_t *value;

			/* ACLs have a place of their own. */
			if (size >= 0 && strncmp(name, "posix1e.", 8) &&
			    strncmp(name, "nfs4.", 5)) {
				value = get((size_t)size + 1);
				size = extattr_get_fd(fd, spaces[i].space, name,
				    value, (size_t)size);
				full = text("%s%s", spaces[i].name, name);
				if (size >= 0)
					entry_note(e, full, value, (size_t)size);
				free(full);
				free(value);
			}
			free(name);
		}
		free(list);
	}
}

static void
acls_read(int fd, const struct stat *st, struct entry *e)
{
	static const struct { int test, kind; acl_type_t type; } kinds[] = {
		{ _PC_ACL_NFS4, ACL_NFS4, ACL_TYPE_NFS4 },
		{ _PC_ACL_EXTENDED, ACL_ACCESS, ACL_TYPE_ACCESS },
		{ _PC_ACL_EXTENDED, ACL_DEFAULT, ACL_TYPE_DEFAULT }
	};

	for (size_t i = 0; i < KNOWN(kinds); i++) {
		acl_t acl;
		acl_entry_t one;
		char *s, *to;
		int trivial = 0;

		if (kinds[i].kind == ACL_DEFAULT && !S_ISDIR(st->st_mode))
			continue;
		if (fpathconf(fd, kinds[i].test) <= 0)
			continue;
		if (!(acl = acl_get_fd_np(fd, kinds[i].type)))
			continue;
		if (kinds[i].kind == ACL_DEFAULT)
			trivial = acl_get_entry(acl, ACL_FIRST_ENTRY, &one) != 1;
		else
			(void)acl_is_trivial_np(acl, &trivial);
		if (!trivial && (s = acl_to_text_np(acl, NULL, ACL_TEXT_APPEND_ID))) {
			/* In an archive, they're in one line without blanks. */
			to = e->acl[kinds[i].kind] = get(strlen(s) + 1);
			for (const char *p = s; *p; p++) {
				if (*p == '#')
					p += strcspn(p, "\n");
				if (!*p)
					break;
				if (*p == '\n') {
					if (p[1])
						*to++ = ',';
				} else if (*p != ' ' && *p != '\t')
					*to++ = *p;
			}
			(void)acl_free(s);
		}
		(void)acl_free(acl);
	}
}

void
marks_read(int fd, const struct stat *st, struct entry *e, const struct walk *w)
{
	if (w->notes)
		notes_read(fd, e);
	if (w->acls)
		acls_read(fd, st, e);
	if (w->fflags && st->st_flags) {
		char *s = fflagstostr(st->st_flags);

		if (s && *s)
			e->fflags = copy(s);
		free(s);
	}
}

/* "user:joe:rwx:1001" has his number in case there's no joe here. */
static char *
acl_lines(const char *s, bool nfs4)
{
	char *out = get(strlen(s) + 2), *to = out;
	char *all = copy(s), *rest = all, *one;

	while ((one = strsep(&rest, ",\n"))) {
		char *field[7] = { 0 }, *p = one;
		int n = 0, id = nfs4 ? 5 : 3;

		while (n < 7 && (field[n] = strsep(&p, ":")))
			n++;
		if (n < 3)
			continue;
		if (n > id && *field[1]) {
			bool user = *field[0] == 'u';
			int found = user ? getpwnam(field[1]) != NULL :
			    getgrnam(field[1]) != NULL;

			if (!found)
				field[1] = field[id];
			n = id;
		}
		for (int i = 0; i < n && i < id; i++) {
			if (i)
				*to++ = ':';
			to = stpcpy(to, field[i]);
		}
		*to++ = '\n';
	}
	*to = '\0';
	free(all);
	return out;
}

const char *
marks_write(int fd, const struct entry *e, const struct extract *x)
{
	static const acl_type_t types[ACL_KINDS] = { ACL_TYPE_ACCESS, ACL_TYPE_DEFAULT,
	    ACL_TYPE_NFS4 };
	const char *bad = NULL;

	for (const struct note *n = x->notes ? e->notes : NULL; n; n = n->next)
		for (size_t i = 0; i < KNOWN(spaces); i++) {
			size_t k = strlen(spaces[i].name);

			if (!strncmp(n->name, spaces[i].name, k) &&
			    extattr_set_fd(fd, spaces[i].space, n->name + k, n->p,
			    n->n) != (ssize_t)n->n && errno != EOPNOTSUPP)
				bad = "not all of its attributes could be set";
		}
	for (int i = 0; i < ACL_KINDS && x->acls; i++) {
		acl_t acl;
		char *s;

		if (!e->acl[i])
			continue;
		s = acl_lines(e->acl[i], i == ACL_NFS4);
		acl = acl_from_text(s);
		free(s);
		if (!acl || (acl_set_fd_np(fd, acl, types[i]) && errno != EOPNOTSUPP &&
		    errno != EINVAL))
			bad = "its list of who may do what couldn't be set";
		if (acl)
			(void)acl_free(acl);
	}
	return bad;
}

const char *
flags_write(int fd, int folder, const char *name, const char *flags)
{
	char *s = copy(flags), *p = s;
	unsigned long on = 0, off = 0;
	int e;

	/* Flags of other systems are left out one by one. */
	for (char *one; (one = strsep(&p, ","));) {
		unsigned long a = 0, b = 0;

		if (*one && !strtofflags(&one, &a, &b)) {
			on |= a;
			off |= b;
		}
	}
	free(s);
	if (!(on & ~off))
		return NULL;
	e = fd >= 0 ? fchflags(fd, on & ~off) : chflagsat(folder, name, on & ~off,
	    AT_SYMLINK_NOFOLLOW);
	return e && errno != EOPNOTSUPP ? strerror(errno) : NULL;
}

void
flags_clear(int folder, const char *name)
{
	(void)chflagsat(folder, name, 0, AT_SYMLINK_NOFOLLOW);
}

bool
flags_nodump(const struct stat *st)
{
	return st->st_flags & UF_NODUMP;
}

struct stamp
birth_time(const struct stat *st)
{
	return (struct stamp){ st->st_birthtim.tv_sec, (int32_t)st->st_birthtim.tv_nsec,
	    st->st_birthtim.tv_sec > 0 };
}
