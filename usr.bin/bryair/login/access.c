/* SPDX-License-Identifier: 0BSD */
/* Who may log in where, and when: login.access(5), and login.conf(5) */
#include "access.h"

#include <ctype.h>
#include <errno.h>
#include <fnmatch.h>
#include <grp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <ttyent.h>

#define TABLE "/etc/login.access"

/* ---- The table: "+ or - : users : places", and the first line that fits counts ---- */

typedef bool fits(const char *word, const struct passwd *, const struct place *);

static bool
user_fits(const char *word, const struct passwd *pw, const struct place *at)
{
	char name[256];
	struct group *g;

	(void)at;
	if (!strcmp(word, "ALL") || !strcmp(word, pw->pw_name))
		return true;
	/* "(wheel)" is only the group. */
	strlcpy(name, *word == '(' ? word + 1 : word, sizeof(name));
	if (*word == '(')
		name[strcspn(name, ")")] = '\0';
	if (!(g = getgrnam(name)))
		return false;
	for (char **who = g->gr_mem; *who; who++)
		if (!strcmp(*who, pw->pw_name))
			return true;
	return false;
}

static bool
place_fits(const char *word, const struct passwd *pw, const struct place *at)
{
	const char *from = at->host ? at->host : at->tty ? at->tty : "";
	size_t n = strlen(word), m = strlen(from);

	(void)pw;
	if (!strcmp(word, "ALL") || !strcasecmp(word, from))
		return true;
	if (!strcmp(word, "LOCAL"))
		return !strchr(from, '.');
	if (*word == '.')	/* the end of a computer's name */
		return m > n && !strcasecmp(from + m - n, word);
	/* and the start of its address */
	return n && word[n - 1] == '.' && !strncmp(from, word, n);
}

/* "a b EXCEPT c d": any of the first ones, and none of the others */
static bool
list_fits(char **next, fits *check, const struct passwd *pw,
    const struct place *at)
{
	bool any = false;
	char *word;

	while ((word = strsep(next, " \t,"))) {
		if (!strcmp(word, "EXCEPT"))
			/* All of the rest has to be read, whatever it was. */
			return !list_fits(next, check, pw, at) && any;
		if (*word && !any)
			any = check(word, pw, at);
	}
	return any;
}

static const char *
table_refuses(const struct passwd *pw, const struct place *at)
{
	static const char no[] = "You may not log in from here.";
	FILE *f = fopen(TABLE, "re");
	char *line = NULL, *next, *sign, *users;
	const char *answer = NULL;
	size_t size = 0;
	int n = 0;

	if (!f) {
		if (errno == ENOENT)
			return NULL;
		syslog(LOG_ERR, "%s: %m", TABLE);
		return no;
	}
	while (getline(&line, &size, f) > 0) {
		n++;
		line[strcspn(line, "#\n")] = '\0';
		next = line;
		if (!line[strspn(line, " \t")])
			continue;
		sign = strsep(&next, ":");
		users = strsep(&next, ":");
		sign += strspn(sign, " \t");
		if (!next || strchr(next, ':') || (*sign != '+' &&
		    *sign != '-') || sign[1 + strspn(sign + 1, " \t")]) {
			syslog(LOG_ERR, "%s, line %d: isn't like \"- : users : "
			    "places\"", TABLE, n);
			continue;
		}
		if (list_fits(&users, user_fits, pw, at) && list_fits(&next,
		    place_fits, pw, at)) {
			answer = *sign == '+' ? NULL : no;
			break;
		}
	}
	if (ferror(f)) {
		syslog(LOG_ERR, "%s: %m", TABLE);
		answer = no;
	}
	free(line);
	fclose(f);
	return answer;
}

/* ---- The lists in login.conf ---- */

static bool
tty_matches(const char *word, const struct place *at)
{
	struct ttyent *t;

	if (!strcmp(word, at->tty))
		return true;
	/* or the group that it's in */
	t = getttynam(at->tty);
	return t && t->ty_group && !strcmp(word, t->ty_group);
}

static bool
host_matches(const char *word, const struct place *at)
{
	return !fnmatch(word, at->host, FNM_CASEFOLD);
}

/* "MoWeFr0900-1700". One that ends before it begins goes on after midnight. */
static bool
time_matches(const char *word, const struct place *at)
{
	static const struct { const char *name; int days; } names[] = {
		{ "any", 0x7f }, { "all", 0x7f }, { "wk", 0x3e },
		{ "wd", 0x41 }, { "su", 1 }, { "mo", 2 }, { "tu", 4 },
		{ "we", 8 }, { "th", 16 }, { "fr", 32 }, { "sa", 64 },
	};
	time_t t = time(NULL);
	struct tm now;
	int days = 0, from, to, minute, used = 0;
	size_t i;

	(void)at;
	while (isalpha((unsigned char)*word)) {
		for (i = 0; i < sizeof(names) / sizeof(*names); i++)
			if (!strncasecmp(word, names[i].name,
			    strlen(names[i].name)))
				break;
		if (i == sizeof(names) / sizeof(*names))
			return false;
		days |= names[i].days;
		word += strlen(names[i].name);
	}
	if (sscanf(word, "%4d-%4d%n", &from, &to, &used) != 2 || word[used] ||
	    from < 0 || to < 0 || !localtime_r(&t, &now))
		return false;
	from = from / 100 * 60 + from % 100;
	to = to / 100 * 60 + to % 100;
	minute = now.tm_hour * 60 + now.tm_min;
	if (from <= to)
		return (days >> now.tm_wday & 1) && minute >= from &&
		    minute < to;
	return ((days >> now.tm_wday & 1) && minute >= from) ||
	    ((days >> (now.tm_wday + 6) % 7 & 1) && minute < to);
}

/* What's refused counts more than what's allowed, and no list allows everything. */
static bool
class_refuses(const struct user_class *c, const char *what,
    bool matches(const char *, const struct place *), const struct place *at)
{
	static const char *const ends[] = { "deny", "allow" };
	bool refused = false;

	for (int i = 0; i < 2 && !refused; i++) {
		char name[32], *list, *next, *word;
		bool any = false, some = false;

		snprintf(name, sizeof(name), "%s.%s", what, ends[i]);
		next = list = class_text(c, name, NULL);
		while ((word = strsep(&next, " \t,")))
			if (*word) {
				some = true;
				any = any || matches(word, at);
			}
		refused = some && any == (i == 0);
		free(list);
	}
	return refused;
}

const char *
access_refused_to(const struct user_class *c, const struct passwd *pw,
    const struct place *at)
{
	if (pw->pw_expire && time(NULL) >= pw->pw_expire)
		return "This account has expired.";
	if ((at->tty && class_refuses(c, "ttys", tty_matches, at)) ||
	    (at->host && class_refuses(c, "host", host_matches, at)))
		return "You may not log in from here.";
	if (class_refuses(c, "times", time_matches, at))
		return "You may not log in at this time.";
	return table_refuses(pw, at);
}

const char *
access_refused(const struct user_class *c, const struct passwd *pw,
    const struct place *at)
{
	struct ttyent *t;

	/* ttys(5) says where root can: on those that are "secure". */
	if (!pw->pw_uid && (!(t = getttynam(at->tty)) || !(t->ty_status &
	    TTY_SECURE)))
		return "root can't log in on this terminal.";
	return access_refused_to(c, pw, at);
}
