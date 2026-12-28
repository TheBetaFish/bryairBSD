/* SPDX-License-Identifier: 0BSD */
#include "proc.h"

#include <sys/jail.h>
#include <sys/stat.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <jail.h>
#include <limits.h>
#include <paths.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void *
xrealloc(void *old, size_t count, size_t size)
{
	void *p = reallocarray(old, count ? count : 1, size);

	if (!p)
		err(1, NULL);
	return p;
}

const char *
base_name(const char *path)
{
	const char *slash = strrchr(path, '/');

	return slash ? slash + 1 : path;
}

/*
 * Reads a sysctl whose size can change between asking for the size and asking
 * for the data. The result has room for one '\0' more than its length.
 */
static char *
read_mib(const int *mib, u_int n, size_t *len)
{
	char *buf = NULL;
	size_t size = 0;

	if (sysctl(mib, n, NULL, &size, NULL, 0))
		return NULL;
	for (;;) {
		size_t got = size += size / 8 + 256;

		buf = xrealloc(buf, size + 1, 1);
		if (!sysctl(mib, n, buf, &got, NULL, 0)) {
			buf[got] = 0;
			*len = got;
			return buf;
		}
		if (errno != ENOMEM) {
			int e = errno;

			free(buf);
			errno = e;
			return NULL;
		}
	}
}

struct kinfo_proc *
proc_list(int threads, size_t *count)
{
	int mib[] = { CTL_KERN, KERN_PROC,
	    KERN_PROC_PROC | (threads ? KERN_PROC_INC_THREAD : 0) };
	size_t len;
	char *raw = read_mib(mib, nitems(mib), &len);
	struct kinfo_proc *list = (struct kinfo_proc *)(void *)raw;

	if (!raw)
		err(1, "can't read the process list");
	if (len && ((size_t)list->ki_structsize != sizeof(*list)))
		errx(1, "the kernel's process list doesn't match this program; "
		    "build both from the same source");
	*count = len / sizeof(*list);
	return list;
}

char *
proc_strings(pid_t pid, int what, size_t *len)
{
	int mib[] = { CTL_KERN, KERN_PROC, what, pid };
	size_t got;
	char *s = read_mib(mib, nitems(mib), &got);

	if (s && !got) {
		free(s);
		s = NULL;
	}
	if (len)
		*len = s ? got : 0;
	return s;
}

/* Opens a file as process pid would. */
static int
open_as(pid_t pid, const char *path)
{
	int mib[] = { CTL_KERN, KERN_PROC, KERN_PROC_CWD, pid };
	struct kinfo_file cwd;
	size_t len = sizeof(cwd);
	int dir, fd;

	if (*path == '/')
		return open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (sysctl(mib, nitems(mib), &cwd, &len, NULL, 0) || !len)
		return -1;
	if ((dir = open(cwd.kf_path, O_SEARCH | O_DIRECTORY | O_CLOEXEC)) < 0)
		return -1;
	fd = openat(dir, path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	close(dir);
	return fd;
}

/*
 * A script's process is its interpreter's, with the script as an argument. So
 * is "less script", so see if the script's first line asks for this program.
 */
static int
runs_script(pid_t pid, const char *name, int path)
{
	char line[256], *word, *next = line;
	const char *script, *end;
	struct stat st;
	size_t len;
	ssize_t n = 0;
	int fd, found = 0;
	char *args = proc_strings(pid, KERN_PROC_ARGS, &len);

	if (!args)
		return 0;
	end = args + len;
	script = args + strlen(args) + 1;
	/* The first line can give the interpreter one option. */
	if (script < end && *script == '-')
		script += strlen(script) + 1;
	if (script < end && !strcmp(path ? script : base_name(script), name) &&
	    (fd = open_as(pid, script)) >= 0) {
		if (!fstat(fd, &st) && S_ISREG(st.st_mode))
			n = read(fd, line, sizeof(line) - 1);
		close(fd);
		line[n > 0 ? n : 0] = '\0';
		line[strcspn(line, "\n")] = '\0';
		if (!strncmp(line, "#!", 2))
			for (next += 2; !found && (word = strsep(&next, " \t"));)
				found = *word && !strcmp(word, args);
	}
	free(args);
	return found;
}

int
proc_named(const struct kinfo_proc *p, const char *name)
{
	int path = strchr(name, '/') != NULL, match = 0;
	char *s;

	if (!path && !strcmp(p->ki_comm, name))
		return 1;
	/* The kernel cuts names off at COMMLEN. */
	if (path || (strlen(name) > COMMLEN &&
	    !strncmp(p->ki_comm, name, COMMLEN))) {
		if ((s = proc_strings(p->ki_pid, KERN_PROC_PATHNAME, NULL)))
			match = !strcmp(path ? s : base_name(s), name);
		free(s);
	}
	return match || runs_script(p->ki_pid, name, path);
}

static int
number(const char *s, long long max, long long *out)
{
	const char *problem;

	*out = strtonum(s, 0, max, &problem);
	return !problem;
}

uid_t
parse_user(const char *s)
{
	struct passwd *pw = getpwnam(s);
	long long n;

	if (pw)
		return pw->pw_uid;
	if (!number(s, UID_MAX, &n))
		errx(1, "%s: no such user", s);
	return (uid_t)n;
}

gid_t
parse_group(const char *s)
{
	struct group *gr = getgrnam(s);
	long long n;

	if (gr)
		return gr->gr_gid;
	if (!number(s, GID_MAX, &n))
		errx(1, "%s: no such group", s);
	return (gid_t)n;
}

int
parse_jail(const char *s)
{
	int id;

	if (!strcmp(s, "0"))
		return 0;
	if ((id = jail_getid(s)) < 0)
		errx(1, "%s: no such jail", s);
	return id;
}

pid_t
parse_pid(const char *s)
{
	long long n;

	if (!number(s, INT_MAX, &n))
		errx(1, "%s: not a process ID", s);
	return (pid_t)n;
}

/* Accepts /dev/ttyv0, ttyv0, v0, pts/3 and 3. */
dev_t
parse_tty(const char *s)
{
	static const char *const before[] = { _PATH_DEV, _PATH_DEV "tty",
	    _PATH_DEV "pts/" };
	char path[PATH_MAX];
	struct stat st;

	for (size_t i = 0; i < nitems(before); i++) {
		strlcpy(path, *s == '/' ? "" : before[i], sizeof(path));
		if (strlcat(path, s, sizeof(path)) < sizeof(path) &&
		    !stat(path, &st) && S_ISCHR(st.st_mode))
			return st.st_rdev;
	}
	errx(1, "%s: no such terminal", s);
}
