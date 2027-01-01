/* SPDX-License-Identifier: 0BSD */
/* /etc/master.passwd and /etc/group, line by line */
#include <sys/stat.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pw.h"

enum { PATIENCE = 30 };

static void
split(struct lines *f, const char *all)
{
	for (size_t n; *all; all += n + (all[n] == '\n')) {
		n = strcspn(all, "\n");
		f->line = grow(f->line, f->n + 1, sizeof(*f->line));
		f->line[f->n++] = text("%.*s", (int)n, all);
	}
}

/* Returns false if it may not be read. */
static bool
load(struct lines *f, char *path, bool change)
{
	size_t size;
	char *all;
	int fd;

	f->path = path;
	f->lock = -1;
	if (change) {
		if ((fd = f->lock = people_lock(path, PATIENCE)) < 0)
			exit(EX_IOERR);
	} else if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) {
		if (errno == EACCES)
			return false;
		fail(EX_OSFILE, "%s: %s", path, strerror(errno));
	}
	if (!(all = people_read(fd, &size)))
		fail(EX_OSFILE, "%s: %s", path, strerror(errno));
	split(f, all);
	people_forget(all, size);
	if (!change)
		close(fd);
	return true;
}

/* /etc/passwd has less, so what's missing gets filled in. */
static void
fill_up(struct lines *f)
{
	for (size_t i = 0; i < f->n; i++) {
		char *rest = f->line[i];

		for (int n = 0; n < 4 && rest; n++)
			if ((rest = strchr(rest, ':')))
				rest++;
		if (rest && !line_empty(f->line[i]))
			f->line[i] = text("%.*s:0:0:%s", (int)(rest -
			    f->line[i]), f->line[i], rest);
	}
}

static void
read_users(struct people *all)
{
	struct lines *f = &all->users_file;

	for (size_t i = 0; i < f->n; i++) {
		struct person p;
		const char *wrong;

		if (line_empty(f->line[i]))
			continue;
		if ((wrong = person_read(text("%s", f->line[i]), &p)))
			fail(EX_IOERR, "%s, line %zu: %s", f->path, i + 1, wrong);
		if (p.nis)
			continue;
		all->user = grow(all->user, all->users + 1, sizeof(*all->user));
		all->user[all->users++] = (struct user){ p, i };
	}
}

static void
read_teams(struct people *all)
{
	struct lines *f = &all->groups_file;

	for (size_t i = 0; i < f->n; i++) {
		struct team t = { .line = i };
		char *rest, *field[4], *who;
		int n = 0;

		if (line_empty(f->line[i]) || strchr("+-", *f->line[i]))
			continue;
		rest = text("%s", f->line[i]);
		while (n < 4 && rest)
			field[n++] = strsep(&rest, ":");
		if (n < 4 || rest || !*field[0] || !number_read(field[2],
		    &t.gid))
			fail(EX_IOERR, "%s, line %zu: this isn't a group",
			    f->path, i + 1);
		t.name = field[0];
		t.password = field[1];
		while ((who = strsep(&field[3], ",")))
			if (*who) {
				t.member = grow(t.member, t.members + 1,
				    sizeof(*t.member));
				t.member[t.members++] = who;
			}
		all->team = grow(all->team, all->teams + 1, sizeof(*all->team));
		all->team[all->teams++] = t;
	}
}

void
people_load(struct people *all, const struct request *r, bool change)
{
	*all = (struct people){ 0 };
	/* Always in this order, so that two of these never wait for each other. */
	if (!load(&all->users_file, text("%s/%s", r->etc, _MASTERPASSWD),
	    change)) {
		if (!load(&all->users_file, text("%s/%s", r->etc, _PASSWD),
		    false))
			fail(EX_NOPERM, "%s can't be read",
			    all->users_file.path);
		fill_up(&all->users_file);
		all->no_passwords = true;
	}
	if (!load(&all->groups_file, text("%s/group", r->etc), change))
		fail(EX_NOPERM, "%s can't be read", all->groups_file.path);
	read_users(all);
	read_teams(all);
}

/* ---- Writing them ---- */

static char *
join(const struct lines *f, size_t *size)
{
	char *all = NULL;
	FILE *to = open_memstream(&all, size);

	for (size_t i = 0; to && i < f->n; i++)
		if (f->line[i])
			fprintf(to, "%s\n", f->line[i]);
	if (!to || (ferror(to) | fclose(to)))
		fail(EX_OSERR, "there's not enough memory");
	return all;
}

static bool
save_users(struct people *all, const struct request *r)
{
	const struct people_install how = { .dir = r->etc,
	    .called = all->users_file.path, .passwd = true };
	size_t size;
	char *new;
	bool ok;

	if (!all->users_file.changed)
		return true;
	new = join(&all->users_file, &size);
	ok = people_install(&how, new, size);
	people_forget(new, size);
	return ok;
}

static bool
save_teams(struct people *all)
{
	struct lines *f = &all->groups_file;
	size_t size;
	char *new;
	bool ok;

	for (size_t i = 0; i < all->teams; i++)
		if (all->team[i].changed) {
			f->line[all->team[i].line] = team_line(&all->team[i]);
			f->changed = true;
		}
	if (!f->changed)
		return true;
	new = join(f, &size);
	ok = people_replace(f->path, new, size, 0644);
	people_forget(new, size);
	return ok;
}

