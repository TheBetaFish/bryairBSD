/* SPDX-License-Identifier: 0BSD */
/*
 * bryair-apply: put an update in its place, or the version before back.
 *
 * The boot loader has the kernel start this instead of init, when nothing else
 * runs yet. The computer can go off at any moment, so each file is replaced at
 * once, and all of it can be done again: what's done already is left alone.
 * Then the computer starts again, with the new version.
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/wait.h>
#ifdef __FreeBSD__
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/uio.h>
#endif

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "swap.h"

static FILE *notes;		/* /var/log/update.log */

static void
say(const char *format, ...) __attribute__((format(printf, 1, 2)));

static void
say(const char *format, ...)
{
	va_list list;
	int i;

	for (i = 0; i < 2; i++) {
		FILE *f = i == 0 ? stderr : notes;

		if (f == NULL)
			continue;
		va_start(list, format);
		vfprintf(f, format, list);
		va_end(list);
		fputc('\n', f);
		fflush(f);
	}
}

static bool
is_there(const char *path)
{
	struct stat st;

	return lstat(path, &st) == 0;
}

/* Another name for a file. A system's file can have a flag against this. */
static bool
keep(const char *path, const char *as)
{
	if (is_there(as))
		return true;
	if (!folders_for(as) || !flags_set(path, 0))
		return false;
	/* link() would take what a symbolic link leads to, which may be gone. */
	return linkat(AT_FDCWD, path, AT_FDCWD, as, 0) == 0;
}

/* ---- The new version ---- */

static bool
kernel_keep(void)
{
	struct dirent *e;
	bool good = true;
	DIR *d;

	if (is_there(at(OLD "/kernel")))
		return true;
	if (!remove_all(at("/boot/kernel.old")) || mkdir(at(
	    "/boot/kernel.old"), 0755) < 0)
		return false;
	d = opendir(at("/boot/kernel"));
	while (d != NULL && (e = readdir(d)) != NULL)
		if (e->d_name[0] != '.')
			good = keep(at("/boot/kernel/%s", e->d_name),
			    at("/boot/kernel.old/%s", e->d_name)) && good;
	if (d == NULL || !good)
		return false;
	closedir(d);
	/* This is the sign that it's whole. */
	return on_disk(at("/boot/kernel.old")) && mkdir(at(OLD "/kernel"),
	    0755) == 0;
}

static bool
change(const struct line *l)
{
	const char *path = at("%s", l->path);
	const char *new = at(NEW "/tree%s", l->path);
	const char *old = at(OLD "/tree%s", l->path);

	switch (l->what) {
	case FOLDER:
		if (mkdir(path, l->mode) < 0)
			return errno == EEXIST;
		return chown(path, l->uid, l->gid) == 0 && chmod(path,
		    l->mode) == 0;
	case PUT:
		if (!is_there(new))	/* that's done */
			return is_there(path) && flags_set(path, l->flags);
		if (is_there(path) && !keep(path, old))
			return false;
		flags_set(path, 0);
		return rename(new, path) == 0 && flags_set(path, l->flags);
	case ADD:
		if (!is_there(new))
			return is_there(path) && flags_set(path, l->flags);
		return folders_for(path) && rename(new, path) == 0 &&
		    flags_set(path, l->flags);
	case GONE:
		if (!is_there(path))
			return true;
		return keep(path, old) && unlink(path) == 0;
	}
	return false;
}

/* ---- And back ---- */

static bool
change_back(const struct line *l)
{
	const char *path = at("%s", l->path);
	const char *old = at(OLD "/tree%s", l->path);

	switch (l->what) {
	case FOLDER:
		rmdir(path);		/* if nothing is in it */
		return true;
	case PUT:
	case GONE:
		if (!is_there(old))	/* that's done, or never was */
			return true;
		flags_set(path, 0);
		if (rename(old, path) < 0)
			return false;
		/* If both are the same file, this does nothing. */
		if (is_there(old))
			unlink(old);
		return flags_set(path, l->before);
	case ADD:
		/* It's still in the new tree if that wasn't reached. */
		if (is_there(at(NEW "/tree%s", l->path)) || !is_there(path))
			return true;
		flags_set(path, 0);
		return unlink(path) == 0;
	}
	return false;
}

/* ---- */

static struct line *plan;
static size_t lines;

static bool
plan_get(const char *path)
{
	FILE *f = fopen(path, "r");
	struct line l, *more;
	size_t room = 0;
	bool whole;

	lines = 0;
	if (f == NULL)
		return false;
	while (plan_read(f, &l)) {
		if (lines == room) {
			room = room * 2 + 256;
			more = realloc(plan, room * sizeof(l));
			if (more == NULL)
				break;
			plan = more;
		}
		plan[lines++] = l;
	}
	whole = feof(f) != 0;
	fclose(f);
	return whole && lines > 0;
}

#ifdef __FreeBSD__
static bool mount_writable(bool);
#endif

/* Wait until everything is on the disk. */
static void
settle(void)
{
	sync();
#ifdef __FreeBSD__
	/* That only begins with it, but this doesn't come back before. */
	if (getpid() == 1) {
		if (notes != NULL)
			fclose(notes);
		notes = NULL;
		mount_writable(false);
		mount_writable(true);
		notes = fopen("/var/log/update.log", "a");
	}
#endif
}

