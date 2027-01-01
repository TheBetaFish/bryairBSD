/* SPDX-License-Identifier: 0BSD */
/* /etc/pw.conf: "key = value", where lists have commas in them and values can be in
 * quotes */
#include <sys/stat.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pw.h"

enum { LINE_MOST = 1024 };

/* The order of a new file, what's in it then, and why */
static const struct {
	const char *key, *value, *why;
} defaults[] = {
	{ "defaultpasswd", "no", "The password of a new user: no (none fits), "
	    "random (it's shown),\n# yes (the user's name) or none (no password "
	    "is needed)" },
	{ "reuseuids", "no", "Give out IDs again that belonged to someone "
	    "who's gone?" },
	{ "reusegids", "no", NULL },
	{ "skeleton", "/usr/share/skel", "What's in a new home folder comes "
	    "from here." },
	{ "newmail", "no", "The text of a mail for new users, or no" },
	{ "logfile", "/var/log/userlog", "Who changed what, or no" },
	{ "home", "/home", "Where home folders are, and who may open them" },
	{ "homemode", "0777", NULL },
	{ "shellpath", "/bin:/usr/bin:/usr/local/bin:/usr/sbin", "Where "
	    "shells are" },
	{ "shells", "sh,csh,tcsh", NULL },
	{ "defaultshell", "sh", "For those who don't ask for another" },
	{ "defaultgroup", "", "Empty: everyone gets a group of their own." },
	{ "extragroups", "", "Groups for everyone, besides that one" },
	{ "defaultclass", "", "See login.conf(5)." },
	{ "minuid", "1000", "New IDs are between these." },
	{ "maxuid", "32000", NULL },
	{ "mingid", "1000", NULL },
	{ "maxgid", "32000", NULL },
	{ "expire_days", "0", "After so many days a new account ends, or its "
	    "password. 0: never" },
	{ "password_days", "0", NULL },
};

/* Is this line about a known key? Then its value is the rest, without "=". */
static int
key_of(const char *line, const char **value)
{
	size_t n;

	line += strspn(line, " \t");
	n = strcspn(line, " \t=");
	for (size_t i = 0; i < nitems(defaults); i++)
		if (strlen(defaults[i].key) == n && !strncmp(line,
		    defaults[i].key, n)) {
			*value = line + n + strspn(line + n, " \t=");
			return (int)i;
		}
	return -1;
}

static char *
without_quotes(const char *value)
{
	char *copy = text("%s", value), *to = copy;

	for (const char *s = value; *s && *s != '\n'; s++)
		if (*s != '"')
			*to++ = *s;
	while (to > copy && strchr(" \t\r", to[-1]))
		to--;
	*to = '\0';
	return copy;
}

static bool
is_yes(const char *s)
{
	return !strcasecmp(s, "yes") || !strcasecmp(s, "true") ||
	    !strcasecmp(s, "on") || !strcmp(s, "1");
}

/* Blank and "no" are the same for most of them. */
static const char *
or_none(const char *s)
{
	return strcasecmp(s, "no") ? s : "";
}

static uint32_t
number(const struct conf *c, const char *key, const char *value)
{
	uint32_t n;

	if (!number_read(value, &n))
		fail(EX_CONFIG, "%s: %s = %s: that isn't a number", c->path,
		    key, value);
	return n;
}

void
conf_load(struct conf *c, const struct request *r)
{
	const char *value[nitems(defaults)], *v;
	char line[LINE_MOST + 1];
	FILE *f;
	int i;

	*c = (struct conf){ .path = r->config ? text("%s", r->config) :
	    text("%s/pw.conf", r->etc) };
	for (size_t n = 0; n < nitems(defaults); n++)
		value[n] = defaults[n].value;
	if ((f = fopen(c->path, "re"))) {
		while (fgets(line, sizeof(line), f)) {
			if (!strchr(line, '\n') && !feof(f)) {
				/* Too long, and so it's a comment. */
				while ((i = getc(f)) != '\n' && i != EOF)
					;
			} else if (!line_empty(line) && (i = key_of(line, &v)) >=
			    0)
				value[i] = without_quotes(v);
		}
		fclose(f);
	} else if (errno != ENOENT)
		fail(EX_CONFIG, "%s: %s", c->path, strerror(errno));

	i = 0;
#define NEXT value[i++]
#define NUMBER(into) c->into = number(c, defaults[i].key, value[i]), i++
	c->method = NEXT;
	c->reuse_uids = is_yes(NEXT);
	c->reuse_gids = is_yes(NEXT);
	c->skeleton = or_none(NEXT);
	c->mail = or_none(NEXT);
	c->log = or_none(NEXT);
	c->home = NEXT;
	c->mode = NEXT;
	c->shells = NEXT;
	i++;	/* A shell that's in those folders is good enough. */
	c->shell = NEXT;
	c->group = or_none(NEXT);
	c->groups = or_none(NEXT);
	c->class = NEXT;
	NUMBER(min_uid);
	NUMBER(max_uid);
	NUMBER(min_gid);
	NUMBER(max_gid);
	NUMBER(expire_days);
	NUMBER(password_days);
}

static char *
setting(const char *key, const char *value)
{
	uint32_t n;

	return text(number_read(value, &n) ? "%s = %s" : "%s = \"%s\"", key,
	    value);
}

void
conf_save(const struct conf *c, const struct setting *set, size_t n)
{
	bool there[nitems(defaults)] = { false }, old = false;
	char *all = NULL, *line = NULL;
	const char *v;
	size_t size, room = 0;
	FILE *to = open_memstream(&all, &size), *f = fopen(c->path, "re");
	int i;

	if (!to)
		fail(EX_OSERR, "there's not enough memory");
	/* What the file has besides, comments too, stays. */
	while (f && getline(&line, &room, f) > 0) {
		old = true;
		i = line_empty(line) ? -1 : key_of(line, &v);
		line[strcspn(line, "\n")] = '\0';
		for (size_t s = 0; i >= 0 && s < n; s++)
			if (!strcmp(set[s].key, defaults[i].key)) {
				free(line);
				line = setting(set[s].key, set[s].value);
				room = 0;
			}
		if (i >= 0)
			there[i] = true;
		fprintf(to, "%s\n", line);
	}
	if (f)
		fclose(f);
	if (!old)
		fprintf(to, "# What pw(8) does when nothing else is asked for, "
		    "see pw.conf(5)\n");
	for (size_t d = 0; d < nitems(defaults); d++) {
		const char *value = NULL;

		for (size_t s = 0; s < n; s++)
			if (!strcmp(set[s].key, defaults[d].key))
				value = set[s].value;
		if (there[d] || (old && !value))
			continue;
		if (!old && defaults[d].why)
			fprintf(to, "\n# %s\n", defaults[d].why);
		fprintf(to, "%s\n", setting(defaults[d].key, value ? value :
		    defaults[d].value));
	}
	if (ferror(to) | fclose(to))
		fail(EX_OSERR, "there's not enough memory");
	if (!people_replace(c->path, all, size, 0644))
		exit(EX_IOERR);
}
