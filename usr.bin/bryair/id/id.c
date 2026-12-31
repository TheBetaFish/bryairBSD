/* SPDX-License-Identifier: 0BSD */
/* id: who someone is, and which groups they are in. */
#include <sys/param.h>
#include <sys/mac.h>

#ifdef AUDIT
#include <bsm/audit.h>
#endif
#include <err.h>
#include <errno.h>
#include <grp.h>
#include <login_cap.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct passwd *who;	/* NULL is this process itself */
static gid_t *groups;
static int ngroups;

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: id [user]\n"
	    "       id -A\n"
	    "       id -G [-n] [user]\n"
	    "       id -M\n"
	    "       id -P [user]\n"
	    "       id -c\n"
	    "       id -d [user]\n"
	    "       id -g [-nr] [user]\n"
	    "       id -p [user]\n"
	    "       id -s [user]\n"
	    "       id -u [-nr] [user]\n");
	exit(1);
}

static const char *
user_name(uid_t id)
{
	struct passwd *pw = getpwuid(id);

	return pw ? pw->pw_name : NULL;
}

static const char *
group_name(gid_t id)
{
	struct group *g = getgrgid(id);

	return g ? g->gr_name : NULL;
}

static void
add(gid_t id)
{
	for (int i = 0; i < ngroups; i++)
		if (groups[i] == id)
			return;
	groups[ngroups++] = id;
}

/* All the groups, each only once. The effective one has its own place if it
 * isn't the real one, and is only among them for -G. */
static void
find_groups(int effective)
{
	int most = (int)sysconf(_SC_NGROUPS_MAX) + 1, n = most;
	gid_t *list = calloc((size_t)most, sizeof(*list));

	groups = calloc((size_t)most + 2, sizeof(*groups));
	if (!list || !groups)
		err(1, NULL);
	if (who) {
		(void)getgrouplist(who->pw_name, who->pw_gid, list, &n);
		n = MIN(n, most);
		add(who->pw_gid);
	} else {
		if ((n = getgroups(most, list)) < 0)
			err(1, "getgroups");
		if (effective)
			add(getegid());
		add(getgid());
	}
	for (int i = 0; i < n; i++)
		add(list[i]);
	free(list);
}

static void
print_one(const char *what, unsigned id, const char *name)
{
	printf("%s=%u", what, id);
	if (name)
		printf("(%s)", name);
}

static void
print_all(void)
{
	uid_t uid = who ? who->pw_uid : getuid();
	gid_t gid = who ? who->pw_gid : getgid();

	print_one("uid", uid, user_name(uid));
	print_one(" gid", gid, group_name(gid));
	if (!who && geteuid() != uid)
		print_one(" euid", geteuid(), user_name(geteuid()));
	if (!who && getegid() != gid)
		print_one(" egid", getegid(), group_name(getegid()));
	fputs(" groups", stdout);
	for (int i = 0; i < ngroups; i++) {
		const char *name = group_name(groups[i]);

		printf(name ? "%c%u(%s)" : "%c%u", i ? ',' : '=', groups[i],
		    name);
	}
	putchar('\n');
}

static void
print_groups(int names, char between)
{
	for (int i = 0; i < ngroups; i++) {
		const char *name = names ? group_name(groups[i]) : NULL;

		if (i)
			putchar(between);
		if (name)
			fputs(name, stdout);
		else
			printf("%u", groups[i]);
	}
	putchar('\n');
}

static void
print_id(unsigned id, const char *name)
{
	if (name)
		puts(name);
	else
		printf("%u\n", id);
}

static void
print_line(const char *what, unsigned id, const char *name)
{
	printf("%s\t", what);
	print_id(id, name);
}

static void
print_readable(void)
{
	if (who)
		print_line("uid", who->pw_uid, who->pw_name);
	else {
		const char *login = getlogin(), *name = user_name(getuid());

		if (login && (!name || strcmp(login, name)))
			printf("login\t%s\n", login);
		print_line("uid", getuid(), name);
		if (geteuid() != getuid())
			print_line("euid", geteuid(), user_name(geteuid()));
		if (getegid() != getgid())
			print_line("rgid", getgid(), group_name(getgid()));
	}
	fputs("groups\t", stdout);
	print_groups(1, ' ');
}

