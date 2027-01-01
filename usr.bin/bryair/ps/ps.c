/* SPDX-License-Identifier: 0BSD */
/*
 * ps: list processes.
 *
 * Everything comes from sysctl(3). Each column is a keyword with a function that
 * writes its value as text; the table is laid out once all the text is known, so
 * columns are as wide as they need to be.
 */
#include <sys/ioctl.h>
#include <sys/proc.h>
#include <sys/resource.h>
#include <sys/stat.h>

#include <ctype.h>
#include <err.h>
#include <grp.h>
#include <inttypes.h>
#include <limits.h>
#include <locale.h>
#include <paths.h>
#include <pwd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

#include "jails.h"
#include "proc.h"

struct process {
	struct kinfo_proc *k;
	struct process *parent;
	char *tree;		/* What -d puts before the command. */
	int selected, printed;
};

struct keyword {
	const char *name, *header;
	int left;		/* Aligned to the left. */
	void (*print)(FILE *, const struct process *);
};

struct column {
	const struct keyword *key;
	const char *header;
	int width;
	int canned;		/* From -j, -l, -u or -v. */
};

static struct {
	int all, tree, env, name_only, threads, page, sum_children, wide;
	int no_tty, up, down, picked, format;
	int (*order)(const struct kinfo_proc *, const struct kinfo_proc *);
} opt;

static long page_kib;
static double fixed_scale, physical_pages;
static time_t now;

static struct column *columns;
static size_t ncolumns;

/* Text from processes can hold anything, so make it safe for a terminal. */
static void
print_clean(FILE *f, const char *s, size_t len)
{
	mbstate_t state;
	wchar_t wc;

	memset(&state, 0, sizeof(state));
	while (len) {
		size_t n = mbrtowc(&wc, s, len, &state);

		if (n == 0) {
			n = 1;
			putc(' ', f);
		} else if (n > len) {
			memset(&state, 0, sizeof(state));
			n = 1;
			putc('?', f);
		} else if (iswprint((wint_t)wc))
			fwrite(s, n, 1, f);
		else
			putc('?', f);
		s += n;
		len -= n;
	}
}

static void
print_text(FILE *f, const char *s)
{
	if (*s)
		print_clean(f, s, strlen(s));
	else
		putc('-', f);
}

/* Columns. */

#define COLUMN(name) static void name(FILE *f, const struct process *p)
#define NUMBER(name, format, value) \
	COLUMN(name) { const struct kinfo_proc *k = p->k; fprintf(f, format, value); }
#define TEXT(name, value) \
	COLUMN(name) { const struct kinfo_proc *k = p->k; print_text(f, value); }

NUMBER(c_pid, "%d", k->ki_pid)
NUMBER(c_ppid, "%d", k->ki_ppid)
NUMBER(c_pgid, "%d", k->ki_pgid)
NUMBER(c_sid, "%d", k->ki_sid)
NUMBER(c_tsid, "%d", k->ki_tsid)
NUMBER(c_tpgid, "%d", k->ki_tpgid)
NUMBER(c_lwp, "%d", k->ki_tid)
NUMBER(c_tracer, "%d", k->ki_tracer)
NUMBER(c_jobc, "%d", k->ki_jobc)
NUMBER(c_jid, "%d", k->ki_jid)
NUMBER(c_nlwp, "%d", k->ki_numthreads)
NUMBER(c_cpu, "%d", k->ki_oncpu >= 0 ? k->ki_oncpu : k->ki_lastcpu)
NUMBER(c_nice, "%d", k->ki_nice)
NUMBER(c_pri, "%d", k->ki_pri.pri_level - PUSER)
NUMBER(c_upr, "%d", k->ki_pri.pri_user - PUSER)
NUMBER(c_fib, "%d", k->ki_fibnum)
NUMBER(c_uid, "%u", k->ki_uid)
NUMBER(c_ruid, "%u", k->ki_ruid)
NUMBER(c_svuid, "%u", k->ki_svuid)
NUMBER(c_gid, "%u", k->ki_groups[0])
NUMBER(c_rgid, "%u", k->ki_rgid)
NUMBER(c_svgid, "%u", k->ki_svgid)
NUMBER(c_vsz, "%ju", (uintmax_t)k->ki_size / 1024)
NUMBER(c_rss, "%ld", k->ki_rssize * page_kib)
NUMBER(c_tsiz, "%ld", k->ki_tsize * page_kib)
NUMBER(c_dsiz, "%ld", k->ki_dsize * page_kib)
NUMBER(c_ssiz, "%ld", k->ki_ssize * page_kib)
NUMBER(c_cow, "%u", k->ki_cow)
NUMBER(c_sl, "%u", MIN(k->ki_slptime, 127))
NUMBER(c_re, "%u", MIN(k->ki_swtime, 127))
NUMBER(c_flags, "%lx", (unsigned long)k->ki_flag & 0xffffffff)
NUMBER(c_flags2, "%08x", (unsigned)k->ki_flag2)
NUMBER(c_acflag, "%x", k->ki_acflag)
NUMBER(c_ktrace, "%x", (unsigned)k->ki_traceflag)
NUMBER(c_xstat, "%x", k->ki_xstat)
NUMBER(c_inblk, "%ld", k->ki_rusage.ru_inblock)
NUMBER(c_oublk, "%ld", k->ki_rusage.ru_oublock)
NUMBER(c_majflt, "%ld", k->ki_rusage.ru_majflt)
NUMBER(c_minflt, "%ld", k->ki_rusage.ru_minflt)
NUMBER(c_msgrcv, "%ld", k->ki_rusage.ru_msgrcv)
NUMBER(c_msgsnd, "%ld", k->ki_rusage.ru_msgsnd)
NUMBER(c_nivcsw, "%ld", k->ki_rusage.ru_nivcsw)
NUMBER(c_nvcsw, "%ld", k->ki_rusage.ru_nvcsw)
NUMBER(c_nsigs, "%ld", k->ki_rusage.ru_nsignals)
NUMBER(c_nswap, "%ld", k->ki_rusage.ru_nswap)
NUMBER(c_pcpu, "%.1f", 100.0 * k->ki_pctcpu / fixed_scale)
NUMBER(c_pmem, "%.1f", 100.0 * (double)k->ki_rssize / physical_pages)
NUMBER(c_nwchan, "%jx", (uintmax_t)(uintptr_t)k->ki_wchan)
NUMBER(c_paddr, "%jx", (uintmax_t)(uintptr_t)k->ki_paddr)
NUMBER(c_tdaddr, "%jx", (uintmax_t)(uintptr_t)k->ki_tdaddr)
NUMBER(c_vmaddr, "%jx", (uintmax_t)(uintptr_t)k->ki_vmspace)
TEXT(c_class, k->ki_flag & P_SYSTEM ? "-" : k->ki_loginclass)
TEXT(c_emul, k->ki_emul)
TEXT(c_logname, k->ki_login)
TEXT(c_wchan, k->ki_wmesg)
TEXT(c_user, user_from_uid(k->ki_uid, 0))
TEXT(c_ruser, user_from_uid(k->ki_ruid, 0))
TEXT(c_group, group_from_gid(k->ki_groups[0], 0))
TEXT(c_rgroup, group_from_gid(k->ki_rgid, 0))

