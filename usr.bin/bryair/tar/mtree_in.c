/* SPDX-License-Identifier: 0BSD */
/* Lists of files as mtree(8) has them, which tar makes archives from: the system's own
 * build does so. What isn't said comes from the files themselves. */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdlib.h>
#include <unistd.h>

#include "archive.h"

struct word {
	char *key;
	const char *value;		/* NULL if it has none */
};

struct mtree {
	struct word *always;
	size_t always_count;
	char *folder;
	char *line;
	struct in *data;
	uint64_t at;
};

/* A whole line, with what comes after \ at its end */
static char *
line_read(struct in *in)
{
	size_t n = 0, room = 256;
	char *s = get(room);
	int c;

	while ((c = in_byte(in)) >= 0) {
		if (c == '\n') {
			if (n && s[n - 1] == '\\') {
				s[n - 1] = ' ';
				continue;
			}
			break;
		}
		if (n + 2 > room)
			s = get_more(s, room *= 2);
		s[n++] = (char)c;
	}
	if (c < 0 && !n) {
		free(s);
		return NULL;
	}
	s[n] = '\0';
	return s;
}

/* \040 is a blank; also \s, \t, \n, and such */
static void
back_open(char *s)
{
	char *to = s;

	while (*s) {
		if (*s != '\\') {
			*to++ = *s++;
			continue;
		}
		s++;
		if (*s >= '0' && *s <= '3' && s[1] >= '0' && s[1] <= '7' &&
		    s[2] >= '0' && s[2] <= '7') {
			*to++ = (char)((s[0] - '0') << 6 | (s[1] - '0') << 3 |
			    (s[2] - '0'));
			s += 3;
		} else if (*s) {
			static const char from[] = "abfnrstv", is[] = "\a\b\f\n\r \t\v";
			const char *k = strchr(from, *s);

			*to++ = k ? is[k - from] : *s;
			s++;
		}
	}
	*to = '\0';
}

static void
always(struct mtree *m, const char *key, const char *value, bool away)
{
	size_t n;
	char *both;

	for (size_t i = 0; i < m->always_count; i++)
		if (!strcmp(m->always[i].key, key) || (away && !strcmp(key, "all"))) {
			free(m->always[i].key);
			m->always[i--] = m->always[--m->always_count];
		}
	if (away)
		return;
	m->always = get_more(m->always, (m->always_count + 1) * sizeof(*m->always));
	n = strlen(key) + 1;
	both = get(n + (value ? strlen(value) : 0) + 1);
	memcpy(both, key, n);
	if (value)
		memcpy(both + n, value, strlen(value));
	m->always[m->always_count++] = (struct word){ both, value ? both + n : NULL };
}

struct said {
	bool type, mode, uid, gid, time, size, optional, nochange;
	const char *contents;
};

static void
word_use(struct entry *e, struct said *s, const char *key, const char *v)
{
	static const struct { const char *name; mode_t mode; } kinds[] = {
		{ "file", S_IFREG }, { "dir", S_IFDIR }, { "link", S_IFLNK },
		{ "fifo", S_IFIFO }, { "char", S_IFCHR }, { "block", S_IFBLK },
		{ "socket", S_IFSOCK }
	};

	if (!v) {
		if (!strcmp(key, "optional"))
			s->optional = true;
		else if (!strcmp(key, "nochange"))
			s->nochange = true;
		return;
	}
	if (!strcmp(key, "type")) {
		for (size_t i = 0; i < KNOWN(kinds); i++)
			if (!strcmp(v, kinds[i].name)) {
				e->mode = (e->mode & ALLPERMS) | kinds[i].mode;
				s->type = true;
			}
	} else if (!strcmp(key, "mode")) {
		if (isdigit((unsigned char)*v))
			e->mode = (e->mode & S_IFMT) | ((mode_t)strtoul(v, NULL, 8) &
			    ALLPERMS);
		s->mode = true;
	} else if (!strcmp(key, "uid")) {
		e->uid = strtoll(v, NULL, 10);
		s->uid = true;
	} else if (!strcmp(key, "gid")) {
		e->gid = strtoll(v, NULL, 10);
		s->gid = true;
	} else if (!strcmp(key, "uname"))
		set_text(&e->uname, v);
	else if (!strcmp(key, "gname"))
		set_text(&e->gname, v);
	else if (!strcmp(key, "flags"))
		set_text(&e->fflags, strcmp(v, "none") ? v : NULL);
	else if (!strcmp(key, "link")) {
		set_text(&e->link, v);
		back_open(e->link);
	} else if (!strcmp(key, "size")) {
		e->size = strtoull(v, NULL, 10);
		s->size = true;
	} else if (!strcmp(key, "contents") || !strcmp(key, "content"))
		s->contents = v;
	else if (!strcmp(key, "time")) {
		char *end;

		/* What's after the dot are nanoseconds as a number. */
		e->mtime = (struct stamp){ strtoll(v, &end, 10), 0, true };
		if (*end == '.')
			e->mtime.ns = (int32_t)strtol(end + 1, NULL, 10);
		s->time = true;
	} else if (!strcmp(key, "device")) {
		const char *comma = strchr(v, ',');

		if (comma) {		/* "freebsd,1,2", say */
			char *end;

			e->major = (uint32_t)strtoul(comma + 1, &end, 0);
			if (*end == ',')
				e->minor = (uint32_t)strtoul(end + 1, NULL, 0);
		} else {
			dev_t d = (dev_t)strtoull(v, NULL, 0);

			e->major = (uint32_t)major(d);
			e->minor = (uint32_t)minor(d);
		}
	}
}