static void
print_audit(void)
{
#ifdef AUDIT
	auditinfo_addr_t a;
	auditinfo_t old;

	/* The older call only works without an IPv6 address. */
	if (!getaudit(&old)) {
		printf("auid=%d\nmask.success=0x%08x\nmask.failure=0x%08x\n"
		    "asid=%d\ntermid.port=0x%08jx\ntermid.machine=0x%08x\n",
		    old.ai_auid, old.ai_mask.am_success,
		    old.ai_mask.am_failure, old.ai_asid,
		    (uintmax_t)old.ai_termid.port, old.ai_termid.machine);
		return;
	}
	if (getaudit_addr(&a, sizeof(a)))
		err(1, "getaudit");
	printf("auid=%d\nmask.success=0x%08x\nmask.failure=0x%08x\n"
	    "asid=%d\ntermid_addr.port=0x%08jx\n", a.ai_auid,
	    a.ai_mask.am_success, a.ai_mask.am_failure, a.ai_asid,
	    (uintmax_t)a.ai_termid.at_port);
	for (int i = 0; i < 4; i++)
		printf("termid_addr.addr[%d]=0x%08x\n", i,
		    a.ai_termid.at_addr[i]);
#else
	errx(1, "this system has no audit(4)");
#endif
}

static void
print_label(void)
{
	mac_t label;
	char *text;

	if (mac_prepare_process_label(&label) || mac_get_proc(label) ||
	    mac_to_text(label, &text))
		err(1, "can't get the label");
	puts(text);
}

static void
print_class(void)
{
	char name[MAXLOGNAME];

	if (getloginclass(name, sizeof(name)))
		err(1, "getloginclass");
	puts(name);
}

static void
print_entry(const struct passwd *p)
{
	printf("%s:%s:%d:%d:%s:%jd:%jd:%s:%s:%s\n", p->pw_name, p->pw_passwd,
	    p->pw_uid, p->pw_gid, p->pw_class, (intmax_t)p->pw_change,
	    (intmax_t)p->pw_expire, p->pw_gecos, p->pw_dir, p->pw_shell);
}

/* A name, or the number of a user */
static void
find_user(const char *s)
{
	const char *problem;
	uid_t id;

	who = getpwnam(s);
	if (!who) {
		id = (uid_t)strtonum(s, 0, UINT_MAX, &problem);
		if (!problem)
			who = getpwuid(id);
	}
	if (!who)
		errx(1, "%s: no such user", s);
}

int
main(int argc, char **argv)
{
	int ch, what = 0, names = 0, real = 0;

	while ((ch = getopt(argc, argv, "AGMPacdgnprsu")) != -1) {
		if (ch == 'n')
			names = 1;
		else if (ch == 'r')
			real = 1;
		else if (ch == '?' || (ch != 'a' && what))
			usage();
		else if (ch != 'a')
			what = ch;
	}
	argc -= optind;
	argv += optind;
	if (!what && !strcmp(getprogname(), "whoami"))
		what = 'u', names = 1;
	else if (!what && !strcmp(getprogname(), "groups"))
		what = 'G', names = 1;
	if (argc > 1 || (argc && what && strchr("AMc", what)) ||
	    (names && (!what || !strchr("Ggu", what))) ||
	    (real && (!what || !strchr("Ggu", what))))
		usage();
	if (argc)
		find_user(*argv);
	if (!what || what == 'G' || what == 'p')
		find_groups(what == 'G');
	/* These are about this process' own user, if nobody was named. */
	if (!who && what && strchr("Pds", what) && !(who = getpwuid(getuid())))
		errx(1, "there is no user with the ID %u", getuid());

	switch (what) {
	case 'A': print_audit(); break;
	case 'G': print_groups(names, ' '); break;
	case 'M': print_label(); break;
	case 'P': print_entry(who); break;
	case 'c': print_class(); break;
	case 'd': puts(who->pw_dir); break;
	case 's': puts(who->pw_shell); break;
	case 'p': print_readable(); break;
	case 'g': {
		gid_t id = who ? who->pw_gid : real ? getgid() : getegid();

		print_id(id, names ? group_name(id) : NULL);
		break;
	}
	case 'u': {
		uid_t id = who ? who->pw_uid : real ? getuid() : geteuid();

		print_id(id, names ? user_name(id) : NULL);
		break;
	}
	default: print_all();
	}
	if (fflush(stdout))
		err(1, "stdout");
	return 0;
}
