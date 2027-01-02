/* SPDX-License-Identifier: 0BSD */
/* Putting what's in an archive on the disk. An archive can come from anywhere, so each
 * folder on the way is opened by itself, and none of them may be a link that leads
 * somewhere else, unless -P was said. */
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "archive.h"

enum { PART = 4096 };

struct late {
	char *path, *fflags;
	size_t number;
	mode_t mode;
	bool has_mode, has_times;
	struct timespec times[2];
	dev_t dev;		/* For a file: which one it was */
	ino_t ino;
};

char *
path_inside(const char *path)
{
	static bool said;

	if (*path == '/') {
		if (!said)
			warnx("Removing leading '/' from member names");
		said = true;
		while (*path == '/')
			path++;
		if (!*path)
			path = ".";
	}
	return copy(path);
}

static bool
goes_up(const char *path)
{
	for (const char *p = path; *p;) {
		size_t n = strcspn(p, "/");

		if (n == 2 && p[0] == '.' && p[1] == '.')
			return true;
		p += n;
		p += strspn(p, "/");
	}
	return false;
}

/* ---- Folders ---- */

static const char *
folder_step(struct extract *x, int *at, const char *name, bool make, bool *made)
{
	int fd, tries = 0;
	struct stat st;

again:
	fd = openat(*at, name, O_RDONLY | O_DIRECTORY | O_CLOEXEC |
	    (x->secure ? O_NOFOLLOW : 0));
	if (fd < 0 && errno == EACCES) {
#ifdef O_SEARCH
		fd = openat(*at, name, O_SEARCH | O_DIRECTORY | O_CLOEXEC |
		    (x->secure ? O_NOFOLLOW : 0));
#else
		fd = openat(*at, name, O_PATH | O_DIRECTORY | O_CLOEXEC |
		    (x->secure ? O_NOFOLLOW : 0));
#endif
	}
	if (fd < 0) {
		int e = errno;

		if (tries++ > 2)
			return strerror(e);
		if (e == ENOENT) {
			if (!make)
				return strerror(e);
			if (mkdirat(*at, name, 0777) && errno != EEXIST)
				return strerror(errno);
			*made = true;
			goto again;
		}
		if (!fstatat(*at, name, &st, AT_SYMLINK_NOFOLLOW) &&
		    !S_ISDIR(st.st_mode)) {
			if (x->unlink && make) {
				if (unlinkat(*at, name, 0))
					return strerror(errno);
				goto again;
			}
			if (S_ISLNK(st.st_mode) && x->secure)
				return "it would go through a link to another place";
			return "something that isn't a folder is in its way";
		}
		return strerror(e);
	}
	if (*at != x->base)
		(void)close(*at);
	*at = fd;
	return NULL;
}

/* Folders that weren't there before get their times also if they come after what's in
 * them. Others keep theirs. */
static struct slot *
made_at(struct extract *x, const char *path, size_t n)
{
	struct bytes b = { 0 };
	struct slot *s;

	for (size_t i = 0; i < n;) {
		size_t k = strcspn(path + i, "/");

		if (k > n - i)
			k = n - i;
		if (k && !(k == 1 && path[i] == '.')) {
			bytes_add(&b, "/", 1);
			bytes_add(&b, path + i, k);
		}
		i += k + 1;
	}
	bytes_add(&b, "", 1);
	s = table_at(&x->made, (char *)b.p);
	free(b.p);
	return s;
}

static void
made_add(struct extract *x, const char *path, size_t n)
{
	made_at(x, path, n)->n = 1;
}

