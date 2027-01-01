/* SPDX-License-Identifier: 0BSD */
/*
 * box: run a program from a user's own apps, where it sees only what it's given.
 *
 * The program lives in a jail made for it: the system's folders read-only, the
 * user's apps in /usr/local, a home folder of its own, and the folders of the user
 * that it may use. It runs as the user, and can't become anybody else.
 *
 * This is set-user-ID root, as jails and mounts need that. Everything the user
 * chooses is therefore opened as the user, and used through what was opened.
 */
#include <sys/param.h>
#include <sys/event.h>
#include <sys/mount.h>
#include <sys/procctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/wait.h>

#include <ctype.h>
#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <paths.h>
#include <pwd.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "jails.h"

#define BOXES "/var/run/box"
#define APPS ".apps"
#define STANDIN "/usr/libexec/bryair/box-pw"

enum { APP, COMMAND, INSTALLER };
enum { MOST_MOUNTS = 64, MOST_SHARED = 16, MOST_BOXES = 256 };

static const char system_ruleset[] = "6";	/* devfsrules_box */

static uid_t uid;
static gid_t gid;
static char home[MAXPATHLEN], cwd[MAXPATHLEN];
static const char *name;
static int kind = APP;

/* What the user's settings say about this one */
static char *shared[MOST_SHARED];	/* in the home folder */
static int nshared, whole_home, network = 1;

/* Opened as the user */
static int home_fd = -1, local_fd = -1, var_fd = -1, own_fd = -1, cwd_fd = -1;
static int wayland_fd = -1, bde_fd = -1;	/* the folders they're in */
static char wayland[NAME_MAX + 1], bde[NAME_MAX + 1];

static char box[MAXPATHLEN], top[MAXPATHLEN];
static fsid_t mounts[MOST_MOUNTS];
static int nmounts, stages;

/* What the process that makes the box tells the one that goes into it */
struct news {
	int jid;		/* or 0 when it went wrong, -1: there is one */
	char text[512];
};
static int news_fd = -1;

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: box [-c | -i] name command [argument ...]\n");
	exit(1);
}

static void
as_user(void)
{
	if (seteuid(uid))
		err(1, "seteuid");
}

static void
as_root(void)
{
	if (seteuid(0))
		err(1, "seteuid");
}

/* --- What the user wants, read as the user --- */

static void
share(const char *path)
{
	const char *p = path;

	/* Only a plain way down from the home folder, and never to the apps
	 * themselves: what can change those isn't in a box any more. */
	while (*p) {
		size_t n = strcspn(p, "/");

		if (n == 0 || (n == 1 && *p == '.') ||
		    (n == 2 && p[0] == '.' && p[1] == '.'))
			return;
		p += n + (p[n] == '/');
	}
	if (!*path || nshared == MOST_SHARED || (!strncmp(path, APPS,
	    strlen(APPS)) && (path[strlen(APPS)] == '/' ||
	    !path[strlen(APPS)])))
		return;
	for (int i = 0; i < nshared; i++)
		if (!strcmp(shared[i], path))
			return;
	if (!(shared[nshared++] = strdup(path)))
		err(1, NULL);
}

static char *
trim(char *s)
{
	char *end = s + strlen(s);

	while (isspace((unsigned char)*s))
		s++;
	while (end > s && isspace((unsigned char)end[-1]))
		*--end = '\0';
	return s;
}

