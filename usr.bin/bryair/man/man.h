/* SPDX-License-Identifier: 0BSD */
/* What the parts of man share. */
#ifndef MAN_H
#define MAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TELLS(f, a)	__attribute__((__format__(__printf__, f, a)))
#define COUNT(a)	(sizeof(a) / sizeof((a)[0]))

/* text.c: a string that grows */
struct buf {
	char *s;
	size_t n, room;
};

void add(struct buf *, const char *, size_t);
void adds(struct buf *, const char *);
void addc(struct buf *, int);
void add_rune(struct buf *, uint32_t);
void *grab(size_t, size_t);
char *copy(const char *, size_t);

/* text.c: what's after a backslash */
enum {
	E_NOTHING,	/* nothing to see */
	E_CHAR,		/* the character cp, or ascii instead */
	E_BLANK,	/* a blank where the line can't break */
	E_FONT,		/* n is the font, or -1 for the one before */
	E_GLUE,		/* the next line goes on without a blank */
	E_MOVE,		/* n blanks, or to the column n if from_left */
	E_LINE,		/* n times cp */
	E_ABOVE,	/* the next character goes in the same place */
	E_LAST,		/* only the last character of arg shows */
	E_END,		/* the line breaks after this word */
	E_LEFT_OUT	/* n: 1 stops output, 0 goes on */
};

struct esc {
	int kind, n;
	bool from_left;
	uint32_t cp;
	const char *ascii;
	const char *arg;
	size_t len;
};

enum { ROMAN, BOLD, ITALIC, BOTH };

const char *esc_read(const char *, struct esc *);
size_t rune(const char *, uint32_t *);
const char *in_ascii(uint32_t);
const char *name_of_string(const char *, size_t);
const char *name_of_library(const char *);
const char *name_of_standard(const char *);
int font_named(const char *, size_t);
extern bool only_ascii;
int columns(const char *);
bool ends_sentence(const char *);
bool letter_of(char);

/* roff.c: lines of a page, after strings, conditions and macros of the page's own */
enum { L_END, L_TEXT, L_MACRO, L_TABLE, L_EQUATION };

struct line {
	int kind;
	char *name;	/* of the macro */
	char *text;	/* what's after it, or the line, table or equation */
	int number;
};

struct roff;
struct roff *roff_open(char *, size_t, const char *, char *(*)(const char *, size_t *));
bool roff_line(struct roff *, struct line *);
void roff_close(struct roff *);
long roff_register(struct roff *, const char *);
void roff_set(struct roff *, const char *, long);
const char *roff_instead(struct roff *, const char *, size_t);
int roff_split(char *, char ***, bool **);
bool roff_knows(const char *);

/* Units of roff, per 24 of which there's a column and per 40 a line */
#define PER_COLUMN	24
#define PER_LINE	40
bool roff_length(const char *, int, char, long *);

/* paper.c and html.c: where it goes */
enum { LIST_TAG, LIST_HANG, LIST_OHANG, LIST_INSET, LIST_DIAG, LIST_ITEM, LIST_MARK,
    LIST_NUMBER, LIST_COLUMN };

/* What happens in a list */
enum { AT_START, AT_ITEM, AT_BODY, AT_CELL, AT_END };

struct list {
	struct list *up;
	int kind;
	int offset, width;	/* columns to the list, and from there to the bodies */
	int least;		/* blanks between a head and its body */
	bool compact;
	unsigned said;
	const char *mark;
	int *widths, columns;
	int items, cell, left;
	bool open;
};

enum { BLOCK_PLAIN, BLOCK_LITERAL, BLOCK_CENTRED, BLOCK_HANG, BLOCK_NAME };

struct cell {
	uint32_t cp;
	uint8_t font;
	const char *ascii;
};

struct out_to;
struct out {
	const struct out_to *to;
	struct roff *roff;
	struct buf buf;
	bool utf8, fragment, toc;
	int width, indent;
	char *css, *href_man, *href_include, *tag;