static void
print_signals(FILE *f, const sigset_t *set)
{
	uint32_t mask = 0;

	for (int n = 1; n <= 32; n++)
		if (sigismember(set, n))
			mask |= (uint32_t)1 << (n - 1);
	fprintf(f, "%x", mask);
}

COLUMN(c_sig) { print_signals(f, &p->k->ki_siglist); }
COLUMN(c_sigmask) { print_signals(f, &p->k->ki_sigmask); }
COLUMN(c_sigignore) { print_signals(f, &p->k->ki_sigignore); }
COLUMN(c_sigcatch) { print_signals(f, &p->k->ki_sigcatch); }

/* Without a policy that has labels, there are none. */
COLUMN(c_label)
{
	(void)p;
	(void)f;
}

COLUMN(c_lockname)
{
	const struct kinfo_proc *k = p->k;

	if (!(k->ki_kiflag & KI_LOCKBLOCK))
		putc('-', f);
	else if (*k->ki_lockname)
		print_text(f, k->ki_lockname);
	else
		fputs("???", f);
}

COLUMN(c_mwchan)
{
	if (p->k->ki_kiflag & KI_LOCKBLOCK) {
		putc('*', f);
		c_lockname(f, p);
	} else
		c_wchan(f, p);
}

COLUMN(c_tdname)
{
	/* Without -H a row isn't about one thread, and a lone one has no name. */
	if (!opt.threads || p->k->ki_numthreads < 2)
		return;
	print_text(f, p->k->ki_tdname);
	if (*p->k->ki_moretdname)
		print_text(f, p->k->ki_moretdname);
}

COLUMN(c_jail)
{
	char name[MAXHOSTNAMELEN] = "";

	if (p->k->ki_jid)
		(void)jail_name(p->k->ki_jid, name);
	print_text(f, name);
}

COLUMN(c_lim)
{
	int mib[] = { CTL_KERN, KERN_PROC, KERN_PROC_RLIMIT, p->k->ki_pid,
	    RLIMIT_RSS };
	struct rlimit limit;
	size_t len = sizeof(limit);

	if ((p->k->ki_flag & P_SYSTEM) ||
	    sysctl(mib, nitems(mib), &limit, &len, NULL, 0) ||
	    limit.rlim_cur == RLIM_INFINITY)
		putc('-', f);
	else
		fprintf(f, "%jd", (intmax_t)limit.rlim_cur / 1024);
}

COLUMN(c_rtprio)
{
	const struct priority *pri = &p->k->ki_pri;

	switch (PRI_BASE(pri->pri_class)) {
	case PRI_ITHD:
		fprintf(f, "intr:%d", pri->pri_level - PRI_MIN_ITHD);
		break;
	case PRI_REALTIME:
		fprintf(f, "%s:%d", pri->pri_class == PRI_FIFO ? "fifo" : "real",
		    pri->pri_level - PRI_MIN_REALTIME);
		break;
	case PRI_TIMESHARE:
		/* While in the kernel, a thread can have one of its priorities. */
		if (pri->pri_level <= PRI_MAX_ITHD)
			fprintf(f, "intr:%d", pri->pri_level - PRI_MIN_ITHD);
		else if (pri->pri_level >= PRI_MIN_KERN &&
		    pri->pri_level <= PRI_MAX_KERN)
			fprintf(f, "kernel:%d", pri->pri_level - PRI_MIN_KERN);
		else
			fprintf(f, "normal:%d",
			    pri->pri_level - PRI_MIN_TIMESHARE);
		break;
	case PRI_IDLE:
		fprintf(f, "idle:%d", pri->pri_level - PRI_MIN_IDLE);
		break;
	default:
		fprintf(f, "%d:%d", pri->pri_class, pri->pri_level);
	}
}

