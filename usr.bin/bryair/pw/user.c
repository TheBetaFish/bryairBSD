/* SPDX-License-Identifier: 0BSD */
/* useradd, userdel, usermod, usershow, usernext, lock and unlock */
#include <sys/stat.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <paths.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "pw.h"

#define LOCKED "*LOCKED*"

extern char **environ;

/* ---- Showing ---- */

/* One part of the field for the full name, where "&" stands for the name of the account.
 * They are: full name, office, phone at work and phone at home. */
static char *
about(const struct person *p, int part)
{
	char *copy = text("%s", *p->gecos || part ? p->gecos : "User &"),
	    *s = NULL, *all;

	while (part-- >= 0)
		s = copy ? strsep(&copy, ",") : NULL;
	if (!s || !*s)
		return text("[None]");
	all = text("%s", "");
	for (; *s; s++)
		all = *s == '&' ? text("%s%c%s", all, toupper((unsigned char)
		    *p->name), *p->name ? p->name + 1 : "") : text("%s%c", all,
		    *s);
	return all;
}

static char *
when(uint32_t time)
{
	char s[32];
	time_t t = time;

	if (!time || !strftime(s, sizeof(s), "%a %b %e %H:%M:%S %Y",
	    localtime(&t)))
		return text("[None]");
	return text("%s", s);
}

static void
show(const struct people *all, const struct request *r, const struct person *p)
{
	const struct team *own = team_by_id(all, p->gid);
	struct person shown = *p;
	bool any = false;

	if (r->pretty) {
		printf("Login Name: %-17s #%-12u Group: %-17s #%u\n"
		    " Full Name: %s\n"
		    "      Home: %-31s Class: %s\n"
		    "     Shell: %-30s Office: %s\n"
		    "Work Phone: %-26s Home Phone: %s\n"
		    "Acc Expire: %-26s Pwd Expire: %s\n", p->name, p->uid, own ?
		    own->name : "(invalid)", p->gid, about(p, 0), p->dir,
		    p->class, p->shell, about(p, 1), about(p, 2), about(p, 3),
		    when(p->expire), when(p->change));
		for (size_t i = 0; i < all->teams; i++)
			if (team_has(&all->team[i], p->name)) {
				printf("%s%s", any ? "," : "    Groups: ",
				    all->team[i].name);
				any = true;
			}
		if (any)
			printf("\n");
	} else if (r->old_format)
		printf("%s:*:%u:%u:%s:%s:%s\n", p->name, p->uid, p->gid,
		    p->gecos, p->dir, p->shell);
	else {
		if (all->no_passwords)
			shown.password = "*";
		printf("%s\n", user_line(&shown));
	}
}

/* ---- Parts of an account ---- */

static struct user *
find(const struct people *all, const struct request *r)
{
	const char *id = r->who ? r->who : r->id;
	struct user *u;
	uint32_t uid;

	if (r->name)
		u = user_by_name(all, r->name);
	else if (r->who)
		u = user_any(all, r->who);
	else if (!id)
		fail(EX_DATAERR, "which user? Give the name or the ID");
	else if (!number_read(id, &uid))
		fail(EX_USAGE, "%s: -u needs a number", id);
	else
		u = user_by_id(all, uid);
	if (!u && !(r->act == SHOW && r->force))
		fail(EX_NOUSER, "%s: there's no such user", r->name ? r->name :
		    id);
	return u;
}

static uint32_t
id_from(const char *s)
{
	uint32_t uid;

	if (!number_read(s, &uid) || uid == (uint32_t)-1)
		fail(EX_USAGE, "%s: this can't be an ID", s);
	return uid;
}

uint32_t
next_uid(const struct people *all, const struct conf *c)
{
	uint32_t n = c->min_uid;

	if (!c->reuse_uids) {
		for (size_t i = 0; i < all->users; i++)
			if (all->user[i].p.uid > n && all->user[i].p.uid <=
			    c->max_uid)
				n = all->user[i].p.uid;
		if (n++ < c->max_uid)
			return n;
		n = c->min_uid;
	}
	for (; n <= c->max_uid && n >= c->min_uid; n++)
		if (!user_by_id(all, n))
			return n;
	fail(EX_SOFTWARE, "all the IDs for users from %u to %u are taken",
	    c->min_uid, c->max_uid);
}