void
people_save(struct people *all, const struct request *r, bool groups_first)
{
	sigset_t all_of_them, before;
	bool ok;

	/* ^C between the two files would leave half of the change. */
	sigfillset(&all_of_them);
	sigprocmask(SIG_BLOCK, &all_of_them, &before);
	/* If the second doesn't work out, then there's a group too many, which does
	 * no harm, but never a user without their group. */
	if (groups_first)
		ok = save_teams(all) && save_users(all, r);
	else
		ok = save_users(all, r) && save_teams(all);
	if (!ok)
		exit(EX_IOERR);
	sigprocmask(SIG_SETMASK, &before, NULL);
}

/* ---- Finding ---- */

struct user *
user_by_name(const struct people *all, const char *name)
{
	for (size_t i = 0; i < all->users; i++)
		if (!strcmp(all->user[i].p.name, name))
			return &all->user[i];
	return NULL;
}

struct user *
user_by_id(const struct people *all, uint32_t uid)
{
	for (size_t i = 0; i < all->users; i++)
		if (all->user[i].p.uid == uid)
			return &all->user[i];
	return NULL;
}

struct team *
team_by_name(const struct people *all, const char *name)
{
	for (size_t i = 0; i < all->teams; i++)
		if (!strcmp(all->team[i].name, name))
			return &all->team[i];
	return NULL;
}

struct team *
team_by_id(const struct people *all, uint32_t gid)
{
	for (size_t i = 0; i < all->teams; i++)
		if (all->team[i].gid == gid)
			return &all->team[i];
	return NULL;
}

struct user *
user_any(const struct people *all, const char *what)
{
	struct user *u = user_by_name(all, what);
	uint32_t id;

	return u || !number_read(what, &id) ? u : user_by_id(all, id);
}

struct team *
team_any(const struct people *all, const char *what)
{
	struct team *t = team_by_name(all, what);
	uint32_t id;

	return t || !number_read(what, &id) ? t : team_by_id(all, id);
}

/* ---- Changing ---- */

char *
user_line(const struct person *p)
{
	return text("%s:%s:%u:%u:%s:%u:%u:%s:%s:%s", p->name, p->password,
	    p->uid, p->gid, p->class, p->change, p->expire, p->gecos, p->dir,
	    p->shell);
}

char *
team_line(const struct team *t)
{
	char *line = text("%s:%s:%u:", t->name, t->password, t->gid);

	for (size_t i = 0; i < t->members; i++)
		line = text("%s%s%s", line, i ? "," : "", t->member[i]);
	return line;
}

/* At the end, but before the lines for NIS, which are for everyone else */
static size_t
new_line(struct lines *f, char *line)
{
	size_t at = 0;

	while (at < f->n && (!f->line[at] || (*f->line[at] != '+' &&
	    *f->line[at] != '-')))
		at++;
	f->line = grow(f->line, f->n + 1, sizeof(*f->line));
	memmove(f->line + at + 1, f->line + at, (f->n - at) *
	    sizeof(*f->line));
	f->line[at] = line;
	f->n++;
	f->changed = true;
	return at;
}

void
user_add(struct people *all, const struct person *p)
{
	(void)new_line(&all->users_file, user_line(p));
}

void
user_change(struct people *all, struct user *u, const struct person *p)
{
	char *line = user_line(p);

	u->p = *p;
	/* The same in another form, like an empty field for a 0, is no change. */
	if (strcmp(line, all->users_file.line[u->line])) {
		all->users_file.line[u->line] = line;
		all->users_file.changed = true;
	}
}

void
user_remove(struct people *all, struct user *u)
{
	all->users_file.line[u->line] = NULL;
	all->users_file.changed = true;
}

struct team *
team_add(struct people *all, const char *name, uint32_t gid)
{
	struct team t = { .name = text("%s", name), .password = text("*"),
	    .gid = gid, .changed = true };

	t.line = new_line(&all->groups_file, text("%s", ""));
	for (size_t i = 0; i < all->teams; i++)
		if (all->team[i].line >= t.line)
			all->team[i].line++;
	all->team = grow(all->team, all->teams + 1, sizeof(*all->team));
	all->team[all->teams] = t;
	return &all->team[all->teams++];
}

void
team_remove(struct people *all, struct team *t)
{
	all->groups_file.line[t->line] = NULL;
	all->groups_file.changed = true;
	t->changed = false;
}

bool
team_has(const struct team *t, const char *name)
{
	for (size_t i = 0; i < t->members; i++)
		if (!strcmp(t->member[i], name))
			return true;
	return false;
}

void
team_join(struct team *t, const char *name)
{
	if (team_has(t, name))
		return;
	t->member = grow(t->member, t->members + 1, sizeof(*t->member));
	t->member[t->members++] = text("%s", name);
	t->changed = true;
}

void
team_leave(struct team *t, const char *name)
{
	size_t kept = 0;

	for (size_t i = 0; i < t->members; i++)
		if (strcmp(t->member[i], name))
			t->member[kept++] = t->member[i];
	t->changed |= kept != t->members;
	t->members = kept;
}
