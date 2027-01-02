/* SPDX-License-Identifier: 0BSD */
/* Files and folders on the disk, as entries of an archive */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "archive.h"

enum { ROOM = 1 << 17 };

/* ---- Data, without the holes ---- */

struct disk {
	int fd;
	const struct entry *e;
	size_t piece;
	uint64_t at;
	uint8_t buf[ROOM];
};

static ssize_t
disk_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct disk *d = r->state;
	const struct entry *e = d->e;
	uint64_t end = e->size;
	ssize_t n;

	if (e->pieces) {
		while (d->piece < e->piece_count && d->at >= e->pieces[d->piece].at +
		    e->pieces[d->piece].n)
			d->piece++;
		if (d->piece == e->piece_count)
			return 0;
		if (d->at < e->pieces[d->piece].at)
			d->at = e->pieces[d->piece].at;
		end = e->pieces[d->piece].at + e->pieces[d->piece].n;
	}
	if (d->at >= end)
		return 0;
	do
		n = pread(d->fd, d->buf, end - d->at < ROOM ? (size_t)(end - d->at) :
		    ROOM, (off_t)d->at);
	while (n < 0 && errno == EINTR);
	if (n < 0) {
		r->error = strerror(errno);
		return -1;
	}
	if (!n) {
		r->error = "it got shorter while it was read";
		return -1;
	}
	*p = d->buf;
	*at = d->at;
	d->at += (uint64_t)n;
	return n;
}

static void
find_holes(int fd, struct entry *e)
{
	off_t at = 0, end, size = (off_t)e->size;

	while (at < size) {
		at = lseek(fd, at, SEEK_DATA);
		if (at < 0 && errno != ENXIO) {		/* It can't tell. */
			free(e->pieces);
			e->pieces = NULL;
			e->piece_count = 0;
			return;
		}
		if (at < 0 || at >= size)
			break;
		if ((end = lseek(fd, at, SEEK_HOLE)) < 0 || end > size)
			end = size;
		if (at == 0 && end == size)
			return;
		e->pieces = get_more(e->pieces, (e->piece_count + 2) *
		    sizeof(*e->pieces));
		e->pieces[e->piece_count++] = (struct piece){ (uint64_t)at,
		    (uint64_t)(end - at) };
		at = end;
	}
	if (!e->pieces)
		e->pieces = get(sizeof(*e->pieces));
	if (!e->piece_count || e->pieces[e->piece_count - 1].at +
	    e->pieces[e->piece_count - 1].n < e->size)
		e->pieces[e->piece_count++] = (struct piece){ e->size, 0 };
}

/* ---- Folders ---- */

static char *
owner(struct table *t, uint32_t id, bool group)
{
	char key[16];
	struct slot *s;

	(void)snprintf(key, sizeof(key), "%u", id);
	s = table_at(t, key);
	if (!s->n) {
		if (group) {
			struct group *gr = getgrgid(id);

			s->s = gr ? copy(gr->gr_name) : NULL;
		} else {
			struct passwd *pw = getpwuid(id);

			s->s = pw ? copy(pw->pw_name) : NULL;
		}
		s->n = 1;
	}
	return s->s ? copy(s->s) : NULL;
}

static char *
link_read(int folder, const char *name)
{
	size_t room = 1024;

	for (char *s = get(room);; s = get_more(s, room *= 2)) {
		ssize_t n = readlinkat(folder, name, s, room);

		if (n < 0) {
			free(s);
			return NULL;
		}
		if ((size_t)n < room) {
			s[n] = '\0';
			return s;
		}
	}
}