static struct team *
team_needed(const struct people *all, const char *what)
{
	struct team *t = team_any(all, what);

	if (!t)
		fail(EX_NOUSER, "%s: there's no such group", what);
	return t;
}

static const char *
shell_in(const char *root, const char *shells, const char *shell)
{
	char *folders = text("%s", shells), *folder;
	struct stat st;

	while ((folder = strsep(&folders, ":"))) {
		char *path = text("%s/%s", folder, shell);

		if (*folder && !stat(text("%s%s", root, path), &st) &&
		    S_ISREG(st.st_mode) && (st.st_mode & S_IXUSR))
			return path;
	}
	return NULL;
}

/* A path stays as it is, even if nothing is there. A name is looked for. */
static const char *
find_shell(const struct request *r, const struct conf *c, const char *shell)
{
	const char *path;

	check_field("a shell", shell);
	if (!*shell || strchr(shell, '/'))
		return shell;
	/* A new system in a folder may have no shells yet, but get the same. */
	if ((path = shell_in(r->root, c->shells, shell)) ||
	    (path = shell_in("", c->shells, shell)))
		return path;
	fail(EX_OSFILE, "%s: this shell isn't in %s", shell, c->shells);
}

static const char *
check_dir(const char *dir)
{
	check_field("a home folder", dir);
	if (*dir && *dir != '/')
		fail(EX_DATAERR, "%s: a home folder begins with \"/\"", dir);
	return dir;
}

static bool
is_folder(const struct request *r, const char *dir)
{
	struct stat st;

	return !stat(text("%s%s", r->root, dir), &st) && S_ISDIR(st.st_mode);
}

/* What can be known before anything changes */
static void
look_at_home(const struct request *r, const char *skeleton,
    const struct person *p)
{
	struct stat st;

	if (!r->home)
		return;
	if (!*p->dir)
		fail(EX_CONFIG, "there's no place for a home folder");
	if (r->skeleton && !is_folder(r, skeleton))
		fail(EX_OSFILE, "%s: there's no such folder for what's in a "
		    "home", skeleton);
	if (!lstat(text("%s%s", r->root, p->dir), &st) && !S_ISDIR(st.st_mode))
		fail(EX_OSFILE, "%s is there already, and isn't a folder",
		    p->dir);
}

static void
about_root(const struct person *p)
{
	if (!p->uid)
		mention("%s can do everything that root can, with the ID 0",
		    p->name);
}

static void
join_teams(const struct people *all, const char *names, const char *name)
{
	char *list = text("%s", names), *w;

	while ((w = word(&list)))
		team_join(team_needed(all, w), name);
}

static void
done(const struct people *all, const struct conf *c, const struct request *r,
    const struct person *p)
{
	const struct team *own = team_by_id(all, p->gid);

	note(c, r, "%s(%u):%s(%u):%s:%s:%s", p->name, p->uid, own ? own->name :
	    "", p->gid, p->gecos, p->dir, p->shell);
}

static void
make_home(const struct people *all, const struct conf *c,
    const struct request *r, const char *skeleton, const struct person *p,
    mode_t mode)
{
	home_make(r, all, skeleton, r->base ? r->base : c->home, p, mode);
	note(c, r, "%s(%u) home %s made", p->name, p->uid, p->dir);
}

static void
welcome(const struct conf *c, const struct request *r, const char *name)
{
	char *args[] = { text("sendmail"), text("-oi"), text("--"),
	    text("%s", name), NULL }, part[4096];
	posix_spawn_file_actions_t files;
	FILE *from, *to = tmpfile();
	size_t n;
	pid_t pid;

	if (!*c->mail || *r->root || r->other_etc)
		return;
	if (!(from = fopen(c->mail, "re")) || !to) {
		mention("%s: %s", c->mail, strerror(errno));
		return;
	}
	fprintf(to, "From: root\nTo: %s\nSubject: Welcome\n\n", name);
	while ((n = fread(part, 1, sizeof(part), from)))
		fwrite(part, 1, n, to);
	fclose(from);
	rewind(to);
	posix_spawn_file_actions_init(&files);
	posix_spawn_file_actions_adddup2(&files, fileno(to), 0);
	if (!posix_spawn(&pid, _PATH_SENDMAIL, &files, NULL, args, environ))
		while (waitpid(pid, NULL, 0) < 0 && errno == EINTR)
			;
	fclose(to);
}

