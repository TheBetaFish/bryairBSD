/* SPDX-License-Identifier: 0BSD */
/* Home folders, and what else an account leaves on the disk */
#include <sys/stat.h>

#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pw.h"

enum { RIGHTS = S_IRWXU | S_IRWXG | S_IRWXO };
enum { FOLDER = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC };

/* Everything in a home is looked at from the folder that's open, and links in it are
 * never followed: its user may be changing it at the same time. */

struct copying {
	uint32_t uid, gid;
	FILE *log;			/* for mtree(5) */
};

static _Noreturn void
broken(const char *path)
{
	fail(EX_IOERR, "%s: %s. The account is there, but its home isn't "
	    "complete", path, strerror(errno));
}

static void
log_it(const struct copying *c, const char *path, const char *type,
    mode_t mode, const char *link)
{
	if (c->log)
		fprintf(c->log, ".%s type=%s mode=0%03o uid=%u gid=%u%s%s\n",
		    path, type, (unsigned)mode, c->uid, c->gid, link ?
		    " link=" : "", link ? link : "");
}

static void
copy_file(int from, int to, const char *path)
{
	char part[65536];
	ssize_t n;

	while ((n = read(from, part, sizeof(part))) > 0)
		for (ssize_t done = 0, w; done < n; done += w)
			if ((w = write(to, part + done, (size_t)(n - done))) < 0)
				broken(path);
	if (n < 0)
		broken(path);
}

static void copy_folder(const struct copying *c, int from, int to,
    const char *path);

static void
copy_one(const struct copying *c, int from, const char *name, int to,
    const char *path)
{
	/* "dot.profile" becomes ".profile". */
	const char *as = strncmp(name, "dot.", 4) ? name : name + 3;
	char *whole = text("%s/%s", path, as), link[PATH_MAX];
	struct stat st;
	mode_t mask = umask(0), mode;
	ssize_t n;
	int in = -1, out;

	umask(mask);
	if (fstatat(from, name, &st, AT_SYMLINK_NOFOLLOW))
		broken(name);
	/* Nobody should get programs that run as them by accident. */
	mode = st.st_mode & RIGHTS & ~mask;
	if (S_ISLNK(st.st_mode)) {
		if ((n = readlinkat(from, name, link, sizeof(link) - 1)) < 0)
			broken(name);
		link[n] = '\0';
		if (!symlinkat(link, to, as)) {
			/* By the name alone, it could be another file by now. */
			if ((out = openat(to, as, O_PATH | O_NOFOLLOW |
			    O_CLOEXEC)) < 0 || fstat(out, &st))
				broken(whole);
			if (S_ISLNK(st.st_mode) && fchownat(out, "", c->uid,
			    c->gid, AT_EMPTY_PATH))
				broken(whole);
			close(out);
			log_it(c, whole, "link", 0755, link);
		} else if (errno != EEXIST)
			broken(whole);
		return;
	}
	if (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode))
		return;
	if ((in = openat(from, name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)) < 0)
		broken(name);
	if (S_ISDIR(st.st_mode)) {
		bool new = !mkdirat(to, as, 0700);

		if (!new && errno != EEXIST)
			broken(whole);
		if ((out = openat(to, as, FOLDER)) < 0) {
			/* Something else has the name. That one stays. */
			if (new)
				broken(whole);
		} else {
			if (new)
				log_it(c, whole, "dir", mode, NULL);
			copy_folder(c, in, out, whole);
			if (new && (fchown(out, c->uid, c->gid) || fchmod(out,
			    mode)))
				broken(whole);
			close(out);
		}
	} else if ((out = openat(to, as, O_WRONLY | O_CREAT | O_EXCL |
	    O_NOFOLLOW | O_CLOEXEC, 0600)) >= 0) {
		copy_file(in, out, whole);
		if (fchown(out, c->uid, c->gid) || fchmod(out, mode))
			broken(whole);
		if (close(out))
			broken(whole);
		log_it(c, whole, "file", mode, NULL);
	} else if (errno != EEXIST)
		broken(whole);
	close(in);
}

static void
copy_folder(const struct copying *c, int from, int to, const char *path)
{
	int again = dup(from);
	DIR *d = again < 0 ? NULL : fdopendir(again);
	struct dirent *e;

	if (!d)
		broken(path);
	while ((e = readdir(d)))
		if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
			copy_one(c, from, e->d_name, to, path);
	closedir(d);
}

/* The folders that lead there belong to root. */
static void
make_parents(const char *path)
{
	char *copy = text("%s", path);

	for (char *p = copy + 1; (p = strchr(p, '/')); p++) {
		*p = '\0';
		if (mkdir(copy, 0755) && errno != EEXIST && errno != EISDIR)
			broken(copy);
		*p = '/';
	}
	free(copy);
}