/* Opens the folder something is in, and says what its own name is. */
static const char *
folder_open(struct extract *x, const char *path, bool make, int *folder, const char **name)
{
	const char *end = path + strlen(path), *at, *error = NULL;
	char *above, *p;

	while (end > path && end[-1] == '/')
		end--;
	for (at = end; at > path && at[-1] != '/'; at--)
		;
	*name = at;
	if (at == path) {
		*folder = x->base;
		return NULL;
	}
	/* Mostly it's the same one as the last time. */
	if (x->folder_path && !strncmp(path, x->folder_path, (size_t)(at - path)) &&
	    !x->folder_path[at - path]) {
		*folder = x->folder;
		return NULL;
	}
	above = copy_n(path, (size_t)(at - path));
	if (x->folder_path && x->folder != x->base)
		(void)close(x->folder);
	free(x->folder_path);
	x->folder_path = NULL;
	x->folder = x->base;
	p = above;
	if (*p == '/') {
		x->folder = open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		p += strspn(p, "/");
	}
	while (*p && !error) {
		char *part = p;

		p += strcspn(p, "/");
		if (*p)
			*p++ = '\0';
		p += strspn(p, "/");
		if (strcmp(part, ".")) {
			bool made = false;

			error = folder_step(x, &x->folder, part, make, &made);
			if (made)
				made_add(x, path, (size_t)(part - above) + strlen(part));
		}
	}
	free(above);
	if (error) {
		if (x->folder != x->base)
			(void)close(x->folder);
		return error;
	}
	x->folder_path = copy_n(path, (size_t)(at - path));
	*folder = x->folder;
	return NULL;
}

static void
folder_forget(struct extract *x)
{
	if (x->folder_path && x->folder != x->base)
		(void)close(x->folder);
	free(x->folder_path);
	x->folder_path = NULL;
}

/* ---- Owners ---- */

static int64_t
number_of(struct table *t, const char *name, int64_t id, bool group)
{
	struct slot *s;

	if (!name || !*name)
		return id;
	s = table_at(t, name);
	if (!s->n) {
		s->n = 1;
		if (group) {
			struct group *gr = getgrnam(name);

			if (gr)
				s->n = (uint64_t)gr->gr_gid + 2;
		} else {
			struct passwd *pw = getpwnam(name);

			if (pw)
				s->n = (uint64_t)pw->pw_uid + 2;
		}
	}
	return s->n == 1 ? id : (int64_t)s->n - 2;
}

/* ---- Data ---- */

static bool
all_zeros(const uint8_t *p, size_t n)
{
	return !*p && !memcmp(p, p + 1, n - 1);
}

static bool
put_at(int fd, const uint8_t *p, size_t n, uint64_t at)
{
	while (n) {
		ssize_t k = pwrite(fd, p, n, (off_t)at);

		if (k < 0 && errno == EINTR)
			continue;
		if (k < 0)
			return false;
		p += k;
		n -= (size_t)k;
		at += (uint64_t)k;
	}
	return true;
}

static const char *
data_write(const struct extract *x, int fd, const struct entry *e, struct reader *r)
{
	const uint8_t *p;
	uint64_t at, end = 0;
	ssize_t n;

	while ((n = r->data(r, &p, &at)) > 0) {
		size_t left = (size_t)n;

		while (left) {
			size_t k = left;

			if (x->holes) {
				k = PART - at % PART;
				if (k > left)
					k = left;
			}
			if (!(x->holes && all_zeros(p, k))) {
				if (!put_at(fd, p, k, at))
					return strerror(errno);
				end = at + k;
			}
			p += k;
			at += k;
			left -= k;
		}
	}
	if (n < 0) {
		const char *error = r->error;

		r->error = NULL;
		return error;
	}
	if (end < e->size && ftruncate(fd, (off_t)e->size))
		return strerror(errno);
	return NULL;
}

/* ---- One entry ---- */

static void
late_add(struct extract *x, const struct entry *e, bool mode, bool times)
{
	struct late *l;

	if (x->late_count % 64 == 0)
		x->late = get_more(x->late, (x->late_count + 64) * sizeof(*x->late));
	l = &x->late[x->late_count];
	*l = (struct late){ .path = copy(e->path), .number = x->late_count,
	    .mode = e->mode & ALLPERMS, .has_mode = mode, .has_times = times,
	    .fflags = x->fflags && e->fflags ? copy(e->fflags) : NULL };
	l->times[0] = (struct timespec){ e->atime.s, e->atime.set ? e->atime.ns :
	    UTIME_NOW };
	l->times[1] = (struct timespec){ e->mtime.s, e->mtime.ns };
	x->late_count++;
}