/* ---- Doing it ---- */

static uint32_t
after_days(uint32_t days)
{
	uint64_t then = (uint64_t)time(NULL) + days * (uint64_t)86400;

	return !days ? 0 : then > UINT32_MAX ? UINT32_MAX : (uint32_t)then;
}

static void
add(struct people *all, const struct conf *c, const struct request *r)
{
	const char *shown = NULL, *skeleton = r->skeleton ? r->skeleton :
	    c->skeleton, *groups = r->groups ? r->groups : c->groups, *group =
	    r->group ? r->group : c->group;
	const struct user *same;
	struct team *own;
	struct person p = { .name = r->name };
	mode_t mode = mode_read(r->mode ? r->mode : c->mode);

	if (!r->name)
		fail(EX_DATAERR, "the user needs a name");
	check_name(p.name);
	if (user_by_name(all, p.name))
		fail(EX_DATAERR, "%s: there is a user with that name already",
		    p.name);
	p.uid = r->id ? id_from(r->id) : next_uid(all, c);
	about_root(&p);
	if (!r->same_id && (same = user_by_id(all, p.uid)))
		fail(EX_DATAERR, "%s has the ID %u already", same->p.name, p.uid);
	if (*group)
		own = team_needed(all, group);
	else if (!(own = team_by_name(all, p.name)))
		own = team_add(all, p.name, team_by_id(all, p.uid) ?
		    next_gid(all, c) : p.uid);
	p.gid = own->gid;
	join_teams(all, groups, p.name);
	p.gecos = r->comment ? r->comment : "User &";
	check_field("the full name", p.gecos);
	p.class = r->class ? r->class : c->class;
	check_field("a class", p.class);
	p.dir = check_dir(r->dir ? r->dir : *(r->base ? r->base : c->home) ?
	    text("%s/%s", r->base ? r->base : c->home, p.name) : "");
	p.shell = find_shell(r, c, r->shell ? r->shell : c->shell);
	p.expire = r->expire ? date_read(r->expire) :
	    after_days(c->expire_days);
	p.change = r->change ? date_read(r->change) :
	    after_days(c->password_days);
	look_at_home(r, skeleton, &p);
	p.password = password_from(r, r->method ? r->method : c->method,
	    p.name, &shown);
	if (!r->dry) {
		user_add(all, &p);
		people_save(all, r, true);
		done(all, c, r, &p);
		mailbox_make(r, &p);
		if (r->home)
			make_home(all, c, r, skeleton, &p, mode);
		welcome(c, r, p.name);
	}
	if (shown)
		printf("%s\n", shown);
	if (r->dry)
		show(all, r, &p);
}

static void
rename_user(struct people *all, struct person *p, const char *name)
{
	check_name(name);
	if (user_by_name(all, name))
		fail(EX_DATAERR, "%s: there is a user with that name already",
		    name);
	for (size_t i = 0; i < all->teams; i++)
		for (size_t m = 0; m < all->team[i].members; m++)
			if (!strcmp(all->team[i].member[m], p->name)) {
				all->team[i].member[m] = text("%s", name);
				all->team[i].changed = true;
			}
	p->name = name;
}