void
home_make(const struct request *r, const struct people *all,
    const char *skeleton, const char *base, const struct person *p, mode_t mode)
{
	const char *dir = p->dir;
	char *path = text("%s%s", r->root, dir), *from = text("%s%s", r->root,
	    skeleton);
	struct copying c = { .uid = p->uid, .gid = p->gid };
	mode_t mask = umask(0);
	size_t n = strlen(base);
	struct stat st;
	int home, in;
	bool new;

	umask(mask);
	if (r->metalog && !(c.log = fopen(r->metalog, "ae")))
		fail(EX_IOERR, "%s: %s", r->metalog, strerror(errno));
	make_parents(path);
	new = !mkdir(path, 0700);
	if (!new && errno != EEXIST && errno != EISDIR)
		broken(path);
	if ((home = open(path, FOLDER)) < 0 || fstat(home, &st))
		broken(path);
	if (!new && st.st_uid != p->uid) {
		/* Made by root for this user, or left from someone who's gone. But
		 * folders in other places, like /usr, and other people's aren't to
		 * be given away by a typing error. */
		if (strncmp(dir, base, n) || dir[n] != '/' || !dir[n + 1] ||
		    (st.st_uid && user_by_id(all, st.st_uid))) {
			mention("%s is there already and belongs to somebody "
			    "else, so it stays as it is", dir);
			close(home);
			return;
		}
		new = true;
	}
	mode &= ~mask;
	if (new)
		log_it(&c, dir, "dir", mode, NULL);
	if (*skeleton && (in = open(from, O_RDONLY | O_DIRECTORY |
	    O_CLOEXEC)) >= 0) {
		copy_folder(&c, in, home, dir);
		close(in);
	}
	/* Last, so that until then nobody else can put anything in there */
	if (new && (fchown(home, p->uid, p->gid) || fchmod(home, mode)))
		broken(path);
	close(home);
	if (c.log && fclose(c.log))
		fail(EX_IOERR, "%s: %s", r->metalog, strerror(errno));
}

/* ---- Removing ---- */

static bool
remove_entry(int folder, const char *name, int flag)
{
	if (!unlinkat(folder, name, flag))
		return true;
	/* chflags(1) can protect files, which the user may have done. */
	return errno == EPERM && !chflagsat(folder, name, 0,
	    AT_SYMLINK_NOFOLLOW) && !unlinkat(folder, name, flag);
}

/* Returns whether the folder is empty then. */
static bool
empty_folder(int folder, uint32_t uid, dev_t disk)
{
	int again = dup(folder);
	DIR *d = again < 0 ? NULL : fdopendir(again);
	struct dirent *e;
	bool all = true;

	if (!d) {
		if (again >= 0)
			close(again);
		return false;
	}
	while ((e = readdir(d))) {
		struct stat st;
		int in;

		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
			continue;
		if (fstatat(folder, e->d_name, &st, AT_SYMLINK_NOFOLLOW)) {
			all = false;
			continue;
		}
		if (S_ISDIR(st.st_mode)) {
			/* Not into other disks that are mounted in there */
			if (st.st_dev != disk || (in = openat(folder, e->d_name,
			    FOLDER)) < 0) {
				all = false;
				continue;
			}
			if (fstat(in, &st) || st.st_dev != disk ||
			    !empty_folder(in, uid, disk) || st.st_uid != uid ||
			    !remove_entry(folder, e->d_name, AT_REMOVEDIR))
				all = false;
			close(in);
		} else if ((st.st_uid != uid && !S_ISLNK(st.st_mode)) ||
		    !remove_entry(folder, e->d_name, 0))
			all = false;
	}
	closedir(d);
	return all;
}

bool
home_remove(const struct request *r, const char *dir, uint32_t uid)
{
	char *path = text("%s%s", r->root, dir);
	struct stat st;
	int home;

	if ((home = open(path, FOLDER)) < 0) {
		if (errno != ENOENT)
			mention("%s: %s", dir, strerror(errno));
		return false;
	}
	if (fstat(home, &st) || st.st_uid != uid) {
		mention("%s belongs to somebody else, so it stays", dir);
		close(home);
		return false;
	}
	if (!empty_folder(home, uid, st.st_dev) || (rmdir(path) && errno !=
	    ENOENT)) {
		mention("%s: some of it stays, because it belongs to somebody "
		    "else or is on another disk", dir);
		close(home);
		return false;
	}
	close(home);
	return true;
}

void
leftovers_remove(const struct request *r, const char *name, uint32_t uid,
    bool only_one)
{
	char *jobs = text("%s/var/at/jobs", r->root);
	struct dirent *e;
	struct stat st;
	DIR *d;

	if (r->other_etc)
		return;
	(void)unlink(text("%s/var/mail/%s", r->root, name));
	(void)unlink(text("%s/var/cron/tabs/%s", r->root, name));
	/* Jobs of at(1) know only the ID. */
	if (!only_one || !(d = opendir(jobs)))
		return;
	while ((e = readdir(d)))
		if (!fstatat(dirfd(d), e->d_name, &st, AT_SYMLINK_NOFOLLOW) &&
		    S_ISREG(st.st_mode) && st.st_uid == uid)
			(void)unlinkat(dirfd(d), e->d_name, 0);
	closedir(d);
}

void
mailbox_make(const struct request *r, const struct person *p)
{
	char *path = text("%s/var/mail/%s", r->root, p->name);
	int fd;

	if (r->other_etc || (fd = open(path, O_WRONLY | O_CREAT | O_EXCL |
	    O_NOFOLLOW | O_CLOEXEC, 0600)) < 0)
		return;
	if (fchown(fd, p->uid, p->gid))
		(void)unlink(path);
	close(fd);
}