/* Is there something already? Returns what to do about it. */
static const char *
make_room(struct extract *x, const struct entry *e, int folder, const char *name,
    const struct stat *st, bool *skip)
{
	if (x->keep || (x->keep_newer && (st->st_mtim.tv_sec > e->mtime.s ||
	    (st->st_mtim.tv_sec == e->mtime.s && st->st_mtim.tv_nsec >=
	    e->mtime.ns)))) {
		*skip = true;
		return NULL;
	}
	if (x->clear)
		flags_clear(folder, name);
	if (S_ISDIR(st->st_mode)) {
		/* The last folder can't be one in this one, as that's empty: but it
		 * can be this one itself. */
		if (folder == x->base)
			folder_forget(x);
		if (unlinkat(folder, name, AT_REMOVEDIR))
			return errno == ENOTEMPTY || errno == EEXIST ?
			    "a folder that isn't empty is in its way" :
			    strerror(errno);
	} else if (unlinkat(folder, name, 0) && errno != ENOENT)
		return strerror(errno);
	return NULL;
}

static const char *
owners_write(struct extract *x, const struct entry *e, int fd, int folder,
    const char *name, mode_t *mode)
{
	uid_t uid;
	gid_t gid;

	uid = (uid_t)number_of(&x->users, x->numeric ? NULL : e->uname, e->uid, false);
	gid = (gid_t)number_of(&x->groups, x->numeric ? NULL : e->gname, e->gid, true);
	if (!x->owners) {
		/* It was to run as somebody else, not as us. */
		if (uid != geteuid())
			*mode &= ~(mode_t)S_ISUID;
		if (gid != getegid())
			*mode &= ~(mode_t)S_ISGID;
		return NULL;
	}
	if (!(fd >= 0 ? fchown(fd, uid, gid) : fchownat(folder, name, uid, gid,
	    AT_SYMLINK_NOFOLLOW)))
		return NULL;
	/* Nobody gets to run it as somebody else, then. */
	*mode &= ~(mode_t)(S_ISUID | S_ISGID);
	return geteuid() ? NULL : strerror(errno);
}