	bool glue;		/* no blank before the next word */
	bool keep;		/* lines don't break at blanks */
	bool enough;		/* nothing more is needed */
	bool fresh;		/* there's nothing below the heading yet */
	bool hyphens;		/* words may be broken after one */
	bool as_is;		/* lines break where the page's do */
	bool centred, to_right;
	bool sentence;		/* the next word gets two blanks */
	bool heading;		/* italic is bold too there */
	bool keep_soon;		/* keep, from the second word on */
	int counted;		/* lines to go for .ce and .rj */
	bool was_as_is;
	int font, font_before;
	char delims[2];		/* around equations in text */
	bool delims_off;

	/* paper.c */
	struct cell *line, *word;
	size_t line_n, line_room, word_n, word_room;
	size_t from;		/* where the line begins */
	int left, right, once, tocol, gap, tab;
	int tabs[32], tabs_n, tabs_again;
	bool above, hidden, ends;
	int lines;		/* so far */
	struct cell ***caught;	/* where lines go instead, for the cells of tables */
	size_t **caught_n;
	int catches;
};

/* tbl.c */
enum { CELL_LEFT, CELL_CENTRE, CELL_RIGHT, CELL_NUMBER, CELL_ACROSS, CELL_DOWN,
    CELL_LINE, CELL_DOUBLE };

struct tcell {
	int kind;
	int font;
	int bar;		/* lines to the right of it */
	bool ignore;		/* doesn't count for the width */
	bool inside;		/* a line that doesn't meet others */
	bool of_data;		/* one that only goes as far as the next bar */
	bool block;		/* may take several lines */
	char *text;
};

struct trow {
	struct tcell *cell;
	int rule;		/* a line, 1, or two, 2, across everything instead */
	int bar;		/* to the left */
};

struct table {
	struct trow *row;
	int rows, columns;
	int *width, *gap;
	bool *same, *rest;	/* columns as wide as each other, or taking what's left */
	int frame;		/* 1 or 2 lines around it */
	bool thin;		/* but its sides have only one */
	bool centred, every;	/* lines around every cell */
	char point;
};

struct out_to {
	void (*start)(struct out *, const char *, const char *);
	void (*finish)(struct out *, const char *, const char *, const char *);
	/* level 1 or 2, and if it starts or ends */
	void (*heading)(struct out *, int, bool);
	void (*words)(struct out *, const char *);
	void (*newline)(struct out *);
	/* newline, if there is something */
	bool (*line)(struct out *);
	void (*space)(struct out *, int);
	/* what this is: a macro's name, and where it leads, or NULL for the end */
	void (*span)(struct out *, const char *, const char *);
	/* columns further in, or back again */
	void (*block)(struct out *, int, int, bool);
	void (*list)(struct out *, struct list *, int);
	void (*table)(struct out *, struct table *);
};
extern const struct out_to paper, html;

/* text.c */
void out_font(struct out *, int);
void out_words(struct out *, const char *);
char *with_equations(struct out *, const char *);
void out_line(struct out *, char *);
/* without fonts and such */
void as_plain(struct out *, const char *, struct buf *);
bool out_request(struct out *, const char *, char *);

/* keys.c */
struct keys;
void keys_begin(struct out *, struct keys *);
void keys_end(struct out *);

/* tables and equations */
void table(struct out *, char *);
void equation(struct out *, char *, struct buf *);
void equations_end(void);

/* mdoc.c and man7.c: a page in each of the languages */
struct about {
	char *title, *section, *arch, *date, *os, *volume;
	char *os_default;
};
const char *about_volume(const char *);
void complain(int, const char *, ...) TELLS(2, 3);
void mdoc(struct out *, struct roff *, struct line *, struct about *);
void man7(struct out *, struct roff *, struct line *, struct about *);
#endif
