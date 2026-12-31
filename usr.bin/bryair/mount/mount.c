/* SPDX-License-Identifier: 0BSD */
/*
 * mount: attach file systems to the directory tree, and list them.
 *
 * Options that every file system knows are flags to nmount(2). All others go to
 * the file system by name, in nmount's list of name and value pairs.
 */
#include <sys/param.h>
#define _WANT_MNTOPTNAMES
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/wait.h>

#include <err.h>
#include <errno.h>
#include <fstab.h>
#include <limits.h>
#include <pwd.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char mountd_pid[] = "/var/run/mountd.pid";

/* File systems with a program of their own, which may do more than nmount. */
static const char *const with_program[] = { "cd9660", "mfs", "msdosfs", "nfs",
    "nullfs", "smbfs", "udf", "unionfs" };

static const struct {
	const char *option;	/* For -o. "no" before it is the opposite. */
	uint64_t flag;
	int inverted;		/* The option turns the flag off. */
	int listed;		/* mount -p shows it. */
} flags[] = {
	{ "ro", MNT_RDONLY, 0, 1 },
	{ "rdonly", MNT_RDONLY, 0, 0 },
	{ "rw", MNT_RDONLY, 1, 0 },
	{ "sync", MNT_SYNCHRONOUS, 0, 1 },
	{ "async", MNT_ASYNC, 0, 1 },
	{ "exec", MNT_NOEXEC, 1, 0 },
	{ "noexec", MNT_NOEXEC, 0, 1 },
	{ "suid", MNT_NOSUID, 1, 0 },
	{ "nosuid", MNT_NOSUID, 0, 1 },
	{ "atime", MNT_NOATIME, 1, 0 },
	{ "noatime", MNT_NOATIME, 0, 1 },
	{ "symfollow", MNT_NOSYMFOLLOW, 1, 0 },
	{ "nosymfollow", MNT_NOSYMFOLLOW, 0, 1 },
	{ "clusterr", MNT_NOCLUSTERR, 1, 0 },
	{ "noclusterr", MNT_NOCLUSTERR, 0, 1 },
	{ "clusterw", MNT_NOCLUSTERW, 1, 0 },
	{ "noclusterw", MNT_NOCLUSTERW, 0, 1 },
	{ "union", MNT_UNION, 0, 1 },
	{ "suiddir", MNT_SUIDDIR, 0, 1 },
	{ "multilabel", MNT_MULTILABEL, 0, 1 },
	{ "acls", MNT_ACLS, 0, 1 },
	{ "nfsv4acls", MNT_NFS4ACLS, 0, 1 },
	{ "automounted", MNT_AUTOMOUNTED, 0, 1 },
	{ "untrusted", MNT_UNTRUSTED, 0, 1 },
	{ "nocover", MNT_NOCOVER, 0, 0 },
	{ "cover", MNT_NOCOVER, 1, 0 },
	{ "emptydir", MNT_EMPTYDIR, 0, 0 },
	{ "force", MNT_FORCE, 0, 0 },
	{ "update", MNT_UPDATE, 0, 0 },
	{ "snapshot", MNT_SNAPSHOT, 0, 0 },
};

static struct {
	int all, dry, late, only_late, update, verbose, fstab_format;
	int force, ro, rw;
	const char *options;	/* From -o. */
	const char *types;	/* From -t. */
} opt;

struct request {
	const char *type, *from, *on;
	char *options[128];
	size_t noptions;
	uint64_t flags;
	const char *program;
	int autoro, failok;
};

/* Whether a type is wanted, for a list such as "ufs,tmpfs" or "nonfs,smbfs". */
static int
type_wanted(const char *type)
{
	const char *s = opt.types;
	int not = 0, listed = 0;

	if (!s)
		return 1;
	if (!strncmp(s, "no", 2)) {
		not = 1;
		s += 2;
	}
	while (*s) {
		size_t n = strcspn(s, ",");

		if (n == strlen(type) && !strncmp(s, type, n))
			listed = 1;
		s += n + (s[n] == ',');
	}
	return listed != not;
}