COLUMN(c_state)
{
	const struct kinfo_proc *k = p->k;
	char first = '?';

	switch (k->ki_stat) {
	case SIDL:
	case SRUN:
		first = 'R';
		break;
	case SSLEEP:
		first = !(k->ki_tdflags & TDF_SINTR) ? 'D' :
		    k->ki_slptime > 20 ? 'I' : 'S';
		break;
	case SSTOP:
		first = 'T';
		break;
	case SZOMB:
		first = 'Z';
		break;
	case SWAIT:
		first = 'W';
		break;
	case SLOCK:
		first = 'L';
		break;
	}
	putc(first, f);
	if (k->ki_nice < 0)
		putc('<', f);
	if (k->ki_nice > 0)
		putc('N', f);
	if (k->ki_flag & P_TRACED)
		putc('X', f);
	if ((k->ki_flag & P_WEXIT) && k->ki_stat != SZOMB)
		putc('E', f);
	if (k->ki_flag & P_PPWAIT)
		putc('V', f);
	if ((k->ki_flag & P_SYSTEM) || k->ki_lock > 0)
		putc('L', f);
	if (k->ki_cr_flags & KI_CRF_CAPABILITY_MODE)
		putc('C', f);
	if (k->ki_kiflag & KI_SLEADER)
		putc('s', f);
	if ((k->ki_flag & P_CONTROLT) && k->ki_pgid == k->ki_tpgid)
		putc('+', f);
	if (k->ki_flag & P_JAILED)
		putc('J', f);
}

static const char *
tty_path(const struct kinfo_proc *k)
{
	const char *name = k->ki_tdev == NODEV ? NULL :
	    devname(k->ki_tdev, S_IFCHR);

	return name ? name : "";
}

COLUMN(c_tty) { print_text(f, tty_path(p->k)); }

COLUMN(c_tt)
{
	const char *name = tty_path(p->k);

	if (!*name) {
		fputs(" - ", f);
		return;
	}
	if (!strncmp(name, "tty", 3) && name[3])
		name += 3;
	else if (!strncmp(name, "pts/", 4))
		name += 4;
	print_text(f, name);
	/* The same width with and without the sign, as scripts cut columns. */
	putc(*name && !(p->k->ki_kiflag & KI_CTTY) ? '-' : ' ', f);
}

COLUMN(c_tdev)
{
	if (p->k->ki_tdev == NODEV)
		putc('-', f);
	else
		fprintf(f, "%#jx", (uintmax_t)p->k->ki_tdev);
}

static void
print_cpu_time(FILE *f, uint64_t usec)
{
	uint64_t hundredths = (usec + 5000) / 10000;

	fprintf(f, "%ju:%02ju%c%02ju", (uintmax_t)hundredths / 6000,
	    (uintmax_t)hundredths / 100 % 60, *localeconv()->decimal_point,
	    (uintmax_t)hundredths % 100);
}

static uint64_t
usec(const struct timeval *tv)
{
	return (uint64_t)tv->tv_sec * 1000000 + (uint64_t)tv->tv_usec;
}

COLUMN(c_time)
{
	const struct kinfo_proc *k = p->k;

	print_cpu_time(f, k->ki_runtime +
	    (opt.sum_children ? usec(&k->ki_childtime) : 0));
}

COLUMN(c_usertime)
{
	const struct kinfo_proc *k = p->k;

	print_cpu_time(f, usec(&k->ki_rusage.ru_utime) +
	    (opt.sum_children ? usec(&k->ki_rusage_ch.ru_utime) : 0));
}

COLUMN(c_systime)
{
	const struct kinfo_proc *k = p->k;

	print_cpu_time(f, usec(&k->ki_rusage.ru_stime) +
	    (opt.sum_children ? usec(&k->ki_rusage_ch.ru_stime) : 0));
}

static long
elapsed(const struct process *p)
{
	return p->k->ki_start.tv_sec ? (long)(now - p->k->ki_start.tv_sec) : 0;
}

COLUMN(c_etimes) { fprintf(f, "%ld", elapsed(p)); }

COLUMN(c_etime)
{
	long s = elapsed(p);

	if (s >= 86400)
		fprintf(f, "%ld-", s / 86400);
	if (s >= 3600)
		fprintf(f, "%02ld:", s / 3600 % 24);
	fprintf(f, "%02ld:%02ld", s / 60 % 60, s % 60);
}

COLUMN(c_start)
{
	char buf[64];
	struct tm tm;
	time_t t = p->k->ki_start.tv_sec;
	long age = elapsed(p);
	size_t n = 0;

	if (!t || !localtime_r(&t, &tm)) {
		putc('-', f);
		return;
	}
	if (age < 86400)
		n = strftime(buf, sizeof(buf), "%H:%M", &tm);
	else if (age < 7 * 86400)
		n = strftime(buf, sizeof(buf), "%a%H", &tm);
	else
		n = strftime(buf, sizeof(buf), "%e%b%y", &tm);
	fwrite(buf, n, 1, f);
}

COLUMN(c_lstart)
{
	char buf[128];
	struct tm tm;
	time_t t = p->k->ki_start.tv_sec;

	if (!t || !localtime_r(&t, &tm))
		putc('-', f);
	else
		fwrite(buf, strftime(buf, sizeof(buf), "%c", &tm), 1, f);
}

