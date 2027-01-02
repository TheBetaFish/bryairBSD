/* SPDX-License-Identifier: 0BSD */
#ifndef BRYAIR_PAGER_H
#define BRYAIR_PAGER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "term.h"

#define KNOWN(a)	(sizeof(a) / sizeof(*(a)))

/* ---- text.c: a file, cut into lines only as far as needed ---- */

struct line {
	uint64_t at, number;
	size_t len;
	bool more;		/* It goes on with the line before: that was too long. */
};

struct text {
	int fd;
	bool is_file;		/* It can be read again. Otherwise it's all kept. */
	bool at_end;		/* There's no more, at least for now. */
	size_t count;		/* Lines known so far. */
	uint64_t size;		/* Bytes known so far, */
	uint64_t last;		/* and the number of the last line. */
	int error;
	int log;		/* What's read goes here as well, if it isn't -1. */
};

extern struct text text;

void text_open(int fd, bool is_file, const char *first, size_t n);
void text_close(void);
void text_again(void);		/* Cuts it into lines anew. */
bool text_more(void);		/* Reads more. Returns false at the end. */
struct line text_line(size_t i);
const char *text_bytes(uint64_t at, size_t want, size_t *n);
size_t text_find(uint64_t at);	/* The last line that starts there or before. */
size_t text_number(uint64_t number);

/* ---- look.c: what lines look like ---- */

enum { BOLD = 1, UNDERLINE = 2, REVERSE = 4, ITALIC = 8, DIM = 16, BLINK = 32, MATCH = 64 };

struct style {
	int flags;
	int fg, bg;		/* -1, 0 to 255, or 0x1000000 | rgb. */
};

struct glyph {
	size_t at, len;		/* Where in shape.text. */
	int width;
	struct style style;
};

struct shape {
	char *text;		/* Without colours and the like. */
	size_t len, cap;
	struct glyph *g;
	size_t n, room;
	size_t *row;		/* The first glyph of each row on the screen. */
	size_t rows, row_room;
	int width;
	bool found;		/* There's a match in it. */
};

void look_line(struct shape *s, size_t i);
void look_row(const struct shape *s, size_t row);
void look_put(const char *name, const char *s);
void look_start(void);
bool look_color(const char *s);
int look_gutter(void);
const char *look_plain(const char *p, size_t n, size_t *len);

struct pattern {
	char *text;
	void *regex;		/* NULL: just this text. */
	bool not;
};

bool pattern_set(struct pattern *p, const char *s, bool plain);
bool pattern_find(const struct pattern *p, const char *s, size_t n, size_t from,
    size_t *a, size_t *b);
bool pattern_fits(const struct pattern *p, const char *s, size_t n);

/* ---- options.c ---- */

struct options {
	int icase, quit_at_eof, force, quit_if_short, hilite, numbers, status, quit_intr;
	int no_open, prompt, squeeze, chop, control, unread, same_screen, no_tilde, skip;
	int window, number_width, wheel, mouse, redraw, wrap_words, colors, backslash;
	int close_follow, whole, follow_name, status_width;
	int header, header_cols;
	uint64_t header_at;
	int tabs[16], tab_count;
	double target, shift;	/* Below 1: a part of the screen. */
	char *log, *pattern, *prompts[6], *tag, *tags, *command, *search;
	bool log_over, more, help, version;
};

extern struct options opt;

enum { SHORT, MEDIUM, LONG, INFO, WAITING, HELP };

void options_start(const char *name);
/* The names of files are moved to the front. Returns how many there are. */
int options_read(int argc, char **argv);
/* From within: changes one, or shows it. Returns false if it was cancelled. */
void option_ask(bool only_show);

/* ---- prompt.c ---- */

char *prompt_make(const char *s);
char *prompt_quote(const char *s);

/* ---- bpager.c ---- */

struct shown {
	size_t line, row;
	bool none;		/* It's past the end. */
};

extern char message[256];
extern struct shape shape;
extern struct pattern pattern;
extern bool highlight, new_file, end_visible;
extern char **names;
extern int name_count, name_now, shift;
extern const char *name;
extern struct shown *shown;
extern int shown_count;
extern size_t unread;
extern struct pattern *filters;	/* Lines that don't fit these are left out. */
extern size_t filter_count;

void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
int next_key(void);
bool ask(const char *question, char *buf, size_t size);
char mark_at(const struct line *l);
bool allowed(const char *what);
int target_row(void);
void changed(int letter);

void *grow(void *p, size_t *cap, size_t need, size_t size);

#endif
