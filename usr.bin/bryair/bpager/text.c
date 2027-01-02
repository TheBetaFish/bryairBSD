/* SPDX-License-Identifier: 0BSD */
/*
 * The file, cut into lines. Of a file, only a part is in memory, whatever its size.
 * What comes through a pipe can't be read again, so all of it is kept. Of the lines,
 * only the place of every 64th is kept, unless some of them are left out.
 */
#include <err.h>
#include <errno.h>
#include <unistd.h>

#include "pager.h"

#define STEP	64
#define PIECE	65536		/* Longer lines are cut into pieces of this. */
#define BLOCK	(4 * PIECE)
#define BEHIND	PIECE

struct place {
	uint64_t at, number;
};

struct text text = { .fd = -1, .log = -1 };

static char *data;		/* All of it, or a part of a file. */
static size_t data_len, data_cap;
static uint64_t data_at;
static bool data_end;		/* There was nothing after it. */

static struct place *places;
static size_t place_count, place_room;
static bool listing;		/* A place for every line, as some are left out. */
static uint64_t scanned, number;
static bool last_blank, partial, partial_added, blank_before;

static struct {			/* The last one that was looked for. */
	size_t i;
	struct place p;
} here;

void *
grow(void *p, size_t *cap, size_t need, size_t size)
{
	if (need <= *cap)
		return p;
	*cap = need + need / 2 + 16;
	if (!(p = reallocarray(p, *cap, size))) {
		term_close();
		err(1, NULL);
	}
	return p;
}

/* What's at a place: at least as much as wanted, or all there is. */
const char *
text_bytes(uint64_t at, size_t want, size_t *n)
{
	if (text.is_file && (at < data_at || (at + want > data_at + data_len &&
	    !(data_end && at <= data_at + data_len)))) {
		ssize_t k;

		data_at = at > BEHIND ? at - BEHIND : 0;
		want += BLOCK;
		data = grow(data, &data_cap, want, 1);
		for (data_len = 0; data_len < want; data_len += (size_t)k) {
			k = pread(text.fd, data + data_len, want - data_len,
			    (off_t)(data_at + data_len));
			if (k < 0 && errno == EINTR)
				k = 0;
			else if (k <= 0) {
				if (k < 0)
					text.error = errno;
				break;
			}
		}
		data_end = data_len < want;
	}
	if (at >= data_at + data_len) {
		*n = 0;
		return "";
	}
	*n = (size_t)(data_at + data_len - at);
	return data + (at - data_at);
}

/* How long the line there is. Returns false if its end hasn't been seen. */
static bool
piece(uint64_t at, size_t *len, bool *cut)
{
	size_t n;
	const char *p = text_bytes(at, 1, &n), *nl;

	*cut = false;
	nl = memchr(p, '\n', n < PIECE ? n : PIECE);
	if (!nl && n <= PIECE) {
		p = text_bytes(at, PIECE + 1, &n);
		nl = memchr(p, '\n', n < PIECE ? n : PIECE);
	}
	if (nl)
		*len = (size_t)(nl - p);
	else if (n > PIECE) {
		*cut = true;
		*len = PIECE;
		while (*len > PIECE - 4 && (p[*len] & 0xc0) == 0x80)
			(*len)--;
	} else {
		*len = n;
		return false;
	}
	return true;
}

/* Returns whether it's one of those to be seen. */
static bool
add(uint64_t at, size_t len)
{
	bool blank = !len;

	if (listing) {
		size_t n;
		const char *p;

		blank_before = last_blank;
		last_blank = blank;
		if (opt.squeeze && blank && blank_before)
			return false;
		if (filter_count) {
			p = text_bytes(at, len, &n);
			p = look_plain(p, len, &n);
			for (size_t i = 0; i < filter_count; i++)
				if (!pattern_fits(&filters[i], p, n))
					return false;
		}
	}
	if (listing || text.count % STEP == 0) {
		places = grow(places, &place_room, place_count + 1, sizeof(*places));
		places[place_count++] = (struct place){ at, number };
	}
	text.count++;
	return true;
}

static void
cut_up(void)
{
	size_t len;
	bool cut;

	if (partial) {
		/* There may be more of it now. */
		partial = false;
		if (partial_added) {
			text.count--;
			if (listing || text.count % STEP == 0)
				place_count--;
			here.i = SIZE_MAX;
		}
		last_blank = blank_before;
	}
	for (uint64_t end = scanned + BLOCK; scanned < end;) {
		if (!piece(scanned, &len, &cut))
			break;
		(void)add(scanned, len);
		scanned += len + !cut;
		number += !cut;
	}
	text.last = number - 1;
	text.size = data_at + data_len > text.size ? data_at + data_len : text.size;
}