const char *
extract(struct extract *x, struct entry *e, struct reader *r)
{
	const char *name, *error, *bad = NULL;
	char *own = NULL, *temp = NULL;
	struct stat st;
	int folder, fd = -1, tries = 0;
	bool there, skip = false, folder_was = false;
	mode_t mode = e->mode & ALLPERMS;

	if (!*e->path)
		return "it has no name";
	if (x->secure && goes_up(e->path))
		return "its name goes up with \"..\"";
	if (!x->modes)
		mode &= 0777u & ~x->mask;
	error = folder_open(x, e->path, !x->no_folders, &folder, &name);
	if (error)
		return error;
	if (!*name || !strcmp(name, ".")) {
		name = ".";
		if (!S_ISDIR(e->mode))
			return "its name is that of a folder";
	}
	if (name[strlen(name) - 1] == '/')
		name = own = copy_n(name, strcspn(name, "/"));
	there = !fstatat(folder, name, &st, AT_SYMLINK_NOFOLLOW);

	if (S_ISDIR(e->mode)) {
		/* With -P, a link to a folder will do. */
		if (there && S_ISLNK(st.st_mode) && !x->secure && !x->unlink &&
		    fstatat(folder, name, &st, 0))
			st.st_mode = S_IFLNK;
		folder_was = there && S_ISDIR(st.st_mode);
		if (folder_was && made_at(x, e->path, strlen(e->path))->n)
			folder_was = false;
		else if (!folder_was)
			made_add(x, e->path, strlen(e->path));
		if (there && !S_ISDIR(st.st_mode)) {
			bad = make_room(x, e, folder, name, &st, &skip);
			if (bad || skip)
				goto out;
		}
		if (!(there && S_ISDIR(st.st_mode)) && mkdirat(folder, name, x->modes ? 0700 : 0777) &&
		    errno != EEXIST) {
			bad = strerror(errno);
			goto out;
		}
		fd = openat(folder, name, O_RDONLY | O_DIRECTORY | O_CLOEXEC |
		    (x->secure ? O_NOFOLLOW : 0));
		if (!folder_was || x->modes)
			bad = owners_write(x, e, fd, folder, name, &e->mode);
		if (fd >= 0 && !bad)
			bad = marks_write(fd, e, x);
		if (!folder_was && fd >= 0)	/* So that files can be made in it */
			(void)fchmod(fd, (x->modes ? 0 : 0777 & ~x->mask) | 0700);
		mode = e->mode;
		e->mode = S_IFDIR | (x->modes ? mode & ALLPERMS : mode & 0777 &
		    ~x->mask);
		late_add(x, e, x->modes || !folder_was, x->times && e->mtime.set &&
		    !folder_was);
		e->mode = mode;
		goto out;
	}

	if (e->hard) {
		struct extract other = *x;
		int from;
		const char *from_name;

		/* The other one is looked for just as carefully. */
		other.folder_path = NULL;
		other.unlink = false;
		if (x->secure && goes_up(e->link)) {
			bad = "what it's another name of goes up with \"..\"";
			goto out;
		}
		bad = folder_open(&other, e->link, false, &from, &from_name);
		if (!bad) {
			struct stat to;

			if (fstatat(from, from_name, &to, AT_SYMLINK_NOFOLLOW))
				bad = "what it's another name of isn't there";
			else if (there && to.st_ino == st.st_ino && to.st_dev ==
			    st.st_dev)
				;
			else if (there && (bad = make_room(x, e, folder, name, &st,
			    &skip), bad || skip))
				;
			else if (linkat(from, from_name, folder, name, 0))
				bad = strerror(errno);
		}
		folder_forget(&other);
		if (bad || skip || !e->has_size || !e->size)
			goto out;
		/* Some have the data with the last of the names. */
		fd = openat(folder, name, O_WRONLY | O_NOFOLLOW | O_CLOEXEC | O_TRUNC);
		if (fd < 0) {
			bad = strerror(errno);
			goto out;
		}
		goto data;
	}

	if (there && !(x->safe && S_ISREG(st.st_mode) && S_ISREG(e->mode) && !x->keep &&
	    !x->keep_newer)) {
		bad = make_room(x, e, folder, name, &st, &skip);
		if (bad || skip)
			goto out;
	}
	if (S_ISLNK(e->mode)) {
		while (symlinkat(e->link, folder, name))
			if (errno != EEXIST || tries++ || unlinkat(folder, name, 0)) {
				bad = strerror(errno);
				goto out;
			}
		bad = owners_write(x, e, -1, folder, name, &mode);
#ifdef __FreeBSD__
		if (x->modes)
			(void)fchmodat(folder, name, mode, AT_SYMLINK_NOFOLLOW);
#endif
		goto times;
	}
	if (!S_ISREG(e->mode)) {
		mode_t kind = e->mode & S_IFMT;

		if (kind == S_IFIFO ? mkfifoat(folder, name, 0600) :
		    mknodat(folder, name, kind | 0600, makedev(e->major, e->minor))) {
			bad = strerror(errno);
			goto out;
		}
		bad = owners_write(x, e, -1, folder, name, &mode);
		if (fchmodat(folder, name, mode, AT_SYMLINK_NOFOLLOW) &&
		    fchmodat(folder, name, mode, 0) && !bad)
			bad = strerror(errno);
		goto times;
	}

	if (x->source) {
		if (!linkat(AT_FDCWD, x->source, folder, name, 0))
			goto out;
		if (errno != EXDEV) {
			bad = strerror(errno);
			goto out;
		}
	}
	if (x->safe)
		name = temp = text(".%s.%d", name, (int)getpid());
	/* Nobody else can read it until it's whole. */
	while ((fd = openat(folder, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW |
	    O_CLOEXEC, mode & 0700 ? 0600 : 0200)) < 0)
		if (errno != EEXIST || tries++ || unlinkat(folder, name, 0)) {
			bad = strerror(errno);
			goto out;
		}
data:
	if (e->size)
		bad = data_write(x, fd, e, r);
	{
		const char *other = owners_write(x, e, fd, folder, name, &mode);

		if (!other && fchmod(fd, mode))
			other = strerror(errno);
		if (!other)
			other = marks_write(fd, e, x);
		if (!bad)
			bad = other;
	}
times:
	if (x->times && e->mtime.set) {
		struct timespec t[2] = { { e->atime.s, e->atime.set ? e->atime.ns :
		    UTIME_NOW }, { e->mtime.s, e->mtime.ns } };

		if (e->btime.set && (e->btime.s < e->mtime.s)) {
			/* The file system takes the first as when it was made. */
			struct timespec b[2] = { t[0], { e->btime.s, e->btime.ns } };

			(void)(fd >= 0 ? futimens(fd, b) : utimensat(folder, name, b,
			    AT_SYMLINK_NOFOLLOW));
		}
		if ((fd >= 0 ? futimens(fd, t) : utimensat(folder, name, t,
		    AT_SYMLINK_NOFOLLOW)) && !bad)
			bad = strerror(errno);
	}
	if (temp) {
		char *real = copy_n(temp + 1, (size_t)(strrchr(temp, '.') - temp - 1));

		if (bad)
			(void)unlinkat(folder, temp, 0);
		else if (renameat(folder, temp, folder, real))
			bad = strerror(errno);
		free(real);
	}
	if (x->fflags && e->fflags && !bad) {
		if (!strstr(e->fflags, "chg") && !strstr(e->fflags, "app"))
			bad = flags_write(fd, folder, name, e->fflags);
		else if (fd >= 0 ? fstat(fd, &st) : fstatat(folder, name, &st,
		    AT_SYMLINK_NOFOLLOW))
			bad = strerror(errno);
		else {
			/* Nothing could be linked to it with these, so they come last. */
			late_add(x, e, false, false);
			x->late[x->late_count - 1].dev = st.st_dev;
			x->late[x->late_count - 1].ino = st.st_ino;
		}
	}
out:
	if (fd >= 0 && close(fd) && !bad)
		bad = strerror(errno);
	free(own);
	free(temp);
	return bad;
}