static void
print_thread_name(FILE *f, const struct kinfo_proc *k)
{
	if (opt.threads && k->ki_numthreads > 1 && *k->ki_tdname) {
		putc('/', f);
		print_text(f, k->ki_tdname);
		if (*k->ki_moretdname)
			print_text(f, k->ki_moretdname);
	}
}

COLUMN(c_command_name)
{
	if (p->tree)
		fputs(p->tree, f);
	print_text(f, p->k->ki_comm);
	print_thread_name(f, p->k);
}

/* Prints strings that follow each other in memory with spaces between them. */
static void
print_strings(FILE *f, const char *s, size_t len)
{
	while (len && !s[len - 1])
		len--;
	print_clean(f, s, len);
}

COLUMN(c_command)
{
	const struct kinfo_proc *k = p->k;
	char *args, *env;
	size_t len;

	if (opt.name_only) {
		c_command_name(f, p);
		return;
	}
	if (p->tree)
		fputs(p->tree, f);
	if (k->ki_stat == SZOMB) {
		fputs("<defunct>", f);
		return;
	}
	if (opt.env && (env = proc_strings(k->ki_pid, KERN_PROC_ENV, &len))) {
		print_strings(f, env, len);
		putc(' ', f);
		free(env);
	}
	args = proc_strings(k->ki_pid, KERN_PROC_ARGS, &len);
	if (!args || !*args) {
		putc('[', f);
		print_text(f, k->ki_comm);
		print_thread_name(f, k);
		putc(']', f);
	} else {
		const char *name = base_name(args);
		size_t n = strlen(k->ki_comm);

		print_strings(f, args, len);
		/* A program can change what it seems to be called. */
		if (strncmp(name, k->ki_comm, n) || (n < COMMLEN && name[n])) {
			fputs(" (", f);
			print_text(f, k->ki_comm);
			putc(')', f);
		}
		print_thread_name(f, k);
	}
	free(args);
}

/* In alphabetical order, which is how -L shows them. */
static const struct keyword keywords[] = {
	{ "%cpu", "%CPU", 0, c_pcpu },
	{ "%mem", "%MEM", 0, c_pmem },
	{ "acflag", "ACFLG", 0, c_acflag },
	{ "acflg", "ACFLG", 0, c_acflag },
	{ "args", "COMMAND", 1, c_command },
	{ "blocked", "BLOCKED", 0, c_sigmask },
	{ "caught", "CAUGHT", 0, c_sigcatch },
	{ "class", "CLASS", 1, c_class },
	{ "comm", "COMMAND", 1, c_command_name },
	{ "command", "COMMAND", 1, c_command },
	{ "cow", "COW", 0, c_cow },
	{ "cpu", "C", 0, c_cpu },
	{ "cputime", "TIME", 0, c_time },
	{ "dsiz", "DSIZ", 0, c_dsiz },
	{ "egid", "GID", 0, c_gid },
	{ "egroup", "GROUP", 1, c_group },
	{ "emul", "EMUL", 1, c_emul },
	{ "etime", "ELAPSED", 0, c_etime },
	{ "etimes", "ELAPSED", 0, c_etimes },
	{ "euid", "UID", 0, c_uid },
	{ "f", "F", 0, c_flags },
	{ "f2", "F2", 0, c_flags2 },
	{ "fib", "FIB", 0, c_fib },
	{ "flags", "F", 0, c_flags },
	{ "flags2", "F2", 0, c_flags2 },
	{ "gid", "GID", 0, c_gid },
	{ "group", "GROUP", 1, c_group },
	{ "ignored", "IGNORED", 0, c_sigignore },
	{ "inblk", "INBLK", 0, c_inblk },
	{ "inblock", "INBLK", 0, c_inblk },
	{ "jail", "JAIL", 1, c_jail },
	{ "jid", "JID", 0, c_jid },
	{ "jobc", "JOBC", 0, c_jobc },
	{ "ktrace", "KTRACE", 0, c_ktrace },
	{ "label", "LABEL", 1, c_label },
	{ "lim", "LIM", 0, c_lim },
	{ "lockname", "LOCK", 1, c_lockname },
	{ "login", "LOGIN", 1, c_logname },
	{ "logname", "LOGIN", 1, c_logname },
	{ "lstart", "STARTED", 1, c_lstart },
	{ "lwp", "LWP", 0, c_lwp },
	{ "majflt", "MAJFLT", 0, c_majflt },
	{ "minflt", "MINFLT", 0, c_minflt },
	{ "msgrcv", "MSGRCV", 0, c_msgrcv },
	{ "msgsnd", "MSGSND", 0, c_msgsnd },
	{ "mwchan", "MWCHAN", 1, c_mwchan },
	{ "ni", "NI", 0, c_nice },
	{ "nice", "NI", 0, c_nice },
	{ "nivcsw", "NIVCSW", 0, c_nivcsw },
	{ "nlwp", "NLWP", 0, c_nlwp },
	{ "nsignals", "NSIGS", 0, c_nsigs },
	{ "nsigs", "NSIGS", 0, c_nsigs },
	{ "nswap", "NSWAP", 0, c_nswap },
	{ "nvcsw", "NVCSW", 0, c_nvcsw },
	{ "nwchan", "NWCHAN", 0, c_nwchan },
	{ "oublk", "OUBLK", 0, c_oublk },
	{ "oublock", "OUBLK", 0, c_oublk },
	{ "paddr", "PADDR", 0, c_paddr },
	{ "pagein", "PAGEIN", 0, c_majflt },
	{ "pcpu", "%CPU", 0, c_pcpu },
	{ "pending", "PENDING", 0, c_sig },
	{ "pgid", "PGID", 0, c_pgid },
	{ "pid", "PID", 0, c_pid },
	{ "pmem", "%MEM", 0, c_pmem },
	{ "ppid", "PPID", 0, c_ppid },
	{ "pri", "PRI", 0, c_pri },
	{ "re", "RE", 0, c_re },
	{ "rgid", "RGID", 0, c_rgid },
	{ "rgroup", "RGROUP", 1, c_rgroup },
	{ "rss", "RSS", 0, c_rss },
	{ "rtprio", "RTPRIO", 0, c_rtprio },
	{ "ruid", "RUID", 0, c_ruid },
	{ "ruser", "RUSER", 1, c_ruser },
	{ "sid", "SID", 0, c_sid },
	{ "sig", "PENDING", 0, c_sig },
	{ "sigcatch", "CAUGHT", 0, c_sigcatch },
	{ "sigignore", "IGNORED", 0, c_sigignore },
	{ "sigmask", "BLOCKED", 0, c_sigmask },
	{ "sl", "SL", 0, c_sl },
	{ "ssiz", "SSIZ", 0, c_ssiz },
	{ "start", "STARTED", 1, c_start },
	{ "stat", "STAT", 1, c_state },
	{ "state", "STAT", 1, c_state },
	{ "svgid", "SVGID", 0, c_svgid },
	{ "svuid", "SVUID", 0, c_svuid },
	{ "systime", "SYSTIME", 0, c_systime },
	{ "tdaddr", "TDADDR", 0, c_tdaddr },
	{ "tdev", "TDEV", 0, c_tdev },
	{ "tdnam", "TDNAME", 1, c_tdname },
	{ "tdname", "TDNAME", 1, c_tdname },
	{ "tid", "LWP", 0, c_lwp },
	{ "time", "TIME", 0, c_time },
	{ "tpgid", "TPGID", 0, c_tpgid },
	{ "tracer", "TRACER", 0, c_tracer },
	{ "tsid", "TSID", 0, c_tsid },
	{ "tsiz", "TSIZ", 0, c_tsiz },
	{ "tt", "TT", 1, c_tt },
	{ "tty", "TTY", 1, c_tty },
	{ "ucomm", "UCOMM", 1, c_command_name },
	{ "uid", "UID", 0, c_uid },
	{ "upr", "UPR", 0, c_upr },
	{ "uprocp", "UPROCP", 0, c_paddr },
	{ "user", "USER", 1, c_user },
	{ "usertime", "USERTIME", 0, c_usertime },
	{ "usrpri", "UPR", 0, c_upr },
	{ "vmaddr", "VMADDR", 0, c_vmaddr },
	{ "vsize", "VSZ", 0, c_vsz },
	{ "vsz", "VSZ", 0, c_vsz },
	{ "wchan", "WCHAN", 1, c_wchan },
	{ "xstat", "XSTAT", 0, c_xstat },
};

