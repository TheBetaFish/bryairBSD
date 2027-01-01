/* SPDX-License-Identifier: 0BSD */
#include "user.h"

#include <sys/param.h>
#include <sys/cpuset.h>
#include <sys/mac.h>
#include <sys/resource.h>
#include <sys/rtprio.h>
#include <sys/stat.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

#define CLASSES "/etc/login.conf"

/* ---- Reading ---- */

static char *
find_record(const char *path, const char *name)
{
	char *files[2] = { __DECONST(char *, path), NULL }, *record = NULL;
	int got = cgetent(&record, files, name);

	/* 1 is a record that mentions one that isn't there. */
	return got == 0 || got == 1 ? record : NULL;
}

void
class_open(struct user_class *c, const struct passwd *pw)
{
	const char *const names[] = { pw->pw_class, pw->pw_uid ? "" : "root",
	    "default" };

	c->record = NULL;
	for (size_t i = 0; i < nitems(names) && !c->record; i++) {
		if (!names[i] || !*names[i] || strlcpy(c->name, names[i],
		    sizeof(c->name)) >= sizeof(c->name))
			continue;
		c->record = find_record(CLASSES, names[i]);
		if (i == 0 && !c->record)
			syslog(LOG_ERR, "%s: there's no class \"%s\" in %s",
			    pw->pw_name, names[i], CLASSES);
	}
}

bool
class_has(const struct user_class *c, const char *what)
{
	return c->record && cgetcap(c->record, what, ':');
}

char *
class_text(const struct user_class *c, const char *what, const char *otherwise)
{
	char *text = NULL;
	long n;

	if (c->record) {
		if (cgetstr(c->record, what, &text) >= 0)
			return text;
		if (!cgetnum(c->record, what, &n))
			return asprintf(&text, "%ld", n) < 0 ? NULL : text;
	}
	return otherwise ? strdup(otherwise) : NULL;
}

static bool
unlimited(const char *s)
{
	static const char *const words[] = { "infinity", "inf", "unlimited",
	    "unlimit", "-1" };

	for (size_t i = 0; i < nitems(words); i++)
		if (!strcasecmp(s, words[i]))
			return true;
	return false;
}

/* Several numbers, each with a letter after it that says how much one is, are added:
 * "2h40m". */
static bool
add_up(const char *s, const char *units, const long long *worth,
    long long *sum)
{
	*sum = 0;
	do {
		const char *unit;
		char *end;
		long long n, times = 1;

		if (!isdigit((unsigned char)*s))
			return false;
		errno = 0;
		n = strtoll(s, &end, 0);
		if (errno)
			return false;
		if (*end && (unit = strchr(units, tolower((unsigned char)*end)))) {
			times = worth[unit - units];
			end++;
		}
		if (__builtin_mul_overflow(n, times, &n) ||
		    __builtin_add_overflow(*sum, n, sum))
			return false;
		s = end;
	} while (*s);
	return true;
}

static long long
measure(const struct user_class *c, const char *what, const char *units,
    const long long *worth, long long otherwise)
{
	char *text = class_text(c, what, NULL);
	long long n = otherwise;

	if (text && unlimited(text))
		n = NOT_LIMITED;
	else if (text && !add_up(text, units, worth, &n)) {
		syslog(LOG_ERR, "class %s: \"%s\" can't be %s", c->name, what,
		    text);
		n = otherwise;
	}
	free(text);
	return n;
}

long long
class_number(const struct user_class *c, const char *what, long long otherwise)
{
	return measure(c, what, "", NULL, otherwise);
}

static long long
class_size(const struct user_class *c, const char *what, long long otherwise)
{
	static const long long worth[] = { 512, 1LL << 10, 1LL << 20,
	    1LL << 30, 1LL << 40 };

	return measure(c, what, "bkmgt", worth, otherwise);
}