bool
text_more(void)
{
	size_t n;
	bool cut;
	uint64_t was = scanned;

	if (text.is_file) {
		if (text.at_end)	/* Somebody wants to know if it has grown. */
			data_end = false;
		text.at_end = false;
		if (!partial)
			(void)text_bytes(scanned, 1, &n);
		else
			data_len = 0;
		cut_up();
		if (scanned > was && (!data_end || scanned < data_at + data_len))
			return true;
	} else if (!text.at_end) {
		ssize_t k;

		data = grow(data, &data_cap, data_len + BLOCK, 1);
		while ((k = read(text.fd, data + data_len, BLOCK)) < 0 &&
		    errno == EINTR)
			;
		if (k > 0) {
			if (text.log >= 0 && write(text.log, data + data_len,
			    (size_t)k) != k) {
				say("the log: %s", strerror(errno));
				(void)close(text.log);
				text.log = -1;
			}
			data_len += (size_t)k;
			do {
				was = scanned;
				cut_up();
			} while (scanned > was);
			return true;
		}
		if (k < 0)
			text.error = errno;
	}
	/* What's left is a line without an end. */
	text.at_end = true;
	if (!partial && !piece(scanned, &n, &cut) && n) {
		partial = true;
		partial_added = add(scanned, n);
		text.last = number;
	}
	return false;
}

struct line
text_line(size_t i)
{
	struct line l = { 0 };
	size_t n;
	bool cut;

	if (i >= text.count)
		return l;
	if (listing)
		here.p = places[i];
	else {
		if (here.i > i || i - here.i > i % STEP) {
			here.i = i - i % STEP;
			here.p = places[i / STEP];
		}
		for (; here.i < i; here.i++) {
			(void)piece(here.p.at, &n, &cut);
			here.p.at += n + !cut;
			here.p.number += !cut;
		}
	}
	l.at = here.p.at;
	l.number = here.p.number;
	if (l.at)
		l.more = *text_bytes(l.at - 1, 1, &n) != '\n' && n;
	(void)piece(l.at, &l.len, &cut);
	return l;
}

static size_t
find(uint64_t v, bool by_number)
{
	size_t a = 0, b = place_count;
	size_t step = listing ? 1 : STEP;

	/* The last place at or before it, and then line by line. */
	while (b - a > 1) {
		size_t m = a + (b - a) / 2;

		if ((by_number ? places[m].number : places[m].at) <= v)
			a = m;
		else
			b = m;
	}
	for (a *= step; a + 1 < text.count; a++) {
		struct line l = text_line(a + 1);

		if ((by_number ? l.number : l.at) > v)
			break;
	}
	/* The first piece of it, if it's cut. */
	while (by_number && a && text_line(a).more && text_line(a - 1).number ==
	    text_line(a).number)
		a--;
	return a;
}

size_t
text_find(uint64_t at)
{
	return find(at, false);
}

size_t
text_number(uint64_t n)
{
	return find(n, true);
}

void
text_again(void)
{
	listing = opt.squeeze || filter_count;
	text.count = place_count = 0;
	text.last = 0;
	here.i = SIZE_MAX;
	scanned = 0;
	number = 1;
	last_blank = partial = blank_before = false;
	if (text.is_file)
		text.at_end = data_end = false;
	else {
		uint64_t was;

		do {
			was = scanned;
			cut_up();
		} while (scanned > was);
		if (text.at_end)
			(void)text_more();
	}
}

/* Some of it may have been read already. */
void
text_open(int fd, bool is_file, const char *first, size_t n)
{
	text.fd = fd;
	text.is_file = is_file;
	text.at_end = false;
	text.size = 0;
	text.error = 0;
	data_at = 0;
	data_len = 0;
	data_end = false;
	if (n) {
		data = grow(data, &data_cap, n, 1);
		memcpy(data, first, n);
		data_len = n;
		if (text.log >= 0 && write(text.log, first, n) != (ssize_t)n)
			say("the log: %s", strerror(errno));
	}
	text_again();
}

void
text_close(void)
{
	if (text.fd > STDIN_FILENO)
		(void)close(text.fd);
	text.fd = -1;
	if (data_cap > 64 * BLOCK) {
		free(data);
		data = NULL;
		data_cap = 0;
	}
}