/* Choosing columns. */

struct wanted {
	struct column *list;
	size_t n;
};

static struct wanted shown, grafted;
static int unknown;		/* A keyword that isn't one was asked for. */

static void
list_keywords(FILE *f)
{
	for (size_t i = 0; i < nitems(keywords); i++)
		fprintf(f, "%s%c", keywords[i].name, i + 1 ==
		    nitems(keywords) ? '\n' : ' ');
}

static int
has_column(const struct wanted *w, const struct keyword *key, int canned)
{
	for (size_t i = 0; i < w->n; i++)
		if (w->list[i].key->print == key->print &&
		    w->list[i].canned == canned)
			return 1;
	return 0;
}

/* Adds "pid,ppid tty=Terminal name" to w. */
static void
add_columns(struct wanted *w, const char *text, int canned)
{
	char *copy = strdup(text), *s = copy, *word, *header;

	if (!copy)
		err(1, NULL);
	if ((header = strchr(s, '=')))
		*header++ = '\0';
	while ((word = strsep(&s, ", \t\n"))) {
		const struct keyword *key = NULL;

		if (!*word)
			continue;
		for (size_t i = 0; i < nitems(keywords) && !key; i++)
			if (!strcmp(keywords[i].name, word))
				key = &keywords[i];
		if (!key) {
			warnx("%s: no such keyword; -L lists them", word);
			unknown = 1;
			continue;
		}
		if (canned && has_column(&shown, key, 1))
			continue;
		w->list = xrealloc(w->list, w->n + 1, sizeof(*w->list));
		w->list[w->n].key = key;
		w->list[w->n].header = key->header;
		w->list[w->n].width = 0;
		w->list[w->n].canned = canned;
		w->n++;
	}
	/* A header belongs to the last one, and keeps copy alive. */
	if (header && w->n && !unknown)
		w->list[w->n - 1].header = header;
	else
		free(copy);
}