/* "firefox.share = Downloads, Pictures" and "firefox.network = no" */
static void
read_settings(void)
{
	int fd = openat(home_fd, APPS "/settings", O_RDONLY | O_CLOEXEC |
	    O_NONBLOCK), said = 0;
	char line[1024], *key, *value, *word;
	size_t n = strlen(name);
	FILE *f = fd < 0 ? NULL : fdopen(fd, "r");

	while (f && fgets(line, sizeof(line), f)) {
		line[strcspn(line, "#\n")] = '\0';
		if (!(value = strchr(line, '=')))
			continue;
		*value++ = '\0';
		key = trim(line);
		value = trim(value);
		if (strncmp(key, name, n) || key[n] != '.')
			continue;
		if (!strcmp(key + n, ".network"))
			network = strcmp(value, "no") != 0;
		else if (!strcmp(key + n, ".share")) {
			said = 1;
			while ((word = strsep(&value, ","))) {
				word = trim(word);
				if (!strcmp(word, "everything"))
					whole_home = 1;
				else if (strcmp(word, "nothing"))
					share(word);
			}
		} else
			warnx("%s/%s/settings: \"%s\" is unknown", home, APPS,
			    key);
	}
	if (f)
		fclose(f);
	if (!said)
		share("Downloads");
}

static int
folder(int at, const char *path, int make)
{
	struct stat st;
	int fd;

	if (make && mkdirat(at, path, 0700) && errno != EEXIST)
		err(1, "%s/%s", home, path);
	fd = openat(at, path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd < 0) {
		if (make)
			err(1, "%s/%s", home, path);
		return -1;
	}
	if (fstat(fd, &st) || st.st_uid != uid) {
		if (make)
			errx(1, "%s/%s belongs to someone else", home, path);
		close(fd);
		return -1;
	}
	return fd;
}