static int
mtree_next(struct reader *r, struct entry *e)
{
	struct mtree *m = r->state;
	char *line;

	if (m->data)
		in_close(m->data);
	m->data = NULL;
	for (;;) {
		struct said said = { 0 };
		struct stat st;
		char *p, *key, *file;
		bool is_set, relative;

		free(m->line);
		if (!(m->line = line = line_read(r->in))) {
			r->error = r->in->error;
			return r->error ? -1 : 0;
		}
		p = line;
		key = strsep(&p, " \t");
		while (!*key && p)
			key = strsep(&p, " \t");
		if (!*key || *key == '#')
			continue;
		if ((is_set = !strcmp(key, "/set")) || !strcmp(key, "/unset")) {
			while ((key = strsep(&p, " \t"))) {
				char *v = strchr(key, '=');

				if (!*key)
					continue;
				if (v)
					*v++ = '\0';
				always(m, key, v, !is_set);
			}
			continue;
		}
		if (!strcmp(key, "..")) {	/* Out of this folder again */
			char *slash = strrchr(m->folder, '/');

			if (slash)
				*slash = '\0';
			else
				*m->folder = '\0';
			continue;
		}
		e->uid = e->gid = -1;
		for (size_t i = 0; i < m->always_count; i++)
			word_use(e, &said, m->always[i].key, m->always[i].value);
		back_open(key);
		relative = !strchr(key, '/');	/* to the folder before it */
		if (!relative || !*m->folder || !strcmp(m->folder, "."))
			e->path = copy(key);
		else
			e->path = text("%s/%s", m->folder, key);
		while ((key = strsep(&p, " \t"))) {
			char *v = strchr(key, '=');

			if (!*key)
				continue;
			if (v)
				*v++ = '\0';
			word_use(e, &said, key, v);
		}
		if (S_ISDIR(e->mode) && relative) {
			free(m->folder);
			m->folder = copy(e->path);
		}
		file = said.contents ? copy(said.contents) : copy(e->path);
		if (said.contents)
			back_open(file);
		if (S_ISREG(e->mode) || !said.type) {
			int fd = open(file, O_RDONLY | O_CLOEXEC | O_NONBLOCK);

			if (fd < 0 || fstat(fd, &st)) {
				if (fd >= 0)
					(void)close(fd);
				if (!said.optional)
					complain("%s: %s", file, strerror(errno));
				free(file);
				entry_clear(e);
				continue;
			}
			if (!said.type)
				e->mode |= st.st_mode & S_IFMT;
			if (S_ISREG(e->mode) && S_ISREG(st.st_mode)) {
				e->size = (uint64_t)st.st_size;
				m->data = in_file(fd, e->path);
			} else {
				e->size = 0;
				(void)close(fd);
			}
		} else {
			e->size = 0;
			if (lstat(file, &st))
				memset(&st, 0, sizeof(st));
		}
		free(file);
		m->at = 0;
		if (!said.mode)
			e->mode |= st.st_mode & ALLPERMS;
		if (!said.time)
			e->mtime = (struct stamp){ st.st_mtim.tv_sec,
			    (int32_t)st.st_mtim.tv_nsec, true };
		if (!said.uid) {
			struct passwd *pw = e->uname ? getpwnam(e->uname) : NULL;

			e->uid = pw ? (int64_t)pw->pw_uid : e->uname ? 0 :
			    (int64_t)st.st_uid;
		}
		if (!said.gid) {
			struct group *gr = e->gname ? getgrnam(e->gname) : NULL;

			e->gid = gr ? (int64_t)gr->gr_gid : e->gname ? 0 :
			    (int64_t)st.st_gid;
		}
		if (!S_ISLNK(e->mode)) {
			/* A file that has one is another name for it. */
			if (e->link && S_ISREG(e->mode)) {
				e->hard = true;
				e->has_size = false;
				e->size = 0;
				return 1;
			}
			set_text(&e->link, NULL);
		} else if (!e->link)
			e->link = copy("");
		e->has_size = true;
		return 1;
	}
}

static ssize_t
mtree_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct mtree *m = r->state;
	struct in *in = m->data;
	size_t n;

	if (!in)
		return 0;
	if (!in->n && !in_next(in)) {
		r->error = in->error;
		return in->error ? -1 : 0;
	}
	n = in->n;
	*p = in->p;
	*at = m->at;
	m->at += n;
	in_pass(in, n);
	return (ssize_t)n;
}

static void
mtree_close(struct reader *r)
{
	struct mtree *m = r->state;

	if (m->data)
		in_close(m->data);
	while (m->always_count)
		free(m->always[--m->always_count].key);
	free(m->always);
	free(m->folder);
	free(m->line);
	free(m);
}

bool
mtree_open(struct reader *r)
{
	struct in *in = r->in;
	struct mtree *m;
	size_t n;

	if (in->n < 7)
		return false;
	if (memcmp(in->p, "#mtree", 6)) {
		/* Without that, a first line like "./bin type=dir ..." will do. */
		const char *p = (const char *)in->p;
		const char *key;

		if (*p != '.' && *p != '/' && *p != '#')
			return false;
		n = in->n < 4096 ? in->n : 4096;
		if (memchr(p, 0, n))
			return false;
		if (!(key = memmem(p, n, " type=", 6)) && !(key = memmem(p, n,
		    "/set ", 5)))
			return false;
	}
	m = r->state = get(sizeof(*m));
	m->folder = copy("");
	r->format = "mtree";
	r->next = mtree_next;
	r->data = mtree_data;
	r->close = mtree_close;
	return true;
}