static void
change(struct people *all, const struct conf *c, const struct request *r)
{
	struct user *u = find(all, r);
	struct person p = u->p;
	const char *shown = NULL, *skeleton = r->skeleton ? r->skeleton :
	    c->skeleton;
	mode_t mode = mode_read(r->mode ? r->mode : c->mode);
	bool is_root = !strcmp(p.name, "root");
	const struct user *same;
	uint32_t uid;

	if (r->new_name && strcmp(r->new_name, p.name)) {
		if (is_root)
			fail(EX_DATAERR, "root has to keep its name");
		rename_user(all, &p, r->new_name);
	}
	/* With a name or a bare number in front, -u is the new ID. */
	if (r->id && (r->name || r->who) && (uid = id_from(r->id)) != p.uid) {
		if (is_root)
			fail(EX_DATAERR, "root has to keep its ID");
		if (uid && (same = user_by_id(all, uid)))
			mention("%s has the ID %u too, so both can do the same",
			    same->p.name, uid);
		p.uid = uid;
		about_root(&p);
	}
	if (r->group)
		p.gid = team_needed(all, r->group)->gid;
	if (r->groups) {
		char *list = text("%s", r->groups), *w;

		/* In those that stay, the place in the list stays too. */
		for (size_t i = 0; i < all->teams; i++)
			if (team_has(&all->team[i], p.name)) {
				char *copy = text("%s", r->groups);
				bool stays = false;

				while ((w = word(&copy)))
					stays |= team_needed(all, w) ==
					    &all->team[i];
				if (!stays)
					team_leave(&all->team[i], p.name);
			}
		while ((w = word(&list)))
			team_join(team_needed(all, w), p.name);
	}
	if (r->comment)
		check_field("the full name", p.gecos = r->comment);
	if (r->class)
		check_field("a class", p.class = r->class);
	if (r->dir)
		p.dir = check_dir(r->dir);
	if (r->shell)
		p.shell = find_shell(r, c, r->shell);
	if (r->expire)
		p.expire = date_read(r->expire);
	if (r->change)
		p.change = date_read(r->change);
	look_at_home(r, skeleton, &p);
	if (r->dir && *p.dir && !r->home && !is_folder(r, p.dir))
		mention("there's no folder %s yet. With -m it would be made",
		    p.dir);
	if (r->password || r->stored || r->method)
		p.password = password_from(r, r->method ? r->method : "no",
		    p.name, &shown);
	if (!r->dry) {
		user_change(all, u, &p);
		people_save(all, r, true);
		done(all, c, r, &p);
		if (r->home)
			make_home(all, c, r, skeleton, &p, mode);
	}
	if (shown)
		printf("%s\n", shown);
	if (r->dry)
		show(all, r, &p);
}

static void
delete(struct people *all, const struct conf *c, const struct request *r)
{
	struct user *u = find(all, r);
	const struct person p = u->p;
	struct team *own;
	bool only_one = true, others = false;

	if (!strcmp(p.name, "root"))
		fail(EX_DATAERR, "root has to stay");
	for (size_t i = 0; i < all->users; i++)
		if (&all->user[i] != u) {
			only_one = only_one && all->user[i].p.uid != p.uid;
			others = others || all->user[i].p.gid == p.gid;
		}
	user_remove(all, u);
	for (size_t i = 0; i < all->teams; i++)
		team_leave(&all->team[i], p.name);
	/* A group of their own, which nobody else is in */
	if ((own = team_by_name(all, p.name)) && own->gid == p.gid &&
	    !own->members && !others)
		team_remove(all, own);
	people_save(all, r, false);
	note(c, r, "%s(%u) account removed", p.name, p.uid);
	leftovers_remove(r, p.name, p.uid, only_one);
	if (!r->home)
		return;
	if (!only_one)
		mention("%s stays, because someone else has the same ID",
		    p.dir);
	else if (*p.dir == '/' && home_remove(r, p.dir, p.uid))
		note(c, r, "%s(%u) home '%s' removed", p.name, p.uid, p.dir);
}

static void
lock(struct people *all, const struct conf *c, const struct request *r)
{
	struct user *u = find(all, r);
	struct person p = u->p;
	const size_t n = strlen(LOCKED);
	bool is = !strncmp(p.password, LOCKED, n);

	if (is == (r->act == LOCK))
		fail(EX_DATAERR, is ? "%s is locked already" :
		    "%s isn't locked", p.name);
	p.password = is ? p.password + n : text("%s%s", LOCKED, p.password);
	user_change(all, u, &p);
	people_save(all, r, false);
	note(c, r, "%s(%u)", p.name, p.uid);
}