long long
class_time(const struct user_class *c, const char *what, long long otherwise)
{
	static const long long worth[] = { 365 * 86400, 7 * 86400, 86400, 3600,
	    60, 1 };

	return measure(c, what, "ywdhms", worth, otherwise);
}

/* ---- Becoming a user ---- */

typedef long long reader(const struct user_class *, const char *, long long);

static const struct limit {
	const char *name;
	int which;
	reader *read;
} limits[] = {
	{ "cputime", RLIMIT_CPU, class_time },
	{ "filesize", RLIMIT_FSIZE, class_size },
	{ "datasize", RLIMIT_DATA, class_size },
	{ "stacksize", RLIMIT_STACK, class_size },
	{ "coredumpsize", RLIMIT_CORE, class_size },
	{ "memoryuse", RLIMIT_RSS, class_size },
	{ "memorylocked", RLIMIT_MEMLOCK, class_size },
	{ "maxproc", RLIMIT_NPROC, class_number },
	{ "openfiles", RLIMIT_NOFILE, class_number },
	{ "sbsize", RLIMIT_SBSIZE, class_size },
	{ "vmemoryuse", RLIMIT_VMEM, class_size },
	{ "pseudoterminals", RLIMIT_NPTS, class_number },
	{ "swapuse", RLIMIT_SWAP, class_size },
	{ "kqueues", RLIMIT_KQUEUES, class_number },
	{ "umtxp", RLIMIT_UMTXP, class_number },
	{ "pipebuf", RLIMIT_PIPEBUF, class_size },
};

static void
set_limits(const struct user_class *c)
{
	enum { NONE = -2 };

	for (const struct limit *l = limits; l < limits + nitems(limits); l++) {
		long long both = l->read(c, l->name, NONE), most, now;
		struct rlimit r;
		char name[32];
		rlim_t was;

		snprintf(name, sizeof(name), "%s-cur", l->name);
		now = l->read(c, name, both);
		snprintf(name, sizeof(name), "%s-max", l->name);
		most = l->read(c, name, both);
		if ((now == NONE && most == NONE) || getrlimit(l->which, &r))
			continue;
		was = r.rlim_max;
		if (most != NONE)
			r.rlim_max = most < 0 ? RLIM_INFINITY : most;
		if (geteuid() && r.rlim_max > was)
			r.rlim_max = was;	/* only root could */
		if (now != NONE)
			r.rlim_cur = now < 0 ? RLIM_INFINITY : now;
		if (r.rlim_cur > r.rlim_max)
			r.rlim_cur = r.rlim_max;
		if (setrlimit(l->which, &r))
			syslog(LOG_WARNING, "class %s: %s: %m", c->name,
			    l->name);
	}
}

/* The text has a minus if it's negative, which the other numbers can't be. */
static void
set_priority(const struct user_class *c, const char *otherwise)
{
	char *text = class_text(c, "priority", otherwise), *end;
	struct rtprio rt = { 0 };
	long n;

	if (!text || !strcasecmp(text, "inherit")) {
		free(text);
		return;
	}
	errno = 0;
	n = strtol(text, &end, 10);
	if (errno || end == text || *end || n < -52 || n > 52)
		syslog(LOG_ERR, "class %s: \"priority\" can't be %s", c->name,
		    text);
	else if (n >= PRIO_MIN && n <= PRIO_MAX) {
		if (setpriority(PRIO_PROCESS, 0, (int)n))
			syslog(LOG_WARNING, "class %s: priority: %m", c->name);
	} else {
		rt.type = n < 0 ? RTP_PRIO_REALTIME : RTP_PRIO_IDLE;
		rt.prio = (u_short)(n < 0 ? n + 52 : n - 21);
		if (rtprio(RTP_SET, 0, &rt))
			syslog(LOG_WARNING, "class %s: priority: %m", c->name);
	}
	free(text);
}

static void
set_mask(const struct user_class *c)
{
	char *text = class_text(c, "umask", "inherit");
	long long n;

	if (text && strcasecmp(text, "inherit")) {
		n = class_number(c, "umask", -1);
		if (n >= 0 && n <= ALLPERMS)
			umask((mode_t)n);
	}
	free(text);
}

