/* SPDX-License-Identifier: 0BSD */
/* Where the pages are, and what they're about */
#ifndef FIND_H
#define FIND_H

#include <stdbool.h>
#include <stddef.h>

struct words {
	char **s;
	int n;
};
void words_add(struct words *, const char *, size_t);
bool words_has(const struct words *, const char *);
void words_split(struct words *, const char *, const char *);
void words_free(struct words *);

/* Directories from -M, MANPATH, PATH and the settings. The last is for more that comes first. */
void man_dirs(struct words *, const char *, const char *, bool);
void man_locales(struct words *, const char *);

struct about_page {
	struct words names;
	char *section, *arch, *text, *file, *dir;
};

struct index {
	struct about_page *page;
	int n, room;
};
/* Reads what makewhatis wrote, or if it didn't, the pages themselves. */
void index_read(struct index *, const char *);
bool index_make(struct index *, const char *, bool);
bool index_add(struct index *, const char *, const char *);
void index_drop(struct index *, const char *);
bool index_write(struct index *, const char *);
bool index_load(struct index *, const char *);
void index_sort(struct index *);
void index_free(struct index *);
void index_print(const struct about_page *, const char *);

/* apropos */
struct expression;
struct expression *expression_read(char **, int, bool);
bool expression_fits(const struct expression *, struct about_page *);

/* man: the files of a page. All of them, or only the first. */
struct wanted {
	struct words dirs, sections, locales;
	const char *arch, *machine;
	bool all;
	int talk;
};
void find_page(const struct wanted *, const char *, struct words *);

/* main.c */
struct keys;
bool read_keys(const char *, struct keys *);
char *read_page_file(const char *, size_t *);

/* keys.c: what a page marks, by macro */
struct key {
	char *name, *value;
};
struct keys {
	struct key *key;
	int n, room;
	bool names;		/* only the names and what it's about */
	char *title, *section, *arch;
};
void keys_add(struct keys *, const char *, const char *);
void keys_free(struct keys *);

extern int talk;
#endif