void
user_do(const struct request *r)
{
	struct people all;
	struct user *u;
	struct conf c;

	conf_load(&c, r);
	people_load(&all, r, r->act != SHOW && r->act != NEXT && !r->dry);
	switch (r->act) {
	case ADD:
		add(&all, &c, r);
		break;
	case DEL:
		delete(&all, &c, r);
		break;
	case MOD:
		change(&all, &c, r);
		break;
	case SHOW:
		for (size_t i = 0; r->all && i < all.users; i++)
			show(&all, r, &all.user[i].p);
		if (r->all)
			break;
		u = find(&all, r);
		show(&all, r, u ? &u->p : &(struct person){ .name = "nouser",
		    .password = "*", .class = "", .gecos = "User &", .dir =
		    "/nonexistent", .shell = "/bin/sh", .uid = (uint32_t)-1,
		    .gid = (uint32_t)-1 });
		break;
	case NEXT:
		printf("%u:%u\n", next_uid(&all, &c), next_gid(&all, &c));
		break;
	case LOCK:
	case UNLOCK:
		lock(&all, &c, r);
		break;
	}
}

/* ---- useradd -D ---- */

static void
range(const char *s, const char **low, const char **high)
{
	char *copy = text("%s", s), *first = strsep(&copy, ",");
	uint32_t a = id_from(first), b = copy ? id_from(copy) : a;

	if (a > b)
		fail(EX_DATAERR, "%s: the second has to be higher", s);
	*low = first;
	*high = copy;
}

void
user_defaults(const struct request *r)
{
	struct setting set[16];
	struct people all = { 0 };
	struct conf c;
	const char *value[2];
	size_t n = 0;
	uint32_t days;

	if (r->name || r->who)
		fail(EX_DATAERR, "-D is for nobody in particular, so there "
		    "can't be a name");
	conf_load(&c, r);
	if (r->group || r->groups)
		people_load(&all, r, false);
#define SET(k, v) set[n++] = (struct setting){ k, v }
	if (r->base)
		SET("home", check_dir(r->base));
	for (int i = 0; i < 2; i++) {
		const char *s = i ? r->change : r->expire;

		if (!s)
			continue;
		if (!number_read(s, &days) || days > 100000)
			fail(EX_DATAERR, "%s: this has to be a number of days",
			    s);
		SET(i ? "password_days" : "expire_days", s);
	}
	if (r->group)
		SET("defaultgroup", *r->group ? team_needed(&all, r->group)->name
		    : "");
	if (r->groups) {
		char *list = text("%s", r->groups), *w, *names = text("%s", "");

		while ((w = word(&list)))
			names = text("%s%s%s", names, *names ? "," : "",
			    team_needed(&all, w)->name);
		SET("extragroups", names);
	}
	if (r->class) {
		check_field("a class", r->class);
		SET("defaultclass", r->class);
	}
	if (r->skeleton) {
		if (*r->skeleton && !is_folder(r, r->skeleton))
			fail(EX_OSFILE, "%s: there's no such folder",
			    r->skeleton);
		SET("skeleton", *r->skeleton ? r->skeleton : "no");
	}
	if (r->mode) {
		(void)mode_read(r->mode);
		SET("homemode", r->mode);
	}
	if (r->shell) {
		(void)find_shell(r, &c, r->shell);
		SET("defaultshell", r->shell);
	}
	if (r->method) {
		if (strcmp(r->method, "no") && strcmp(r->method, "none") &&
		    strcmp(r->method, "yes") && strcmp(r->method, "random"))
			fail(EX_DATAERR, "%s: it's no, yes, none or random",
			    r->method);
		SET("defaultpasswd", r->method);
	}
	for (int i = 0; i < 2; i++) {
		const char *s = i ? r->gids : r->id;

		if (!s)
			continue;
		range(s, &value[0], &value[1]);
		SET(i ? "mingid" : "minuid", value[0]);
		if (value[1])
			SET(i ? "maxgid" : "maxuid", value[1]);
	}
	conf_save(&c, set, n);
}