/* A way to the desktop: the folder its socket is in, and the socket's name */
static int
find_socket(const char *path, char *last)
{
	const char *run = getenv("XDG_RUNTIME_DIR"), *slash;
	char full[MAXPATHLEN], in[MAXPATHLEN];
	struct stat st;
	int fd;

	if (!path || !*path)
		return -1;
	if (*path == '/')
		strlcpy(full, path, sizeof(full));
	else if (!run || *run != '/' || (size_t)snprintf(full, sizeof(full),
	    "%s/%s", run, path) >= sizeof(full))
		return -1;
	slash = strrchr(full, '/');
	if (strlcpy(last, slash + 1, NAME_MAX + 1) > NAME_MAX || !*last)
		return -1;
	snprintf(in, sizeof(in), "%.*s/", (int)(slash - full), full);
	fd = open(in, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (fd >= 0 && (fstatat(fd, last, &st, AT_SYMLINK_NOFOLLOW) ||
	    !S_ISSOCK(st.st_mode) || st.st_uid != uid)) {
		close(fd);
		fd = -1;
	}
	return fd;
}

/* What the path is called below the home folder, or NULL */
static const char *
in_home(const char *path)
{
	size_t n = strlen(home);

	return !strncmp(path, home, n) && path[n] == '/' ? path + n + 1 : NULL;
}

static void
gather(void)
{
	char path[MAXPATHLEN];
	const char *in;

	nshared = whole_home = 0;
	cwd_fd = -1;
	if ((home_fd = open(home, O_RDONLY | O_DIRECTORY | O_CLOEXEC)) < 0)
		err(1, "%s", home);
	close(folder(home_fd, APPS, 1));
	local_fd = folder(home_fd, APPS "/local", 1);
	var_fd = folder(home_fd, APPS "/var", 1);
	if (kind == INSTALLER)
		return;
	close(folder(home_fd, APPS "/homes", 1));
	snprintf(path, sizeof(path), APPS "/homes/%s", name);
	own_fd = folder(home_fd, path, 1);
	read_settings();
	wayland_fd = find_socket(getenv("WAYLAND_DISPLAY"), wayland);
	bde_fd = find_socket(getenv("BDE_SOCKET"), bde);
	if (kind != COMMAND || whole_home || !*cwd)
		return;
	if ((in = in_home(cwd)))
		share(in);
	else if (!strcmp(cwd, home))
		warnx("%s can't see the files right in your home folder. "
		    "Start it in a folder of yours instead", name);
	else
		cwd_fd = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
}

/* --- Making the box, as root --- */

static _Noreturn void
fail(const char *fmt, ...)
{
	struct news n = { .jid = 0 };
	va_list ap;
	int e = errno;

	va_start(ap, fmt);
	vsnprintf(n.text, sizeof(n.text), fmt, ap);
	va_end(ap);
	snprintf(n.text + strlen(n.text), sizeof(n.text) - strlen(n.text),
	    ": %s", strerror(e));
	(void)write(news_fd, &n, sizeof(n));

	/* Undone in main's place, as there is no way back up to it. */
	for (int i = nmounts; i-- > 0; ) {
		char id[64];

		snprintf(id, sizeof(id), "FSID:%d:%d", mounts[i].val[0],
		    mounts[i].val[1]);
		(void)unmount(id, MNT_BYFSID | MNT_FORCE);
	}
	if (*box) {
		(void)rmdir(top);
		for (int i = 0; i < stages; i++) {
			char path[MAXPATHLEN + 16];

			snprintf(path, sizeof(path), "%s/%d", box, i);
			(void)rmdir(path);
		}
		(void)rmdir(box);
	}
	_exit(1);
}

static void
put(struct iovec *v, int *n, const char *key, const char *value)
{
	v[(*n)++] = (struct iovec){ __DECONST(char *, key), strlen(key) + 1 };
	v[(*n)++] = (struct iovec){ __DECONST(char *, value),
	    strlen(value) + 1 };
}

/* "from" and "onto" may be ".", for the folder this process is in. */
static void
mount_it(const char *type, const char *from, const char *onto, int flags,
    const char *key, const char *value)
{
	struct iovec v[16];
	struct statfs fs;
	int n = 0;

	if (nmounts == MOST_MOUNTS) {
		errno = EMFILE;
		fail("%s", onto);
	}
	put(v, &n, "fstype", type);
	put(v, &n, "fspath", onto);
	put(v, &n, "from", from);
	if (key)
		put(v, &n, key, value);
	if (nmount(v, (unsigned)n, flags | MNT_NOSUID | MNT_IGNORE))
		fail("mounting %s (%s)", onto, type);
	/* "." is still the folder below what was just mounted on it. */
	if (strcmp(onto, ".")) {
		if (statfs(onto, &fs))
			fail("%s", onto);
		mounts[nmounts++] = fs.f_fsid;
	}
}

static const char *
inside(const char *path)
{
	static char full[2 * MAXPATHLEN];

	snprintf(full, sizeof(full), "%s%s", top, path);
	return full;
}

static void
make_folder(const char *path, mode_t mode)
{
	if (mkdir(inside(path), mode) && errno != EEXIST)
		fail("%s", path);
}

/* All folders on the way to "path", which nobody else can change meanwhile */
static void
make_way(const char *path)
{
	char part[MAXPATHLEN];

	for (const char *p = path; (p = strchr(p + 1, '/')); ) {
		snprintf(part, sizeof(part), "%.*s", (int)(p - path), path);
		make_folder(part, 0755);
	}
	make_folder(path, 0755);
}

static void
mount_fd(int fd, const char *onto, int flags)
{
	if (fchdir(fd))
		fail("%s", onto);
	mount_it("nullfs", ".", inside(onto), flags, NULL, NULL);
	if (chdir("/"))
		fail("/");
}

/*
 * A folder of the user's goes to the same place in the box's home, which the user
 * and the program can change at any time. So the way there is walked without
 * following links, and what's mounted on is the folder at its end, however it's
 * called by then. It's always one of the box's own, never one of the system.
 */
static void
mount_shared(const char *path)
{
	char stage[MAXPATHLEN], part[NAME_MAX + 1], id[MAXPATHLEN];
	int from, at, next, before;
	struct statfs *all;
	const char *p = path;

	as_user();
	from = openat(home_fd, path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	as_root();
	if (from < 0)
		return;
	if ((at = open(inside(home), O_RDONLY | O_DIRECTORY | O_CLOEXEC)) < 0)
		fail("%s", home);
	as_user();
	while (at >= 0 && *p) {
		size_t n = strcspn(p, "/");

		if (n >= sizeof(part)) {
			close(at);
			at = -1;
			break;
		}
		memcpy(part, p, n);
		part[n] = '\0';
		(void)mkdirat(at, part, 0700);
		next = openat(at, part, O_RDONLY | O_DIRECTORY | O_NOFOLLOW |
		    O_CLOEXEC);
		close(at);
		at = next;
		p += n + (p[n] == '/');
	}
	as_root();
	if (at < 0) {
		close(from);
		return;
	}
	snprintf(stage, sizeof(stage), "%s/%d", box, stages);
	if (mkdir(stage, 0700))
		fail("%s", stage);
	stages++;
	if (fchdir(from))
		fail("%s", path);
	mount_it("nullfs", ".", stage, 0, NULL, NULL);
	if (fchdir(at))
		fail("%s", path);
	before = getfsstat(NULL, 0, MNT_NOWAIT);
	mount_it("nullfs", stage, ".", 0, NULL, NULL);
	/* Find it by where it comes from, as no path is safe to use here. */
	snprintf(id, sizeof(id), "%s", stage);
	before += 32;
	if (!(all = calloc((size_t)before, sizeof(*all))))
		fail("memory");
	before = getfsstat(all, before * (long)sizeof(*all), MNT_NOWAIT);
	for (int i = 0; i < before; i++)
		if (!strcmp(all[i].f_mntfromname, id) &&
		    nmounts < MOST_MOUNTS)
			mounts[nmounts++] = all[i].f_fsid;
	free(all);
	close(from);
	close(at);
	if (chdir("/"))
		fail("/");
}

static void
mount_socket(int fd, const char *from, const char *onto)
{
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	struct stat st;
	int s;

	/* It can only be mounted on another socket. */
	if (strlcpy(a.sun_path, inside(onto), sizeof(a.sun_path)) >=
	    sizeof(a.sun_path) || (s = socket(AF_UNIX, SOCK_STREAM |
	    SOCK_CLOEXEC, 0)) < 0)
		fail("%s", onto);
	if (bind(s, (struct sockaddr *)&a, sizeof(a)))
		fail("%s", onto);
	close(s);
	if (fchdir(fd))
		fail("%s", onto);
	mount_it("nullfs", from, inside(onto), 0, NULL, NULL);
	if (chdir("/"))
		fail("/");
	/* The name could have become a link to someone else's by now. */
	if (stat(inside(onto), &st) || !S_ISSOCK(st.st_mode) ||
	    st.st_uid != uid) {
		errno = EPERM;
		fail("%s", from);
	}
}

static void
mount_all(void)
{
	static const char *const system[] = { "/bin", "/sbin", "/lib",
	    "/libexec", "/usr", "/etc" };
	char size[32];
	unsigned long memory = 0;
	size_t n = sizeof(memory);
	int ro = kind == INSTALLER ? 0 : MNT_RDONLY;
	struct stat st;

	if (sysctlbyname("hw.physmem", &memory, &n, NULL, 0) || !memory)
		fail("hw.physmem");
	snprintf(size, sizeof(size), "%lu", memory / 2);
	mount_it("tmpfs", "tmpfs", top, 0, "size", size);
	if (chmod(top, 0755))
		fail("%s", top);
	for (size_t i = 0; i < nitems(system); i++) {
		make_folder(system[i], 0755);
		mount_it("nullfs", system[i], inside(system[i]), MNT_RDONLY,
		    NULL, NULL);
	}
	make_folder("/dev", 0755);
	mount_it("devfs", "devfs", inside("/dev"), 0, "ruleset",
	    system_ruleset);
	/* Without its rules, everything would be there. */
	if (!lstat(inside("/dev/mem"), &st) || !lstat(inside("/dev/kmem"),
	    &st) || !lstat(inside("/dev/io"), &st)) {
		errno = EPERM;
		fail("the rules for devices (devfsrules_box) aren't there");
	}
	mount_it("fdescfs", "fdescfs", inside("/dev/fd"), 0, NULL, NULL);
	make_folder("/tmp", 0700);
	make_folder("/run", 0700);
	if (chmod(inside("/tmp"), 01777))
		fail("/tmp");
	mount_fd(local_fd, "/usr/local", ro);
	make_folder("/var", 0755);
	mount_fd(var_fd, "/var", ro);
	if (kind == INSTALLER)
		mount_it("nullfs", STANDIN, inside("/usr/sbin/pw"),
		    MNT_RDONLY, NULL, NULL);
	if (!lstat(inside("/usr/home"), &st) && S_ISDIR(st.st_mode) &&
	    strncmp(home, "/usr/home/", 10))
		mount_it("tmpfs", "tmpfs", inside("/usr/home"), MNT_RDONLY,
		    NULL, NULL);
	if (kind != INSTALLER) {
		if (!strncmp(home, "/usr/", 5)) {
			/* The others' folders next to it are gone with this. */
			char up[MAXPATHLEN];

			strlcpy(up, home, sizeof(up));
			*strrchr(up, '/') = '\0';
			mount_it("tmpfs", "tmpfs", inside(up), 0, NULL, NULL);
		}
		make_way(home);
		mount_fd(whole_home ? home_fd : own_fd, home, 0);
		if (!whole_home)
			for (int i = 0; i < nshared; i++)
				mount_shared(shared[i]);
		if (wayland_fd >= 0)
			mount_socket(wayland_fd, wayland, "/run/wayland");
		if (bde_fd >= 0)
			mount_socket(bde_fd, bde, "/run/bde");
	}
	/* Where a command was started, unless that's one of the folders that
	 * the box has anyway */
	if (cwd_fd >= 0) {
		static const char *const has[] = { "/bin", "/sbin", "/lib",
		    "/libexec", "/usr", "/etc", "/dev", "/var", "/run",
		    "/home", "/root" };
		size_t i, len;

		for (i = 0; i < nitems(has); i++) {
			len = strlen(has[i]);
			if (!strncmp(cwd, has[i], len) && (cwd[len] == '/' ||
			    !cwd[len]))
				break;
		}
		if (i == nitems(has) && cwd[0] == '/' && cwd[1]) {
			make_way(cwd);
			mount_fd(cwd_fd, cwd, 0);
		}
	}
	if (chown(inside("/run"), uid, gid))
		fail("/run");
}

static int
make_jail(const char *jail_name)
{
	int ip = network ? JAIL_SYS_INHERIT : JAIL_SYS_DISABLE;
	const struct jail_part parts[] = {
		JAIL_TEXT("name", jail_name),
		JAIL_TEXT("path", top),
		JAIL_ON("persist"),
		JAIL_NUMBER("host", JAIL_SYS_INHERIT),
		JAIL_NUMBER("ip4", ip),
		JAIL_NUMBER("ip6", ip),
		JAIL_NUMBER("enforce_statfs", 2),
		JAIL_NUMBER("children.max", 0),
		JAIL_ON("allow.nochflags"),
		JAIL_ON("allow.noraw_sockets"),
		JAIL_ON("allow.noset_hostname"),
		JAIL_ON("allow.nosysvipc"),
		JAIL_ON("allow.nosocket_af"),
		JAIL_ON("allow.nomount"),
		/* The user can stop their own programs. */
		JAIL_ON("allow.unprivileged_parent_tampering"),
	};
	char why[JAIL_WHY];
	int jid = jail_make(parts, nitems(parts), JAIL_CREATE, why);

	if (jid < 0 && errno != EEXIST)
		fail("jail (%s)", why);
	return jid;
}

static void
clean_up(void)
{
	char id[MAXPATHLEN + 16];

	for (int i = nmounts; i-- > 0; ) {
		snprintf(id, sizeof(id), "FSID:%d:%d", mounts[i].val[0],
		    mounts[i].val[1]);
		for (int tries = 0; unmount(id, MNT_BYFSID | (tries < 5 ? 0 :
		    MNT_FORCE)) && errno == EBUSY && tries < 6; tries++)
			usleep(20000);
	}
	for (int i = 0; i < stages; i++) {
		snprintf(id, sizeof(id), "%s/%d", box, i);
		(void)rmdir(id);
	}
	(void)rmdir(top);
	(void)rmdir(box);
}

/* One user can't fill the system with boxes. */
static void
count_boxes(void)
{
	char mine[32];
	struct dirent *d;
	DIR *dir = opendir(BOXES);
	int n = 0;

	if (!dir)
		fail("%s", BOXES);
	snprintf(mine, sizeof(mine), "%u.", uid);
	while ((d = readdir(dir)))
		n += !strncmp(d->d_name, mine, strlen(mine));
	closedir(dir);
	if (n >= MOST_BOXES) {
		errno = EAGAIN;
		fail("%d programs are running in boxes", n);
	}
}

/*
 * This process makes the box, waits until nothing is left in it, and takes it down.
 * It's root's alone, so that the user can't stop it halfway.
 */
static _Noreturn void
keeper(const char *jail_name, int go_fd)
{
	struct news n = { .jid = 0 };
	struct kevent ev;
	struct stat st;
	char went, why[JAIL_WHY];
	int null, kq, jid;

	setsid();
	/* The groups stay the user's: they count when it opens things as the
	 * user. */
	if (setgid(gid) || setuid(0))
		fail("setuid");
	if ((null = open(_PATH_DEVNULL, O_RDWR)) < 0)
		fail(_PATH_DEVNULL);
	for (int i = 0; i < 3; i++)
		dup2(null, i);
	if (null > 2)
		close(null);
	umask(022);
	if (mkdir(BOXES, 0700) && errno != EEXIST)
		fail(BOXES);
	if (lstat(BOXES, &st) || !S_ISDIR(st.st_mode) || st.st_uid ||
	    (st.st_mode & (S_IRWXG | S_IRWXO))) {
		errno = EPERM;
		fail(BOXES);
	}
	count_boxes();
	snprintf(box, sizeof(box), "%s/%u.XXXXXX", BOXES, uid);
	if (!mkdtemp(box)) {
		*box = '\0';
		fail(BOXES);
	}
	snprintf(top, sizeof(top), "%s/r", box);
	if (mkdir(top, 0700))
		fail("%s", top);
	mount_all();
	jid = make_jail(jail_name);
	if (jid < 0) {
		n.jid = -1;
		(void)write(news_fd, &n, sizeof(n));
		clean_up();
		_exit(0);
	}
	if ((kq = kqueue()) < 0) {
		(void)jail_remove(jid);
		fail("kqueue");
	}
	EV_SET(&ev, jid, EVFILT_JAIL, EV_ADD, NOTE_JAIL_REMOVE, 0, NULL);
	if (kevent(kq, &ev, 1, NULL, 0, NULL)) {
		(void)jail_remove(jid);
		fail("kevent");
	}
	n.jid = jid;
	(void)write(news_fd, &n, sizeof(n));
	close(news_fd);
	/* Once somebody is in there, it ends with the last one to leave. */
	if (read(go_fd, &went, 1) != 1 || jail_make((struct jail_part[]){
	    JAIL_NUMBER("jid", jid), JAIL_ON("nopersist") }, 2, JAIL_UPDATE,
	    why) < 0)
		(void)jail_remove(jid);
	closefrom(kq + 1);
	for (;;) {
		int got = kevent(kq, NULL, 0, &ev, 1, NULL);

		if (got == 1 || (got < 0 && errno != EINTR))
			break;
	}
	clean_up();
	_exit(0);
}

/* Makes a box and goes into it. Returns 0 if there is one by that name. */
static int
new_box(const char *jail_name)
{
	int up[2], down[2], status;
	struct news n;
	ssize_t got;
	pid_t pid;

	as_user();
	gather();
	as_root();
	if (pipe2(up, O_CLOEXEC) || pipe2(down, O_CLOEXEC))
		err(1, "pipe");
	if ((pid = fork()) < 0)
		err(1, "fork");
	if (!pid) {
		close(up[0]);
		close(down[1]);
		news_fd = up[1];
		/* Twice, so that it isn't a child of the program */
		if ((pid = fork()))
			_exit(pid < 0);
		keeper(jail_name, down[0]);
	}
	close(up[1]);
	close(down[0]);
	/* Nobody gets into a jail with a folder open that's outside of it. */
	close(home_fd);
	close(local_fd);
	close(var_fd);
	if (own_fd >= 0)
		close(own_fd);
	if (cwd_fd >= 0)
		close(cwd_fd);
	if (wayland_fd >= 0)
		close(wayland_fd);
	if (bde_fd >= 0)
		close(bde_fd);
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	got = read(up[0], &n, sizeof(n));
	if (got != (ssize_t)sizeof(n))
		errx(1, "the box couldn't be made");
	if (!n.jid)
		errx(1, "%s", n.text);
	if (n.jid > 0) {
		if (jail_attach(n.jid))
			err(1, "jail_attach");
		if (write(down[1], "", 1) != 1)
			err(1, "pipe");
	}
	close(up[0]);
	close(down[1]);
	return n.jid > 0;
}

/* --- Inside --- */

/* Not the others: wheel and operator can do more than an app should. */
static gid_t keep[3];
static int nkeep;

/* Looking them up in the box, as root, could run code of the user's. */
static void
choose_groups(void)
{
	gid_t groups[NGROUPS_MAX + 1];
	static const char *const useful[] = { "video", "audio" };
	int n = getgroups(nitems(groups), groups);

	keep[nkeep++] = gid;
	for (size_t i = 0; i < nitems(useful); i++) {
		struct group *g = getgrnam(useful[i]);

		for (int j = 0; g && j < n; j++)
			if (groups[j] == g->gr_gid && g->gr_gid != gid) {
				keep[nkeep++] = g->gr_gid;
				break;
			}
	}
	endgrent();
}

/* Between going into the box and this, nothing of the user's may be used. */
static void
become_user(void)
{
	int on = PROC_NO_NEW_PRIVS_ENABLE;

	if (setgroups(nkeep, keep) || setgid(gid) || setuid(uid))
		err(1, "becoming the user");
	if (getuid() != uid || geteuid() != uid || !setuid(0) || !seteuid(0))
		errx(1, "couldn't become the user");
	if (procctl(P_PID, 0, PROC_NO_NEW_PRIVS_CTL, &on))
		err(1, "procctl");
}

static void
set(const char *key, const char *value)
{
	if (setenv(key, value, 1))
		err(1, NULL);
}

static void
environment(void)
{
	static const char *const gone[] = { "BDE_SESSION", "XDG_DATA_HOME",
	    "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME",
	    "XDG_CONFIG_DIRS", "XDG_DATA_DIRS", "TMPDIR", "SSH_AUTH_SOCK",
	    "DBUS_SESSION_BUS_ADDRESS", "XAUTHORITY", "DISPLAY", "ENV",
	    "LD_LIBRARY_PATH", "LD_PRELOAD", "BDE_SOCKET",
	    "WAYLAND_DISPLAY", "WAYLAND_SOCKET" };
	struct stat st;

	for (size_t i = 0; i < nitems(gone); i++)
		(void)unsetenv(gone[i]);
	set("HOME", kind == INSTALLER ? "/tmp" : home);
	set("PATH", "/sbin:/bin:/usr/sbin:/usr/bin:/usr/local/sbin:"
	    "/usr/local/bin");
	set("XDG_RUNTIME_DIR", "/run");
	/* ldconfig's own list leaves out folders that aren't root's. */
	set("LD_ELF_HINTS_PATH", "/var/db/box.hints");
	/* As they are in the box, which may be an older one than this */
	if (!stat("/run/wayland", &st))
		set("WAYLAND_DISPLAY", "/run/wayland");
	if (!stat("/run/bde", &st))
		set("BDE_SOCKET", "/run/bde");
}

/* Say so when it's given a file that it can't see. */
static void
check_files(int argc, char **argv, const int *there)
{
	for (int i = 1; i < argc; i++)
		if (there[i] && access(argv[i], F_OK)) {
			warnx("%s can't see %s. To let it see a folder of "
			    "yours, write this in ~/" APPS "/settings:\n"
			    "     %s.share = Downloads, FOLDER", name, argv[i],
			    name);
			return;
		}
}

int
main(int argc, char **argv)
{
	char jail_name[MAXHOSTNAMELEN];
	struct passwd *pw;
	struct stat st;
	mode_t mask;
	int ch, *there;

	/* Nothing may land in a file that takes the place of the first three. */
	while ((ch = open(_PATH_DEVNULL, O_RDWR)) >= 0 && ch <= 2)
		;
	closefrom(3);
	for (int i = 0; i < 3; i++)
		if (fstat(i, &st) || S_ISDIR(st.st_mode))
			return 1;	/* a folder would be a way out */
	setprogname("box");
	while ((ch = getopt(argc, argv, "+ci")) != -1)
		switch (ch) {
		case 'c': kind = COMMAND; break;
		case 'i': kind = INSTALLER; break;
		default: usage();
		}
	argc -= optind;
	argv += optind;
	if (argc < 2)
		usage();
	name = *argv++;
	argc--;
	if (!isalnum((unsigned char)*name) || strlen(name) > 64)
		errx(1, "%s: this can't be an app's name", name);
	for (const char *p = name; *p; p++)
		if (!isalnum((unsigned char)*p) && !strchr("._+-", *p))
			errx(1, "%s: this can't be an app's name", name);
	if (geteuid())
		errx(1, "it can't work here: it isn't installed for root, or "
		    "this is a box already");
	uid = getuid();
	if (!uid)
		errx(1, "root has no apps of its own");
	if (!(pw = getpwuid(uid)))
		errx(1, "there's no account with the ID %u", uid);
	gid = pw->pw_gid;
	choose_groups();

	mask = umask(077);
	as_user();
	if (!realpath(pw->pw_dir, home))
		err(1, "%s", pw->pw_dir);
	if (!strchr(home + 1, '/'))
		errx(1, "%s: this home folder can't be in a box", home);
	if (kind == INSTALLER || !getcwd(cwd, sizeof(cwd)))
		*cwd = '\0';
	if (!(there = calloc((size_t)argc, sizeof(*there))))
		err(1, NULL);
	for (int i = 1; i < argc; i++)
		there[i] = *argv[i] != '-' && !access(argv[i], F_OK);
	as_root();

	/* A dot in a jail's name would mean something. */
	snprintf(jail_name, sizeof(jail_name), "box_%u_%s", uid, name);
	for (char *p = jail_name; *p; p++)
		if (*p == '.')
			*p = ':';
	if (kind != APP) {
		snprintf(jail_name + strlen(jail_name), sizeof(jail_name) -
		    strlen(jail_name), "_%d", getpid());
		if (!new_box(jail_name))
			errx(1, "%s: there is one already", jail_name);
	} else
		/* All windows of an app are in one box, as they work together. */
		for (int tries = 0;; tries++) {
			int jid = jail_find(jail_name);

			if ((jid > 0 && !jail_attach(jid)) ||
			    new_box(jail_name))
				break;
			if (tries == 50)
				errx(1, "%s: the box is there but can't be "
				    "used", name);
			usleep(100000);
		}
	become_user();
	umask(mask);
	if ((!*cwd || chdir(cwd)) && (kind == INSTALLER || chdir(home)) &&
	    chdir("/"))
		err(1, "/");
	environment();
	if (kind != INSTALLER)
		check_files(argc, argv, there);
	closefrom(3);
	execvp(*argv, argv);
	if (errno == ENOENT)
		errx(127, "%s: not found", *argv);
	err(126, "%s", *argv);
}