static void
settle_columns(void)
{
	size_t at = 0, kept = 0;

	/* What was asked for by name isn't repeated by a ready-made list. */
	for (size_t i = 0; i < shown.n; i++) {
		const struct column *c = &shown.list[i];

		if (!c->canned || !(has_column(&shown, c->key, 0) ||
		    has_column(&grafted, c->key, 0)))
			shown.list[kept++] = *c;
	}
	shown.n = kept;
	if (!shown.n && opt.format) {
		warnx("no keyword is left to show. These are all:");
		list_keywords(stderr);
		exit(1);
	}
	if (!shown.n)
		add_columns(&shown, "pid,tt,state,time,command", 0);
	for (size_t i = 0; i < shown.n; i++)
		if (shown.list[i].key->print == c_pid) {
			at = i + 1;
			break;
		}
	ncolumns = shown.n + grafted.n;
	columns = xrealloc(NULL, ncolumns, sizeof(*columns));
	memcpy(columns, shown.list, at * sizeof(*columns));
	if (grafted.n)
		memcpy(columns + at, grafted.list, grafted.n * sizeof(*columns));
	memcpy(columns + at + grafted.n, shown.list + at,
	    (shown.n - at) * sizeof(*columns));
}

/* Choosing processes. */

enum { BY_PID, BY_USER, BY_GROUP, BY_JAIL, BY_TTY };

static struct filter {
	int kind;
	uint64_t value;
} *filters;
static size_t nfilters;

static void
add_filter(int kind, uint64_t value)
{
	filters = xrealloc(filters, nfilters + 1, sizeof(*filters));
	filters[nfilters].kind = kind;
	filters[nfilters++].value = value;
	opt.picked = 1;
}

static void
add_filters(int kind, char *list)
{
	char *word;
	int any = 0;

	while ((word = strsep(&list, ", \t\n"))) {
		uint64_t value = 0;

		if (!*word)
			continue;
		switch (kind) {
		case BY_PID: value = (uint64_t)parse_pid(word); break;
		case BY_USER: value = parse_user(word); break;
		case BY_GROUP: value = parse_group(word); break;
		case BY_JAIL: value = (uint64_t)parse_jail(word); break;
		case BY_TTY: value = parse_tty(word); break;
		}
		add_filter(kind, value);
		any = 1;
	}
	if (!any)
		errx(1, "an option that needs a list got an empty one");
}

static int
is_selected(const struct kinfo_proc *k, uid_t me)
{
	int match = opt.all || (!opt.picked && k->ki_uid == me);

	for (size_t i = 0; i < nfilters; i++) {
		uint64_t v = filters[i].value;

		switch (filters[i].kind) {
		case BY_PID:
			if ((uint64_t)k->ki_pid == v)
				return 1;	/* Whatever its terminal. */
			break;
		case BY_USER: match |= k->ki_ruid == v; break;
		case BY_GROUP: match |= k->ki_rgid == v; break;
		case BY_JAIL: match |= (uint64_t)k->ki_jid == v; break;
		case BY_TTY: match |= k->ki_tdev == v; break;
		}
	}
	return match && (opt.no_tty || k->ki_tdev != NODEV);
}

/* Orders. */

static int
by_terminal(const struct kinfo_proc *a, const struct kinfo_proc *b)
{
	/* Those without a terminal first. */
	uint64_t x = a->ki_tdev == NODEV ? 0 : a->ki_tdev + 1;
	uint64_t y = b->ki_tdev == NODEV ? 0 : b->ki_tdev + 1;

	return (x > y) - (x < y);
}

static int
by_cpu(const struct kinfo_proc *a, const struct kinfo_proc *b)
{
	return (a->ki_pctcpu < b->ki_pctcpu) - (a->ki_pctcpu > b->ki_pctcpu);
}

static int
by_memory(const struct kinfo_proc *a, const struct kinfo_proc *b)
{
	/* What a process has of its own, and not all that it can reach */
	segsz_t x = a->ki_tsize + a->ki_dsize + a->ki_ssize;
	segsz_t y = b->ki_tsize + b->ki_dsize + b->ki_ssize;

	return (x < y) - (x > y);
}

static int
compare(const void *x, const void *y)
{
	const struct kinfo_proc *a = ((const struct process *)x)->k;
	const struct kinfo_proc *b = ((const struct process *)y)->k;
	int c = opt.order(a, b);

	if (!c && opt.order != by_terminal)
		c = by_terminal(a, b);
	if (!c)
		c = (a->ki_pid > b->ki_pid) - (a->ki_pid < b->ki_pid);
	if (!c)
		c = (a->ki_tid > b->ki_tid) - (a->ki_tid < b->ki_tid);
	return c;
}

static void
find_parents(struct process *list, size_t n)
{
	for (size_t i = 0; i < n; i++)
		for (size_t j = 0; j < n; j++)
			if (list[j].k->ki_pid == list[i].k->ki_ppid &&
			    list[j].k->ki_pid != list[i].k->ki_pid) {
				list[i].parent = &list[j];
				break;
			}
}

/* The ancestors for -D up and the descendants for -D down. */
static void
select_relatives(struct process *list, size_t n)
{
	char *extra = calloc(n ? n : 1, 1);

	if (!extra)
		err(1, NULL);
	for (size_t i = 0; i < n; i++) {
		size_t steps = 0;

		for (struct process *up = list[i].parent; up && steps++ < n;
		    up = up->parent) {
			if (opt.up && list[i].selected)
				extra[up - list] = 1;
			if (opt.down && up->selected)
				extra[i] = 1;
		}
	}
	for (size_t i = 0; i < n; i++) {
		/* All threads of a process go together. */
		for (size_t j = 0; j < n && opt.threads && extra[i]; j++)
			if (list[j].k->ki_pid == list[i].k->ki_pid)
				list[j].selected = 1;
		list[i].selected |= extra[i];
	}
	free(extra);
}

