/* SPDX-License-Identifier: 0BSD */
/* Questions and answers as in RFC 5905, and which of the answers to believe */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ntpd.h"

/* Where things are in a message */
#define STRATUM		1
#define ROOT_DELAY	4
#define ROOT_DISPERSION	8
#define REFERENCE_ID	12
#define ORIGINATE	24
#define RECEIVE		32
#define TRANSMIT	40

#define CLIENT		3	/* mode */
#define SERVER		4
#define VERSION		4

/* Messages have the seconds since 1900 in 32 bits, and start again in 2036. Nothing is
 * from before this program, so that settles which time is meant. */
#define SINCE_1900	2208988800LL
#define FIRST		1767225600LL	/* January 1, 2026 */
#define LAST		(FIRST + 100LL * 365 * 86400)

static uint32_t
get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

/* As nanoseconds since 1970 */
static int64_t
get_time(const uint8_t *p)
{
	uint32_t since_first = get32(p) - (uint32_t)(FIRST + SINCE_1900);

	return (FIRST + since_first) * SECOND + (int64_t)(((uint64_t)get32(p + 4) * SECOND) >> 32);
}

/* Seconds with 16 bits after the point */
static double
get_short(const uint8_t *p)
{
	return get32(p) / 65536.0;
}

/* The time in it is not the real one but a random number. The server sends that back. It
 * shows that the answer is to this question, and the server doesn't learn what this
 * computer's clock says. */
void
write_question(struct question *q)
{
	memset(q->out, 0, MESSAGE);
	q->out[0] = VERSION << 3 | CLIENT;
	anything(q->out + TRANSMIT, 8);
	q->failed = q->answered = false;
}

bool
is_answer(const struct question *q)
{
	return (q->in[0] & 7) == SERVER && !memcmp(q->in + ORIGINATE, q->out + TRANSMIT, 8);
}

enum answer
read_answer(const struct question *q, struct sample *s)
{
	static const uint8_t nothing[8];
	int version = q->in[0] >> 3 & 7, leap = q->in[0] >> 6;
	int64_t received, sent, came;

	if (!q->answered || !is_answer(q))
		return ANSWER_NONE;
	if (q->in[STRATUM] == 0) {
		const char *why = (const char *)q->in + REFERENCE_ID;

		return !memcmp(why, "RATE", 4) ? ANSWER_SLOWER :
		    !memcmp(why, "DENY", 4) || !memcmp(why, "RSTR", 4) ? ANSWER_NEVER :
		    ANSWER_USELESS;
	}
	/* A leap of 3 means that the server doesn't know the time itself. */
	if (version < 3 || version > VERSION || leap == 3 || q->in[STRATUM] > 15 ||
	    !memcmp(q->in + RECEIVE, nothing, 8) || !memcmp(q->in + TRANSMIT, nothing, 8))
		return ANSWER_USELESS;
	received = get_time(q->in + RECEIVE);
	sent = get_time(q->in + TRANSMIT);
	came = q->real + (q->got - q->sent);
	if (sent < received || sent / SECOND > LAST)
		return ANSWER_USELESS;
	s->delay = ((q->got - q->sent) - (sent - received)) / 1e9;
	/* Nobody is faster than that, and clocks aren't that precise. */
	if (s->delay < -0.001)
		return ANSWER_USELESS;
	s->delay = fmax(s->delay, 1e-6);
	s->offset = ((received - q->real) / 2 + (sent - came) / 2) / 1e9;
	s->root = get_short(q->in + ROOT_DELAY) / 2 + get_short(q->in + ROOT_DISPERSION);
	if (s->root > 1)
		return ANSWER_USELESS;
	s->leap = leap == 1 ? 1 : leap == 2 ? -1 : 0;
	s->stratum = q->in[STRATUM];
	return ANSWER_GOOD;
}

struct edge {
	double at;
	int step;
};

static int
by_place(const void *a, const void *b)
{
	const struct edge *x = a, *y = b;

	return x->at != y->at ? (x->at > y->at) - (x->at < y->at) : y->step - x->step;
}

/* Each server knows that the right time is within some range. The right one is where most
 * of these overlap: a server that's outside of that is wrong, whatever it says about
 * itself. Of the others, the better ones count for more. Returns how many those are, or 0
 * if that isn't more than half. */
int
choose(struct opinion *o, int count, struct opinion *result)
{
	struct edge e[2 * MOST_SERVERS];
	double from = 0, to = 0, all = 0;
	int depth = 0, most = 0, leaps = 0, good = 0;

	memset(result, 0, sizeof(*result));
	for (int i = 0; i < count; i++) {
		e[2 * i] = (struct edge){ o[i].offset - o[i].most, 1 };
		e[2 * i + 1] = (struct edge){ o[i].offset + o[i].most, -1 };
	}
	qsort(e, 2 * count, sizeof(*e), by_place);
	for (int i = 0; i < 2 * count; i++) {
		depth += e[i].step;
		if (e[i].step > 0 && depth > most) {
			most = depth;
			from = e[i].at;
			to = e[i + 1].at;	/* The last edge is never a start. */
		}
	}
	if (most * 2 <= count)
		return 0;
	for (int i = 0; i < count; i++) {
		double w;

		o[i].good = o[i].offset - o[i].most <= from && o[i].offset + o[i].most >= to;
		if (!o[i].good)
			continue;
		good++;
		w = 1 / pow(0.0005 + o[i].excess + o[i].most / 10, 2);
		all += w;
		result->offset += w * o[i].offset;
		result->excess += w * o[i].excess;
		result->most += w * o[i].most;
		leaps += o[i].leap;
	}
	result->offset /= all;
	result->excess /= all;
	result->most /= all;
	result->leap = leaps * 2 > good ? 1 : leaps * 2 < -good ? -1 : 0;
	result->good = true;
	return good;
}