/* "0-3,7": the processors that the user's programs may run on */
static void
set_processors(const struct user_class *c)
{
	char *text = class_text(c, "cpumask", "default"), *next = text, *word;
	cpuset_t set;
	cpusetid_t id;
	bool ok = true;

	if (!text || !strcasecmp(text, "default")) {
		free(text);
		return;
	}
	CPU_ZERO(&set);
	while (ok && (word = strsep(&next, ", "))) {
		unsigned long from, to;
		char *end;

		if (!*word)
			continue;
		ok = isdigit((unsigned char)*word);
		from = to = strtoul(word, &end, 10);
		if (*end == '-' && isdigit((unsigned char)end[1]))
			to = strtoul(end + 1, &end, 10);
		ok = ok && !*end && from <= to && to < CPU_SETSIZE;
		for (; ok && from <= to; from++)
			CPU_SET((int)from, &set);
	}
	if (!ok)
		errno = EINVAL;
	ok = ok && !cpuset(&id) && !cpuset_setaffinity(CPU_LEVEL_CPUSET,
	    CPU_WHICH_PID, -1, sizeof(set), &set);
	if (!ok)
		syslog(LOG_ERR, "class %s: \"cpumask\" %s: %m", c->name, text);
	free(text);
}

static bool
set_label(const struct user_class *c)
{
	char *text = class_text(c, "label", NULL);
	mac_t label;
	bool ok = true;

	if (text && mac_is_present(NULL) == 1) {
		ok = !mac_from_text(&label, text);
		if (ok) {
			ok = !mac_set_proc(label);
			mac_free(label);
		}
		if (!ok)
			syslog(LOG_ERR, "class %s: label %s: %m", c->name,
			    text);
	}
	free(text);
	return ok;
}

/* ~/.login_conf, which has one record: "me" */
static void
open_own(struct user_class *own, const struct passwd *pw)
{
	char path[MAXPATHLEN];

	strlcpy(own->name, "~/.login_conf", sizeof(own->name));
	own->record = (size_t)snprintf(path, sizeof(path), "%s/.login_conf",
	    pw->pw_dir) < sizeof(path) ? find_record(path, "me") : NULL;
}

bool
user_become(const struct user_class *c, const struct passwd *pw, unsigned what)
{
	struct user_class own;

	if (what & USER_LIMITS) {
		set_limits(c);
		set_priority(c, "0");
		set_processors(c);
	}
	if (setloginclass(c->record ? c->name : "default"))
		syslog(LOG_WARNING, "class %s: %m", c->name);
	if (setgid(pw->pw_gid) || initgroups(pw->pw_name, pw->pw_gid)) {
		syslog(LOG_ERR, "the groups of %s: %m", pw->pw_name);
		return false;
	}
	/* Last, as it can take away the right to do the others */
	if ((what & USER_LABEL) && !set_label(c))
		return false;
	if (setuid(pw->pw_uid)) {
		syslog(LOG_ERR, "becoming %s: %m", pw->pw_name);
		return false;
	}
	if (getuid() != pw->pw_uid || geteuid() != pw->pw_uid ||
	    getgid() != pw->pw_gid || getegid() != pw->pw_gid ||
	    (pw->pw_uid && !setuid(0))) {
		syslog(LOG_ERR, "%s: still has other rights", pw->pw_name);
		return false;
	}
	if (what & USER_MASK)
		set_mask(c);
	if (!(what & USER_OWN))
		return true;
	/* They can't give themselves more, as that's for root. */
	open_own(&own, pw);
	if (own.record) {
		set_limits(&own);
		set_priority(&own, "inherit");
		set_mask(&own);
		free(own.record);
	}
	return true;
}

/* ---- The environment ---- */