/* Output. */

struct cell {
	char *text;
	int width;
};

static struct cell *cells;	/* A row of these for each process. */
static size_t nrows;

static int
text_width(const char *s)
{
	mbstate_t state;
	int width = 0;
	size_t n;
	wchar_t wc;

	memset(&state, 0, sizeof(state));
	while (*s) {
		int w = 1;

		n = mbrtowc(&wc, s, strlen(s), &state);
		if (n > strlen(s)) {
			memset(&state, 0, sizeof(state));
			n = 1;
		} else if ((w = wcwidth(wc)) < 0)
			w = 1;
		width += w;
		s += n;
	}
	return width;
}

static void
add_row(struct process *p)
{
	struct cell *row;

	cells = xrealloc(cells, (nrows + 1) * ncolumns, sizeof(*cells));
	row = cells + nrows++ * ncolumns;
	for (size_t i = 0; i < ncolumns; i++) {
		size_t size;
		FILE *f = open_memstream(&row[i].text, &size);

		if (!f)
			err(1, NULL);
		columns[i].key->print(f, p);
		if (fclose(f))
			err(1, NULL);
		row[i].width = text_width(row[i].text);
		columns[i].width = MAX(columns[i].width, row[i].width);
	}
	p->printed = 1;
}

/* Adds p's children, each with a drawing of where it hangs. */
static void
add_children(struct process *list, size_t n, const struct process *p,
    const char *indent, int depth)
{
	struct process *last = NULL;

	for (size_t i = 0; i < n; i++)
		if (list[i].selected && !list[i].printed && list[i].parent &&
		    list[i].parent->k->ki_pid == p->k->ki_pid)
			last = &list[i];
	for (size_t i = 0; last && i < n; i++) {
		struct process *c = &list[i];
		char *deeper;

		if (!c->selected || c->printed || !c->parent ||
		    c->parent->k->ki_pid != p->k->ki_pid)
			continue;
		if (asprintf(&c->tree, "%s%s ", indent, !depth ? "-" :
		    c == last ? "`--" : "|--") < 0 ||
		    asprintf(&deeper, "%s%s", indent, !depth ? "" :
		    c == last ? "  " : "| ") < 0)
			err(1, NULL);
		add_row(c);
		add_children(list, n, c, deeper, depth + 1);
		free(deeper);
	}
}

/* Writes as much of s as fits, and returns the room that's left. */
static int
put_text(const char *s, int room)
{
	mbstate_t state;

	memset(&state, 0, sizeof(state));
	while (*s) {
		wchar_t wc;
		size_t n = mbrtowc(&wc, s, strlen(s), &state);
		int w = 1;

		if (n > strlen(s)) {
			memset(&state, 0, sizeof(state));
			n = 1;
		} else if ((w = wcwidth(wc)) < 0)
			w = 1;
		if (w > room)
			return 0;
		fwrite(s, n, 1, stdout);
		room -= w;
		s += n;
	}
	return room;
}

static void
print_row(const struct cell *row, int room)
{
	for (size_t i = 0; i < ncolumns && room > 0; i++) {
		const char *text = row ? row[i].text : columns[i].header;
		int width = row ? row[i].width : text_width(text);
		int pad = MAX(columns[i].width - width, 0);

		if (i) {
			putchar(' ');
			room--;
		}
		if (!columns[i].key->left)
			for (int j = 0; j < pad && room > 0; j++, room--)
				putchar(' ');
		room = put_text(text, room);
		if (columns[i].key->left && i + 1 < ncolumns)
			for (int j = 0; j < pad && room > 0; j++, room--)
				putchar(' ');
	}
	putchar('\n');
}

static void
print_table(void)
{
	const char *env = getenv("COLUMNS");
	struct winsize size = { 0 };
	int room = INT_MAX, headers = 0, tty = 0;
	size_t lines = 0;

	for (int fd = 0; fd < 3 && !size.ws_row; fd++)
		(void)ioctl(fd, TIOCGWINSZ, &size);
	/* Only a terminal has an edge. What goes into a pipe isn't cut off. */
	tty = isatty(STDOUT_FILENO);
	if (env && atoi(env) > 0)
		room = atoi(env);
	else if (tty && size.ws_col)
		room = size.ws_col;
	if (opt.wide == 1)
		room = MAX(room, 131);
	else if (opt.wide > 1)
		room = INT_MAX;

	for (size_t i = 0; i < ncolumns; i++) {
		int w = text_width(columns[i].header);

		headers |= w > 0;
		columns[i].width = MAX(columns[i].width, w);
	}
	if (headers)
		print_row(NULL, room);
	for (size_t i = 0; i < nrows; i++) {
		if (opt.page && headers && size.ws_row > 2 &&
		    lines == size.ws_row - 2u) {
			putchar('\n');
			print_row(NULL, room);
			lines = 0;
		}
		print_row(cells + i * ncolumns, room);
		lines++;
	}
}