static void
visit(struct walk *w, int folder, const char *name, const char *path, dev_t disk, int deep)
{
	struct entry e = { 0 };
	struct reader r = { 0 };
	struct stat st;
	bool follow = w->follow || (w->follow_first && !deep);
	enum want wanted;
	int fd = -1;

	if (fstatat(folder, name, &st, follow ? 0 : AT_SYMLINK_NOFOLLOW) &&
	    (!follow || fstatat(folder, name, &st, AT_SYMLINK_NOFOLLOW))) {
		complain("%s: %s", path, strerror(errno));
		return;
	}
	if ((wanted = w->want(path, &st)) == NOT || (w->nodump && flags_nodump(&st)))
		return;
	if (deep && w->one_disk && st.st_dev != disk)
		return;
	if (S_ISSOCK(st.st_mode)) {
		complain("%s: sockets can't be in an archive", path);
		return;
	}
	if (S_ISREG(st.st_mode) || S_ISDIR(st.st_mode)) {
		fd = openat(folder, name, O_RDONLY | O_CLOEXEC | O_NONBLOCK |
		    (follow ? 0 : O_NOFOLLOW) | (S_ISDIR(st.st_mode) ? O_DIRECTORY : 0));
		/* It could be another file by now. */
		if (fd < 0 || fstat(fd, &st)) {
			complain("%s: %s", path, strerror(errno));
			if (fd >= 0)
				(void)close(fd);
			if (!S_ISDIR(st.st_mode))
				return;
			fd = -1;
		}
	}
	if (wanted == ONLY_BELOW)
		goto below;
	e.path = copy(path);
	e.mode = st.st_mode;
	e.size = S_ISREG(st.st_mode) ? (uint64_t)st.st_size : 0;
	e.has_size = true;
	e.uid = (int64_t)st.st_uid;
	e.gid = (int64_t)st.st_gid;
	e.uname = owner(&w->users, (uint32_t)st.st_uid, false);
	e.gname = owner(&w->groups, (uint32_t)st.st_gid, true);
	e.mtime = (struct stamp){ st.st_mtim.tv_sec, (int32_t)st.st_mtim.tv_nsec, true };
	e.atime = (struct stamp){ st.st_atim.tv_sec, (int32_t)st.st_atim.tv_nsec, true };
	e.ctime = (struct stamp){ st.st_ctim.tv_sec, (int32_t)st.st_ctim.tv_nsec, true };
	e.btime = birth_time(&st);
	e.dev = (uint64_t)st.st_dev;
	e.ino = (uint64_t)st.st_ino;
	e.links = (uint64_t)st.st_nlink;
	if (S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode)) {
		e.major = (uint32_t)major(st.st_rdev);
		e.minor = (uint32_t)minor(st.st_rdev);
	}
	if (S_ISLNK(st.st_mode) && !(e.link = link_read(folder, name))) {
		complain("%s: %s", path, strerror(errno));
		entry_clear(&e);
		return;
	}
	if (fd >= 0)
		marks_read(fd, &st, &e, w);
	if (st.st_nlink > 1 && !S_ISDIR(st.st_mode) && w->links) {
		char key[48];
		struct slot *s;

		(void)snprintf(key, sizeof(key), "%jx:%jx", (uintmax_t)st.st_dev,
		    (uintmax_t)st.st_ino);
		s = table_at(&w->known, key);
		if (!s->s) {
			s->s = copy(path);
			s->n = (uint64_t)st.st_nlink;
		} else {
			e.hard = true;
			if (!w->each) {
				e.has_size = false;
				e.size = 0;
			}
			free(e.link);
			e.link = copy(s->s);
		}
		s->n--;
	}
	if (e.size) {
		struct disk *d = r.state = get(sizeof(*d));

		if (w->holes && (uint64_t)st.st_blocks * 512 < e.size)
			find_holes(fd, &e);
		d->fd = fd;
		d->e = &e;
		r.data = disk_data;
	}
	w->file(&e, &r);
	free(r.state);
	if (w->keep_atime && fd >= 0) {
		const struct timespec t[2] = { st.st_atim, { 0, UTIME_OMIT } };

		(void)futimens(fd, t);
	}
	entry_clear(&e);
below:
	if (S_ISDIR(st.st_mode) && fd >= 0 && w->recurse) {
		DIR *d = fdopendir(fd);
		struct dirent *de;
		size_t n = strlen(path);
		const char *between = n && path[n - 1] == '/' ? "" : "/";

		if (!d) {
			complain("%s: %s", path, strerror(errno));
			(void)close(fd);
			return;
		}
		while (errno = 0, (de = readdir(d))) {
			char *below;

			if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
				continue;
			below = text("%s%s%s", path, between, de->d_name);
			visit(w, fd, de->d_name, below, st.st_dev, deep + 1);
			free(below);
		}
		if (errno)
			complain("%s: %s", path, strerror(errno));
		(void)closedir(d);
	} else if (fd >= 0)
		(void)close(fd);
}

void
walk(struct walk *w, const char *path)
{
	visit(w, AT_FDCWD, path, path, 0, 0);
}

void
walk_missing(const struct walk *w)
{
	for (size_t i = 0; i < w->known.room; i++)
		if (w->known.slot[i].key && w->known.slot[i].n)
			complain("%s: %ju more names of this file aren't here",
			    w->known.slot[i].s, (uintmax_t)w->known.slot[i].n);
}