/* Lists. */

static const struct mntoptnames shown[] = { MNTOPT_NAMES };

static void
show_plain(const struct statfs *m)
{
	uint64_t f = m->f_flags;

	printf("%s on %s (%s", m->f_mntfromname, m->f_mntonname,
	    m->f_fstypename);
	for (size_t i = 0; shown[i].o_name; i++)
		if (f & shown[i].o_opt)
			printf(", %s", shown[i].o_name);
	if (m->f_owner) {
		struct passwd *pw = getpwuid(m->f_owner);

		if (pw)
			printf(", mounted by %s", pw->pw_name);
		else
			printf(", mounted by %u", m->f_owner);
	}
	if (opt.verbose) {
		if (m->f_syncwrites || m->f_asyncwrites)
			printf(", writes: sync %ju async %ju",
			    (uintmax_t)m->f_syncwrites,
			    (uintmax_t)m->f_asyncwrites);
		if (m->f_syncreads || m->f_asyncreads)
			printf(", reads: sync %ju async %ju",
			    (uintmax_t)m->f_syncreads,
			    (uintmax_t)m->f_asyncreads);
		if (m->f_fsid.val[0] || m->f_fsid.val[1]) {
			const unsigned char *id = (const void *)&m->f_fsid;

			printf(", fsid ");
			for (size_t i = 0; i < sizeof(m->f_fsid); i++)
				printf("%02x", id[i]);
		}
		if (m->f_nvnodelistsize)
			printf(", vnodes: count %u ", m->f_nvnodelistsize);
	}
	printf(")\n");
}

/*
 * Prints a field of fstab(5), where spaces and the like are octal, and tabs up
 * to where the next one begins.
 */
static void
print_field(const char *s, int width)
{
	int n = 0;

	for (; *s; s++) {
		if (strchr(" \t\n\\#", *s))
			n += printf("\\%03o", (unsigned char)*s);
		else {
			putchar(*s);
			n++;
		}
	}
	do
		putchar('\t');
	while ((n = (n / 8 + 1) * 8) < width);
}

static void
show_fstab(const struct statfs *m)
{
	struct fstab *entry = getfsfile(m->f_mntonname);
	char options[512];
	int pass = 0;

	print_field(m->f_mntfromname, 24);
	print_field(m->f_mntonname, 24);
	print_field(m->f_fstypename, 8);
	strlcpy(options, m->f_flags & MNT_RDONLY ? "ro" : "rw",
	    sizeof(options));
	for (size_t i = 0; i < nitems(flags); i++)
		if (flags[i].listed && flags[i].flag != MNT_RDONLY &&
		    (m->f_flags & flags[i].flag)) {
			strlcat(options, ",", sizeof(options));
			strlcat(options, flags[i].option, sizeof(options));
		}
	print_field(options, 16);
	/* Without an entry, what fstab(5) would usually have. */
	if (!strcmp(m->f_fstypename, "ufs"))
		pass = strcmp(m->f_mntonname, "/") ? 2 : 1;
	printf("%d %d\n", entry ? entry->fs_freq : pass,
	    entry ? entry->fs_passno : pass);
}

static size_t
mounted(struct statfs **list)
{
	int n = getmntinfo(list, MNT_NOWAIT);

	if (n <= 0)
		err(1, "can't list the mounted file systems");
	return (size_t)n;
}

static void
show_all(void)
{
	struct statfs *list;
	size_t n = mounted(&list);

	for (size_t i = 0; i < n; i++) {
		if (!type_wanted(list[i].f_fstypename) ||
		    ((list[i].f_flags & MNT_IGNORE) && !opt.verbose))
			continue;
		if (opt.fstab_format)
			show_fstab(&list[i]);
		else
			show_plain(&list[i]);
	}
}

/* The newest mount on path or from path, or null. */
static struct statfs *
find_mounted(const char *path, int by_device)
{
	struct statfs *list, *found = NULL;
	size_t n = mounted(&list);

	for (size_t i = 0; i < n; i++)
		if (!strcmp(path, list[i].f_mntonname) ||
		    (by_device && !strcmp(path, list[i].f_mntfromname)))
			found = &list[i];
	return found;
}