static void
system_value(const char *name, void *value, size_t size)
{
	if (sysctlbyname(name, value, &size, NULL, 0))
		err(1, "%s", name);
}

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: ps [-AaCcdefgHhjlmrSTuvwXxZ] [-O keywords] [-o keywords] "
	    "[-D up|down|both]\n"
	    "          [-G groups] [-J jails] [-p pids] [-t ttys] [-U users]\n"
	    "       ps -L\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	int ch, fscale;
	size_t n;
	uid_t me = geteuid();
	unsigned long memory;
	struct kinfo_proc *kinfo;
	struct process *list;

	setlocale(LC_ALL, "");
	opt.order = by_terminal;

	/* "ps aux" is "ps -aux". */
	if (argc > 1 && isalpha((unsigned char)*argv[1])) {
		char *dashed;

		if (asprintf(&dashed, "-%s", argv[1]) < 0)
			err(1, NULL);
		argv[1] = dashed;
	}

	while ((ch = getopt(argc, argv,
	    "AaCcD:deG:fgHhJ:jLlM:mN:O:o:p:rSTt:U:uvwXxZ")) != -1) {
		switch (ch) {
		case 'A':
			opt.all = opt.picked = opt.no_tty = 1;
			break;
		case 'a':
			opt.all = opt.picked = 1;
			break;
		case 'C':
			break;
		case 'c':
			opt.name_only = 1;
			break;
		case 'D':
			opt.up = !strcasecmp(optarg, "up");
			opt.down = !strcasecmp(optarg, "down");
			if (!strcasecmp(optarg, "both"))
				opt.up = opt.down = 1;
			if (!opt.up && !opt.down)
				usage();
			break;
		case 'd':
			opt.tree = 1;
			break;
		case 'e':
			opt.env = 1;
			break;
		case 'f':
			opt.name_only = 0;
			break;
		case 'G':
			add_filters(BY_GROUP, optarg);
			opt.no_tty = 1;
			break;
		case 'g':	/* It did something a long time ago. */
			break;
		case 'H':
			opt.threads = 1;
			break;
		case 'h':
			opt.page = 1;
			break;
		case 'J':
			add_filters(BY_JAIL, optarg);
			opt.no_tty = 1;
			break;
		case 'j':
			add_columns(&shown, "user,pid,ppid,pgid,sid,jobc,state,tt,time,"
			    "command", 1);
			break;
		case 'L':
			list_keywords(stdout);
			return 0;
		case 'l':
			add_columns(&shown, "uid,pid,ppid,cpu,pri,nice,vsz,rss,mwchan,"
			    "state,tt,time,command", 1);
			break;
		case 'M':
			if (strcmp(optarg, "/dev/mem") &&
			    strcmp(optarg, "/dev/null"))
				errx(1, "%s: this ps only looks at the running "
				    "system, and not at crash dumps", optarg);
			break;
		case 'N':	/* sysctl(3) needs no names of the kernel's. */
			break;
		case 'm':
			opt.order = by_memory;
			break;
		case 'O':
			add_columns(&grafted, optarg, 0);
			break;
		case 'o':
			opt.format = 1;
			add_columns(&shown, optarg, 0);
			break;
		case 'p':
			add_filters(BY_PID, optarg);
			break;
		case 'r':
			opt.order = by_cpu;
			break;
		case 'S':
			opt.sum_children = 1;
			break;
		case 'T': {
			struct stat st;

			if (!isatty(STDIN_FILENO) || fstat(STDIN_FILENO, &st))
				errx(1, "standard input isn't a terminal");
			add_filter(BY_TTY, st.st_rdev);
			break;
		}
		case 't':
			add_filters(BY_TTY, optarg);
			opt.no_tty = 1;
			break;
		case 'U':
			add_filters(BY_USER, optarg);
			opt.no_tty = 1;
			break;
		case 'u':
			add_columns(&shown, "user,pid,%cpu,%mem,vsz,rss,tt,state,start,"
			    "time,command", 1);
			opt.order = by_cpu;
			break;
		case 'v':
			add_columns(&shown, "pid,state,time,sl,re,pagein,vsz,rss,lim,tsiz,"
			    "%cpu,%mem,command", 1);
			opt.order = by_memory;
			break;
		case 'w':
			opt.wide++;
			break;
		case 'X':
			opt.no_tty = 0;
			break;
		case 'x':
			opt.no_tty = 1;
			break;
		case 'Z':
			add_columns(&shown, "label", 1);
			break;
		default:
			usage();
		}
	}
	for (argv += optind; *argv; argv++)
		add_filters(BY_PID, *argv);
	settle_columns();

	page_kib = getpagesize() / 1024;
	system_value("kern.fscale", &fscale, sizeof(fscale));
	system_value("hw.physmem", &memory, sizeof(memory));
	fixed_scale = fscale;
	physical_pages = (double)memory / getpagesize();
	now = time(NULL);

	kinfo = proc_list(opt.threads, &n);
	list = calloc(n ? n : 1, sizeof(*list));
	if (!list)
		err(1, NULL);
	for (size_t i = 0; i < n; i++) {
		list[i].k = &kinfo[i];
		list[i].selected = is_selected(&kinfo[i], me);
	}
	qsort(list, n, sizeof(*list), compare);
	if (opt.tree || opt.up || opt.down)
		find_parents(list, n);
	if (opt.up || opt.down)
		select_relatives(list, n);

	if (opt.tree) {
		/* Start from those whose parent isn't in the list. */
		for (size_t i = 0; i < n; i++) {
			int root = list[i].selected && !list[i].printed &&
			    !(list[i].parent && list[i].parent->selected);

			if (root) {
				add_row(&list[i]);
				add_children(list, n, &list[i], "", 0);
			}
		}
	}
	for (size_t i = 0; i < n; i++)
		if (list[i].selected && !list[i].printed)
			add_row(&list[i]);
	print_table();
	if (fflush(stdout))
		err(1, "stdout");
	return !nrows || unknown;
}
