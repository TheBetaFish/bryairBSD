/* SPDX-License-Identifier: 0BSD */
#ifndef PW_H
#define PW_H

#include <sys/types.h>

#include <stdbool.h>
#include <stdio.h>
#include <sysexits.h>

#include "people.h"

enum kind { USER, GROUP };
enum act { ADD, DEL, MOD, SHOW, NEXT, LOCK, UNLOCK };

/* What was asked for. Texts that weren't given are NULL. */
struct request {
	enum kind kind;
	enum act act;
	const char *name;
	const char *who;		/* a number without an option */
	const char *id;			/* -u or -g */
	const char *root, *etc;		/* "" and "/etc", or -R and -V */
	const char *config, *metalog;
	bool other_etc;			/* -V */
	bool dry, pretty, old_format, all, force, same_id, defaults;
	bool home;			/* make one, or remove it */
	const char *comment, *dir, *expire, *change, *group, *groups, *class,
	    *new_name, *mode, *shell, *method, *skeleton, *base, *ids, *gids;
	const char *members, *more, *fewer;
	const char *password, *stored;	/* -h and -H: a descriptor, or "-" */
};

extern bool quiet;

_Noreturn void fail(int status, const char *format, ...) __printflike(2, 3);
void mention(const char *format, ...) __printflike(1, 2);
/* These end the program when there's no memory. */
char *text(const char *format, ...) __printflike(1, 2);
void *grow(void *old, size_t n, size_t size);

/* ---- files.c: the accounts and groups ---- */

struct user {
	struct person p;
	size_t line;
};

struct team {
	char *name, *password;
	uint32_t gid;
	char **member;
	size_t members, line;
	bool changed;
};

/* All lines of a file, of which comments and what else isn't understood stay as they are */
struct lines {
	char *path;
	char **line;			/* NULL: it's gone */
	size_t n;
	int lock;
	bool changed;
};

struct people {
	struct lines users_file, groups_file;
	struct user *user;
	struct team *team;
	size_t users, teams;
	bool no_passwords;		/* it was only allowed to see /etc/passwd */
};

void people_load(struct people *all, const struct request *r, bool change);
/* What has changed. Nobody else can change them between people_load() and this. */
void people_save(struct people *all, const struct request *r, bool groups_first);

struct user *user_by_name(const struct people *all, const char *name);
struct user *user_by_id(const struct people *all, uint32_t uid);
struct team *team_by_name(const struct people *all, const char *name);
struct team *team_by_id(const struct people *all, uint32_t gid);
/* By name, or by number if none has that name */
struct user *user_any(const struct people *all, const char *what);
struct team *team_any(const struct people *all, const char *what);

char *user_line(const struct person *p);
char *team_line(const struct team *t);
void user_add(struct people *all, const struct person *p);
void user_change(struct people *all, struct user *u, const struct person *p);
void user_remove(struct people *all, struct user *u);
struct team *team_add(struct people *all, const char *name, uint32_t gid);
void team_remove(struct people *all, struct team *t);
bool team_has(const struct team *t, const char *name);
void team_join(struct team *t, const char *name);
void team_leave(struct team *t, const char *name);

/* ---- conf.c: pw.conf(5) ---- */

struct conf {
	char *path;
	const char *method, *skeleton, *mail, *log, *home, *mode, *shells,
	    *shell, *group, *groups, *class;
	bool reuse_uids, reuse_gids;
	uint32_t min_uid, max_uid, min_gid, max_gid;
	uint32_t expire_days, password_days;
};

void conf_load(struct conf *c, const struct request *r);
/* Puts "key = value" into the file, in place of the one that's there. Without a value,
 * everything that isn't there yet gets its default. */
struct setting {
	const char *key, *value;
};
void conf_save(const struct conf *c, const struct setting *set, size_t n);

/* ---- home.c ---- */

void home_make(const struct request *r, const struct people *all,
    const char *skeleton, const char *base, const struct person *p, mode_t mode);
/* Only what belongs to that user */
bool home_remove(const struct request *r, const char *dir, uint32_t uid);
void leftovers_remove(const struct request *r, const char *name, uint32_t uid,
    bool only_one);
void mailbox_make(const struct request *r, const struct person *p);

/* ---- */

/* Seconds since 1970, from a number, "31-Dec-2030" or "+3w" */
uint32_t date_read(const char *text);
mode_t mode_read(const char *text);
void note(const struct conf *c, const struct request *r, const char *format, ...)
    __printflike(3, 4);
/* The password for a line of the file: from -h, -H or the method */
char *password_from(const struct request *r, const char *method,
    const char *name, const char **random);
void check_field(const char *what, const char *value);
void check_name(const char *name);

void user_do(const struct request *r);
void group_do(const struct request *r);
void user_defaults(const struct request *r);
uint32_t next_uid(const struct people *all, const struct conf *c);
uint32_t next_gid(const struct people *all, const struct conf *c);

/* The next word of a list with commas or blanks between, or NULL */
char *word(char **list);

#endif