/* Building a request. */

static void add_options(struct request *, const char *);

static void
add_option(struct request *r, char *o)
{
	size_t n;

	if (!*o)
		return;
	for (size_t i = 0; i < nitems(flags); i++) {
		int off;

		if (!strcmp(o, flags[i].option))
			off = flags[i].inverted;
		else if (!strncmp(o, "no", 2) && !strcmp(o + 2, flags[i].option))
			off = !flags[i].inverted;
		else
			continue;
		if (off)
			r->flags &= ~flags[i].flag;
		else
			r->flags |= flags[i].flag;
		return;
	}
	if (!strncmp(o, "mountprog=", 10)) {
		r->program = o + 10;
		return;
	}
	if (!strcmp(o, "autoro")) {
		r->autoro = 1;
		return;
	}
	if (!strcmp(o, "failok")) {
		r->failok = 1;
		return;
	}
	/* Only for us or for fstab(5)'s other readers. */
	if (!strcmp(o, "late") || !strcmp(o, "noauto") || !strcmp(o, "auto") ||
	    !strcmp(o, "userquota") || !strncmp(o, "userquota=", 10) ||
	    !strcmp(o, "groupquota") || !strncmp(o, "groupquota=", 11))
		return;
	if (!strcmp(o, "fstab")) {
		struct fstab *entry = getfsfile(r->on);

		if (entry)
			add_options(r, entry->fs_mntops);
		return;
	}
	if (!strcmp(o, "current")) {
		struct statfs *m = find_mounted(r->on, 0);

		if (m)
			r->flags |= m->f_flags & MNT_UPDATEMASK;
		return;
	}
	/* The rightmost of two with the same name wins. */
	n = strcspn(o, "=");
	for (size_t i = 0; i < r->noptions; i++)
		if (!strncmp(r->options[i], o, n) &&
		    (!r->options[i][n] || r->options[i][n] == '=')) {
			r->options[i] = o;
			return;
		}
	if (r->noptions == nitems(r->options))
		errx(1, "too many options");
	r->options[r->noptions++] = o;
}

static void
add_options(struct request *r, const char *list)
{
	char *copy, *word;

	if (!list)
		return;
	if (!(copy = strdup(list)))	/* The request points into it. */
		err(1, NULL);
	while ((word = strsep(&copy, ",")))
		add_option(r, word);
}

/* Carrying it out. */

static void
print_quoted(const char *s)
{
	if (*s && strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
	    "0123456789/._-+=:,@%") == strlen(s))
		printf(" %s", s);
	else {
		printf(" '");
		for (; *s; s++)
			*s == '\'' ? (void)printf("'\\''") : (void)putchar(*s);
		putchar('\'');
	}
}