/* "~" is the home folder and "$" the name, unless there's a "\" before it. */
static char *
fill_in(const char *s, const struct passwd *pw)
{
	size_t size;
	char *text = NULL;
	FILE *f = open_memstream(&text, &size);

	if (!f)
		return NULL;
	for (; *s; s++)
		if (*s == '\\' && s[1])
			putc(*++s, f);
		else if (*s == '~')
			/* Not "//bin" when it's the root folder */
			fputs(s[1] == '/' && !strcmp(pw->pw_dir, "/") ? "" :
			    pw->pw_dir, f);
		else if (*s == '$')
			fputs(pw->pw_name, f);
		else
			putc(*s, f);
	return fclose(f) ? (free(text), NULL) : text;
}

static void
put(const char *name, const char *value, const struct passwd *pw)
{
	char *text = value ? fill_in(value, pw) : NULL;

	if (text && setenv(name, text, 1))
		syslog(LOG_WARNING, "%s for %s: %m", name, pw->pw_name);
	free(text);
}

/* Folders with blanks or commas between them, where "~fred" is fred's home */
static void
put_path(const char *name, char *list, const struct passwd *pw)
{
	size_t size;
	char *text = NULL, *word;
	FILE *f = list ? open_memstream(&text, &size) : NULL;
	bool any = false;

	while (f && (word = strsep(&list, " \t,"))) {
		struct passwd *other = NULL;
		size_t n = strcspn(word, "/");
		char *whole = NULL, user[MAXLOGNAME];

		if (!*word)
			continue;
		if (*word == '~' && n > 1 && n <= sizeof(user)) {
			strlcpy(user, word + 1, n);
			/* Not with getpwnam(), which pw may be from */
			char room[2048];
			struct passwd p;

			if (getpwnam_r(user, &p, room, sizeof(room), &other) ||
			    !other)
				continue;
			whole = fill_in(word + n, pw);
			if (whole)
				fprintf(f, "%s%s%s", any ? ":" : "",
				    other->pw_dir, whole);
		} else if ((whole = fill_in(word, pw)))
			fprintf(f, "%s%s", any ? ":" : "", whole);
		any = any || whole;
		free(whole);
	}
	if (f && !fclose(f) && any && setenv(name, text, 1))
		syslog(LOG_WARNING, "%s for %s: %m", name, pw->pw_name);
	free(text);
}

/* "BLOCKSIZE=K,EDITOR=bedit". Commas can be in quotes. */
static void
put_list(char *s, const struct passwd *pw)
{
	while (s && *s) {
		char *from = s + strspn(s, " \t,"), *to, *name = from, *value;
		bool quoted = false;

		for (to = s = from; *s && (quoted || *s != ','); s++)
			if (*s == '"')
				quoted = !quoted;
			else {
				if (*s == '\\' && s[1])
					*to++ = *s++;
				*to++ = *s;
			}
		if (*s)
			s++;
		*to = '\0';
		value = strchr(name, '=');
		if (value && value != name) {
			*value++ = '\0';
			put(name, value, pw);
		}
	}
}

static void
put_class(const struct user_class *c, const struct passwd *pw,
    const char *path)
{
	static const char *const texts[][2] = { { "lang", "LANG" },
	    { "charset", "MM_CHARSET" }, { "timezone", "TZ" },
	    { "mail", "MAIL" } };
	char *s;

	s = class_text(c, "path", path);
	put_path("PATH", s, pw);
	free(s);
	s = class_text(c, "manpath", NULL);
	put_path("MANPATH", s, pw);
	free(s);
	for (size_t i = 0; i < nitems(texts); i++) {
		s = class_text(c, texts[i][0], NULL);
		put(texts[i][1], s, pw);
		free(s);
	}
	s = class_text(c, "setenv", NULL);
	put_list(s, pw);
	free(s);
}

void
user_environment(const struct user_class *c, const struct passwd *pw)
{
	struct user_class own;

	put_class(c, pw, "/bin /usr/bin");
	open_own(&own, pw);
	put_class(&own, pw, NULL);
	free(own.record);
}
