/* SPDX-License-Identifier: 0BSD */
/*
 * The Burrows-Wheeler transform: all turns ("rotations") of a block in order.
 *
 * Ordering the ends ("suffixes") of a text takes the same time however often things
 * repeat in it, with the induced sorting of Nong, Zhang and Chan's paper, "Two Efficient
 * Algorithms for Linear Time Suffix Array Construction". For the turns to have the
 * same order as the ends, the text is turned first so that the smallest turn is at the
 * start, and if it's the same piece over and over, only one of these is looked at.
 */
#include <stdlib.h>
#include <string.h>

#include "own.h"

enum { NONE = -1 };

/* The text is bytes at first, and numbers when it's about the names of its pieces. */
struct text {
	const uint8_t *b;
	const int32_t *w;
};

static inline int32_t
at(const struct text *t, int32_t i)
{
	return t->b ? t->b[i] : t->w[i];
}

/* One bit for each place: does the end that starts here come before the next one? */
#define SMALL(i)	(small[(i) >> 3] >> ((i) & 7) & 1)
#define LEFTMOST(i)	((i) > 0 && SMALL(i) && !SMALL((i) - 1))

static void
buckets(const int32_t *count, int32_t *edge, int32_t kinds, bool ends)
{
	int32_t sum = 0;

	for (int32_t i = 0; i < kinds; i++) {
		if (!ends)
			edge[i] = sum;
		sum += count[i];
		if (ends)
			edge[i] = sum;
	}
}

static void
induce(const struct text *t, int32_t n, int32_t *sa, const uint8_t *small,
    const int32_t *count, int32_t *edge, int32_t kinds)
{
	int32_t j;

	buckets(count, edge, kinds, false);
	/* There's an end of no length after the last, which comes before all. */
	sa[edge[at(t, n - 1)]++] = n - 1;
	for (int32_t i = 0; i < n; i++)
		if ((j = sa[i]) > 0 && !SMALL(j - 1))
			sa[edge[at(t, j - 1)]++] = j - 1;
	buckets(count, edge, kinds, true);
	for (int32_t i = n - 1; i >= 0; i--)
		if ((j = sa[i]) > 0 && SMALL(j - 1))
			sa[--edge[at(t, j - 1)]] = j - 1;
}

/* sa gets the starts of all ends, in order. Returns false without memory. */
static bool
sort_ends(const struct text *t, int32_t n, int32_t kinds, int32_t *sa)
{
	int32_t *count, *edge, *names, *pieces, m = 0, name = 0, last = NONE, j;
	uint8_t *small;
	struct text inner = { NULL, NULL };
	bool ok = true;

	if (n == 1) {
		sa[0] = 0;
		return true;
	}
	count = calloc((size_t)kinds * 2, sizeof(*count));
	small = calloc(1, (size_t)n / 8 + 1);
	if (!count || !small) {
		free(count);
		free(small);
		return false;
	}
	edge = count + kinds;
	count[at(t, n - 1)]++;
	for (int32_t i = n - 2; i >= 0; i--) {
		int32_t a = at(t, i), b = at(t, i + 1);

		count[a]++;
		if (a < b || (a == b && SMALL(i + 1)))
			small[i >> 3] |= (uint8_t)(1 << (i & 7));
	}

	/* Put the pieces between low points in order. */
	for (int32_t i = 0; i < n; i++)
		sa[i] = NONE;
	buckets(count, edge, kinds, true);
	for (int32_t i = 1; i < n; i++)
		if (LEFTMOST(i))
			sa[--edge[at(t, i)]] = i;
	induce(t, n, sa, small, count, edge, kinds);

	/* Give them names: numbers that are equal for equal pieces. */
	for (int32_t i = 0; i < n; i++)
		if (LEFTMOST(sa[i]))
			sa[m++] = sa[i];
	names = sa + m;
	for (int32_t i = m; i < n; i++)
		sa[i] = NONE;
	for (int32_t i = 0; i < m; i++) {
		int32_t here = sa[i];
		bool differs = last == NONE;

		for (int32_t d = 0; !differs; d++) {
			if (here + d >= n || last + d >= n ||
			    at(t, here + d) != at(t, last + d) ||
			    SMALL(here + d) != SMALL(last + d))
				differs = true;
			else if (d && (LEFTMOST(here + d) || LEFTMOST(last + d))) {
				differs = !LEFTMOST(here + d) ||
				    !LEFTMOST(last + d);
				break;
			}
		}
		if (differs) {
			name++;
			last = here;
		}
		names[here / 2] = name - 1;
	}
	j = n - 1;
	for (int32_t i = n - 1; i >= m; i--)
		if (sa[i] >= 0)
			sa[j--] = sa[i];
	pieces = sa + n - m;

	if (name < m) {
		inner.w = pieces;
		ok = sort_ends(&inner, m, name, sa);
	} else
		for (int32_t i = 0; i < m; i++)
			sa[pieces[i]] = i;

	/* Now all others follow from these. */
	if (ok) {
		j = 0;
		for (int32_t i = 1; i < n; i++)
			if (LEFTMOST(i))
				pieces[j++] = i;
		for (int32_t i = 0; i < m; i++)
			sa[i] = pieces[sa[i]];
		for (int32_t i = m; i < n; i++)
			sa[i] = NONE;
		buckets(count, edge, kinds, true);
		for (int32_t i = m - 1; i >= 0; i--) {
			j = sa[i];
			sa[i] = NONE;
			sa[--edge[at(t, j)]] = j;
		}
		induce(t, n, sa, small, count, edge, kinds);
	}
	free(count);
	free(small);
	return ok;
}

/* Where the smallest turn starts */
static int
smallest_turn(const uint8_t *t, int n)
{
	int i = 0, j = 1, k = 0;

	while (i < n && j < n && k < n) {
		uint8_t a = t[i + k >= n ? i + k - n : i + k];
		uint8_t b = t[j + k >= n ? j + k - n : j + k];

		if (a == b) {
			k++;
			continue;
		}
		if (a > b)
			i += k + 1;
		else
			j += k + 1;
		if (i == j)
			j++;
		k = 0;
	}
	return i < j ? i : j;
}

/* The length of the piece that it's made of, over and over: n if there's no such. If
 * the smallest turn starts at 0, it ends where a smaller one or the same one begins. */
static int
piece_length(const uint8_t *t, int n)
{
	int i = 1, k = 0;

	/* k bytes before i are the same as those at the start, in steps of i - k. */
	for (; i < n; i++) {
		if (t[i] == t[k])
			k++;
		else
			k = 0;	/* It's bigger, or this wasn't the smallest turn. */
	}
	return n % (n - k) ? n : n - k;
}

int
sort_turns(const uint8_t *text, int n, uint8_t *last, int32_t *sa)
{
	uint8_t *turned = (uint8_t *)(sa + n);
	struct text t = { turned, NULL };
	int first = smallest_turn(text, n), piece, times, self = -1;

	memcpy(turned, text + first, (size_t)(n - first));
	memcpy(turned + n - first, text, (size_t)first);
	piece = piece_length(turned, n);
	times = n / piece;
	if (!sort_ends(&t, piece, 256, sa))
		return -1;
	/* The text starts here in the turned one. */
	first = (n - first) % piece;
	for (int i = 0; i < piece; i++) {
		if (sa[i] == first)
			self = i * times;
		for (int k = 0; k < times; k++)
			*last++ = turned[sa[i] ? sa[i] - 1 : piece - 1];
	}
	return self;
}