static int
run_program(const struct request *r, char *path)
{
	char *argv[2 * nitems(r->options) + 2 * nitems(flags) + 8];
	int n = 0, status;
	pid_t pid;

	argv[n++] = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	for (size_t i = 0; i < nitems(flags); i++) {
		/* The first name of each flag is enough. */
		if (flags[i].inverted ||
		    !(r->flags & flags[i].flag) ||
		    !strcmp(flags[i].option, "rdonly"))
			continue;
		argv[n++] = __DECONST(char *, "-o");
		argv[n++] = __DECONST(char *, flags[i].option);
	}
	for (size_t i = 0; i < r->noptions; i++) {
		char *o = r->options[i], *value;

		if (*o != '-') {
			argv[n++] = __DECONST(char *, "-o");
			argv[n++] = o;
			continue;
		}
		/* "-u=fred" becomes "-u fred". */
		if (!(o = strdup(o)))
			err(1, NULL);
		argv[n++] = o;
		if ((value = strchr(o, '='))) {
			*value = '\0';
			argv[n++] = value + 1;
		}
	}
	argv[n++] = __DECONST(char *, r->from);
	argv[n++] = __DECONST(char *, r->on);
	argv[n] = NULL;

	if (opt.dry || opt.verbose) {
		printf("exec: %s", r->program ? path : argv[0]);
		for (int i = 1; i < n; i++)
			print_quoted(argv[i]);
		putchar('\n');
		if (opt.dry)
			return 0;
		fflush(stdout);
	}
	if ((pid = fork()) < 0)
		err(1, "fork");
	if (!pid) {
		execv(path, argv);
		warn("%s", path);
		_exit(1);
	}
	while (waitpid(pid, &status, 0) < 0)
		if (errno != EINTR)
			err(1, "waitpid");
	if (WIFSIGNALED(status))
		warnx("%s: %s", path, strsignal(WTERMSIG(status)));
	return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

static void
add_pair(struct iovec *iov, u_int *n, const char *name, const char *value)
{
	iov[*n].iov_base = __DECONST(char *, name);
	iov[(*n)++].iov_len = strlen(name) + 1;
	iov[*n].iov_base = __DECONST(char *, value);
	iov[(*n)++].iov_len = value ? strlen(value) + 1 : 0;
}

static int
try_nmount(const struct request *r, uint64_t how, char *why, size_t size)
{
	struct iovec iov[2 * nitems(r->options) + 2 * nitems(flags) + 8];
	u_int n = 0;

	*why = '\0';
	add_pair(iov, &n, "fstype", r->type);
	add_pair(iov, &n, "fspath", r->on);
	add_pair(iov, &n, "from", r->from);
	/*
	 * nmount's flags are an int, so newer ones only fit in by name. The
	 * int's top bit would turn all of them on.
	 */
	for (size_t i = 0; i < nitems(flags); i++)
		if (!flags[i].inverted &&
		    flags[i].flag > INT32_MAX && (how & flags[i].flag))
			add_pair(iov, &n, flags[i].option, NULL);
	for (size_t i = 0; i < r->noptions; i++) {
		char *name, *value;

		if ((how & MNT_RDONLY) && !strcmp(r->options[i], "noro"))
			continue;	/* autoro's second try */
		name = strdup(r->options[i]);

		if (!name)
			err(1, NULL);
		if ((value = strchr(name, '=')))
			*value++ = '\0';
		add_pair(iov, &n, name, value);
	}
	/* The file system can write here what it didn't like. */
	iov[n].iov_base = __DECONST(char *, "errmsg");
	iov[n++].iov_len = sizeof("errmsg");
	iov[n].iov_base = why;
	iov[n++].iov_len = size;
	return nmount(iov, n, (int)(how & INT32_MAX));
}

static int
call_nmount(const struct request *r)
{
	char why[256];

	if (opt.dry || opt.verbose) {
		printf("mount -t %s", r->type);
		for (size_t i = 0; i < nitems(flags); i++)
			if (!flags[i].inverted &&
			    strcmp(flags[i].option, "rdonly") &&
			    (r->flags & flags[i].flag))
				printf(" -o %s", flags[i].option);
		for (size_t i = 0; i < r->noptions; i++) {
			printf(" -o");
			print_quoted(r->options[i]);
		}
		print_quoted(r->from);
		print_quoted(r->on);
		putchar('\n');
		if (opt.dry)
			return 0;
		fflush(stdout);
	}
	if (!try_nmount(r, r->flags, why, sizeof(why)))
		return 0;
	if (r->autoro && !(r->flags & MNT_RDONLY) &&
	    (errno == EROFS || errno == EACCES || errno == ENODEV ||
	    errno == EIO || errno == EPERM) &&
	    !try_nmount(r, r->flags | MNT_RDONLY, why, sizeof(why))) {
		if (opt.verbose)
			printf("%s: mounted read-only\n", r->on);
		return 0;
	}
	if (*why)
		warn("%s on %s: %s", r->from, r->on, why);
	else if (errno == ENODEV)
		warnx("%s on %s: the system doesn't know file system type '%s'",
		    r->from, r->on, r->type);
	else
		warn("%s on %s", r->from, r->on);
	return 1;
}

/* Tells mountd(8), as it shares file systems with other machines. */
static void
tell_mountd(void)
{
	FILE *f;
	int pid;

	if (opt.dry || geteuid() || !(f = fopen(mountd_pid, "re")))
		return;
	if (fscanf(f, "%d", &pid) == 1 && pid > 1)
		(void)kill(pid, SIGHUP);
	fclose(f);
}

static int
do_mount(const char *type, const char *from, const char *node,
    const char *fstab_options)
{
	struct request r = { .type = type, .from = from };
	char on[PATH_MAX], program[PATH_MAX], noro[] = "noro";
	struct stat st;
	int status, use_program = 0;

	if (!realpath(node, on) || stat(on, &st)) {
		warn("%s", node);
		return 1;
	}
	r.on = on;
	if (opt.update)
		r.flags |= MNT_UPDATE;
	add_options(&r, fstab_options);
	add_options(&r, opt.options);
	if (opt.force)
		r.flags |= MNT_FORCE;
	if (opt.ro)
		r.flags |= MNT_RDONLY;
	if (opt.rw)
		r.flags &= ~(uint64_t)MNT_RDONLY;
	/* The kernel only makes it writable again if that's said. */
	if ((r.flags & MNT_UPDATE) && !(r.flags & MNT_RDONLY) &&
	    r.noptions < nitems(r.options))
		r.options[r.noptions++] = noro;
	if ((r.flags & MNT_ACLS) && (r.flags & MNT_NFS4ACLS)) {
		warnx("%s: acls and nfsv4acls don't go together", node);
		return 1;
	}

	/* host:/path can only be on another machine. */
	if (!r.type)
		r.type = *from != '/' && strstr(from, ":/") ? "nfs" : "ufs";

	for (size_t i = 0; i < nitems(with_program); i++)
		use_program |= !strcmp(r.type, with_program[i]);
	for (size_t i = 0; i < r.noptions; i++)
		use_program |= *r.options[i] == '-';
	if (r.program)
		strlcpy(program, r.program, sizeof(program));
	else
		snprintf(program, sizeof(program), "/sbin/mount_%s", r.type);
	if (r.program || use_program)
		status = run_program(&r, program);
	else
		status = call_nmount(&r);
	if (status && r.failok) {
		warnx("%s: carrying on, because of failok", node);
		status = 0;
	}
	return status;
}

static int
has_option(const char *list, const char *name)
{
	size_t len = strlen(name);

	while (*list) {
		size_t n = strcspn(list, ",");

		if (n == len && !strncmp(list, name, n))
			return 1;
		list += n + (list[n] == ',');
	}
	return 0;
}

static int
mount_all(void)
{
	struct fstab *e, *entries = NULL;
	size_t n = 0;
	int status = 0;

	/* Copied first, because getfsent(3) has only one place to remember. */
	if (!setfsent())
		errx(1, "can't read %s", getfstab());
	while ((e = getfsent())) {
		if (!(entries = reallocarray(entries, n + 1, sizeof(*entries))))
			err(1, NULL);
		entries[n] = *e;
		if (!(entries[n].fs_spec = strdup(e->fs_spec)) ||
		    !(entries[n].fs_file = strdup(e->fs_file)) ||
		    !(entries[n].fs_vfstype = strdup(e->fs_vfstype)) ||
		    !(entries[n].fs_mntops = strdup(e->fs_mntops)))
			err(1, NULL);
		n++;
	}
	for (size_t i = 0; i < n; i++) {
		char on[PATH_MAX];
		struct statfs *m;
		int late;

		e = &entries[i];
		late = has_option(e->fs_mntops, "late");
		if (!strcmp(e->fs_vfstype, "swap") || *e->fs_file != '/' ||
		    has_option(e->fs_mntops, "noauto") ||
		    (late && !opt.late) || (!late && opt.only_late) ||
		    !type_wanted(e->fs_vfstype))
			continue;
		if (!opt.update && realpath(e->fs_file, on) &&
		    (m = find_mounted(on, 0)) &&
		    !strcmp(m->f_fstypename, e->fs_vfstype)) {
			/* The root is there already, but maybe read-only. */
			if (!strcmp(on, "/")) {
				opt.update = 1;
				status |= do_mount(e->fs_vfstype,
				    m->f_mntfromname, "/", e->fs_mntops);
				opt.update = 0;
			}
			continue;
		}
		status |= do_mount(e->fs_vfstype, e->fs_spec, e->fs_file,
		    e->fs_mntops);
	}
	return status;
}

/* Only a device or a directory was given, so something has to know the rest. */
static int
mount_one(const char *what)
{
	char path[PATH_MAX];
	struct statfs *m;
	struct fstab *e;

	if (!realpath(what, path))
		strlcpy(path, what, sizeof(path));
	if (opt.update) {
		if (!(m = find_mounted(path, 1))) {
			warnx("%s: not mounted", what);
			return 1;
		}
		return do_mount(m->f_fstypename, m->f_mntfromname,
		    m->f_mntonname, NULL);
	}
	if (!(e = getfsfile(path)) && !(e = getfsspec(path)) &&
	    !(e = getfsfile(what)) && !(e = getfsspec(what))) {
		warnx("%s: not in %s; give both a device and a directory", what,
		    getfstab());
		return 1;
	}
	if (!type_wanted(e->fs_vfstype)) {
		warnx("%s: is %s in %s", what, e->fs_vfstype, getfstab());
		return 1;
	}
	/* The root is always there already, and may only be read at first. */
	if (!strcmp(e->fs_file, "/"))
		opt.update = 1;
	return do_mount(strdup(e->fs_vfstype), strdup(e->fs_spec),
	    strdup(e->fs_file), strdup(e->fs_mntops));
}

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: mount [-adfLlpruvw] [-F fstab] [-o options] [-t types]\n"
	    "       mount [-dfpruvw] [-o options] device | directory\n"
	    "       mount [-dfpruvw] [-o options] [-t type] device directory\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	int ch, status = 0;
	char *joined;

	while ((ch = getopt(argc, argv, "adF:fLlno:prt:uvw")) != -1) {
		switch (ch) {
		case 'a': opt.all = 1; break;
		case 'd': opt.dry = 1; break;
		case 'F': setfstab(optarg); break;
		case 'f': opt.force = 1; break;
		case 'L': opt.late = opt.only_late = 1; break;
		case 'l': opt.late = 1; break;
		case 'n': break;
		case 'o':
			if (asprintf(&joined, "%s%s%s",
			    opt.options ? opt.options : "",
			    opt.options ? "," : "", optarg) < 0)
				err(1, NULL);
			opt.options = joined;
			break;
		case 'p': opt.fstab_format = opt.verbose = 1; break;
		case 'r': opt.ro = 1; opt.rw = 0; break;
		case 't': opt.types = optarg; break;
		case 'u': opt.update = 1; break;
		case 'v': opt.verbose = 1; break;
		case 'w': opt.rw = 1; opt.ro = 0; break;
		default: usage();
		}
	}
	argc -= optind;
	argv += optind;
	if (opt.options && has_option(opt.options, "update"))
		opt.update = 1;

	if (opt.fstab_format && !argc && !opt.update && !opt.options)
		show_all();
	else if (opt.all) {
		if (argc)
			usage();
		status = mount_all();
	} else if (argc == 0) {
		if (opt.options || opt.update || opt.force || opt.ro || opt.rw)
			usage();
		show_all();
	} else if (argc == 1)
		status = mount_one(argv[0]);
	else if (argc == 2) {
		if (opt.types && strchr(opt.types, ','))
			errx(1, "%s: only one type fits here", opt.types);
		status = do_mount(opt.types, argv[0], argv[1], NULL);
	} else
		usage();
	if (!status && (opt.all || argc))
		tell_mountd();
	if (fflush(stdout))
		err(1, "stdout");
	return status != 0;
}