static bool
undo(void)
{
	bool good = true;
	size_t i;

	if (!plan_get(at(OLD "/plan"))) {
		say("There is no version before this one.");
		return false;
	}
	/* The last one first: programs before the libraries that they need */
	for (i = lines; i-- > 0;)
		if (!change_back(&plan[i])) {
			say("%s can't be put back: %s", plan[i].path,
			    strerror(errno));
			good = false;
		}
	if (is_there(at(OLD "/index")))
		good = rename(at(OLD "/index"), at(INDEX)) == 0 && good;
	settle();
	return good;
}

static bool
apply(void)
{
	size_t i;

	if (!plan_get(at(NEW "/plan"))) {
		/* Only the last word is missing if it's done. */
		if (is_there(at(OLD "/plan")) && !is_there(at(NEW)))
			return true;
		say("The update isn't complete.");
		return false;
	}
	if (!kernel_keep() || !keep(at(NEW "/plan"), at(OLD "/plan"))) {
		say("The version before can't be kept: %s", strerror(errno));
		return false;
	}
	sync();
	for (i = 0; i < lines; i++)
		if (!change(&plan[i])) {
			say("%s can't be replaced: %s", plan[i].path,
			    strerror(errno));
			undo();
			return false;
		}
	if (is_there(at(NEW "/index"))) {
		if (is_there(at(INDEX)) && !keep(at(INDEX), at(OLD "/index")))
			return false;
		if (rename(at(NEW "/index"), at(INDEX)) < 0)
			return false;
	}
	settle();
	return true;
}

static void
work(void)
{
	const char *step = step_get();

	if (strcmp(step, "undo") == 0) {
		say("Putting the version before back");
		if (undo())
			step_set("undone");
		else
			step_set("failed");
		remove_all(at("/boot/kernel.old"));
		remove_all(at(OLD));
	} else if (strcmp(step, "ready") == 0) {
		say("Putting the update in its place");
		if (apply())
			step_set("trying");
		else {
			step_set("failed");
			remove_all(at("/boot/kernel.old"));
			remove_all(at(OLD));
		}
		remove_all(at(NEW));
	}
	say("Done: %s", step_get());
}

#ifdef __FreeBSD__
static bool
mount_writable(bool writable)
{
	static bool checked;
	struct statfs fs;
	char type[] = "ufs", root[] = "/";
	struct iovec v[] = {
		{ __DECONST(char *, "fstype"), 7 }, { type, sizeof(type) },
		{ __DECONST(char *, "fspath"), 7 }, { root, sizeof(root) },
		{ __DECONST(char *, "from"), 5 }, { NULL, 0 },
		/* Without "noro", it stays as it was mounted. */
		{ __DECONST(char *, writable ? "noro" : "ro"), writable ? 5 :
		    3 }, { NULL, 0 },
	};
	pid_t pid;
	int status = 0;

	if (statfs("/", &fs) < 0)
		return false;
	if (writable && !checked) {
		checked = true;
		/* If the computer went off, this gets the disk in order. */
		pid = fork();
		if (pid == 0) {
			execl("/sbin/fsck_ffs", "fsck_ffs", "-p",
			    fs.f_mntfromname, (char *)NULL);
			_exit(127);
		}
		if (pid > 0)
			waitpid(pid, &status, 0);
		if (pid < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
			say("The disk couldn't be checked (%d).", status);
	}
	v[5].iov_base = fs.f_mntfromname;
	v[5].iov_len = strlen(fs.f_mntfromname) + 1;
	if (nmount(v, 8, MNT_UPDATE | (writable ? 0 : MNT_RDONLY)) < 0 ||
	    statfs("/", &fs) < 0)
		return false;
	if (((fs.f_flags & MNT_RDONLY) == 0) == writable)
		return true;
	errno = EROFS;
	return false;
}

static _Noreturn void
as_init(void)
{
	int fd = open("/dev/console", O_RDWR);

	if (fd >= 0) {
		dup2(fd, 0);
		dup2(fd, 1);
		dup2(fd, 2);
	}
	/* The loader only tries this a few times, so this can't go round and
	 * round. */
	if (mount_writable(true)) {
		notes = fopen("/var/log/update.log", "a");
		work();
		if (notes != NULL)
			fclose(notes);
	} else {
		say("The disk can't be written to: %s", strerror(errno));
		/* Nothing has changed, so the system can start as always. */
		tcdrain(STDERR_FILENO);
		for (fd = 0; fd < 3; fd++)
			close(fd);
		execl("/sbin/init", "init", (char *)NULL);
	}
	/* A slow console still has to say all of it. */
	tcdrain(STDERR_FILENO);
	sync();
	mount_writable(false);
	for (;;) {
		reboot(RB_AUTOBOOT);
		sleep(1);
	}
}
#endif

int
main(int argc, char **argv)
{
#ifdef __FreeBSD__
	if (getpid() == 1)
		as_init();
#endif
	/* For tests: in a folder that isn't the system */
	if (argc == 3 && strcmp(argv[1], "-r") == 0) {
		below = argv[2];
		work();
		return 0;
	}
	fprintf(stderr, "bryair-apply: the system starts this itself. To "
	    "update, there is update(8).\n");
	return 2;
}