/* ---- The end ---- */

static int
late_order(const void *a, const void *b)
{
	const struct late *x = a, *y = b;
	int c = strcmp(y->path, x->path);

	return c ? c : x->number < y->number ? -1 : 1;
}

/* Now that nothing more is put into them, the folders get what belongs to them: those
 * deep inside first. */
void
extract_end(struct extract *x)
{
	bool was = x->unlink;

	x->unlink = false;
	if (x->late_count)
		qsort(x->late, x->late_count, sizeof(*x->late), late_order);
	for (size_t i = 0; i < x->late_count; i++) {
		struct late *l = &x->late[i];
		const char *name, *bad;
		char *own;
		int folder, fd;

		bad = folder_open(x, l->path, false, &folder, &name);
		own = copy_n(name, strcspn(name, "/"));
		if (!bad) {
			struct stat st;

			name = *own ? own : ".";
			if (l->ino) {
				if (!fstatat(folder, name, &st, AT_SYMLINK_NOFOLLOW) &&
				    st.st_ino == l->ino && st.st_dev == l->dev)
					bad = flags_write(-1, folder, name, l->fflags);
				goto next;
			}
			fd = openat(folder, name, O_RDONLY | O_DIRECTORY | O_CLOEXEC |
			    (x->secure ? O_NOFOLLOW : 0));
			if (fd < 0) {
				/* Something else could have taken its place. */
				if (errno != ENOTDIR && errno != ENOENT && errno !=
				    ELOOP && errno != EMLINK)
					bad = strerror(errno);
			} else {
				if (l->has_mode && fchmod(fd, l->mode))
					bad = strerror(errno);
				if (l->has_times && futimens(fd, l->times))
					bad = strerror(errno);
				if (l->fflags && !bad)
					bad = flags_write(fd, folder, name, l->fflags);
				(void)close(fd);
			}
		}
next:
		if (bad)
			complain("%s: %s", l->path, bad);
		free(own);
		free(l->path);
		free(l->fflags);
	}
	free(x->late);
	x->late = NULL;
	x->late_count = 0;
	x->unlink = was;
	folder_forget(x);
	table_clear(&x->made);
	table_clear(&x->users);
	table_clear(&x->groups);
}
