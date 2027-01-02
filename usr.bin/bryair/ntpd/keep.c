/* SPDX-License-Identifier: 0BSD */
/* Keeps the clock right: which servers to ask, when, and what to do about the answers */
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include "ntpd.h"

#define WANTED		4	/* servers out of pools */
#define MOST_LINES	16	/* of servers in the settings */
#define TIMEOUT		(3 * SECOND)
#define BURST		4	/* questions when it matters, */
#define BETWEEN		2	/* and seconds between them */
#define SHORTEST	6	/* log2 of the seconds between questions otherwise */
#define LONGEST		10
#define CALM		12	/* good answers until it's less often */
#define MEMORY		24	/* answers that are remembered */
#define GONE		8	/* questions without an answer until it's another server */
#define STEP		0.128	/* More than this isn't made up for slowly, */
#define TOO_MUCH	1000	/* and more than this not at all, later on. */
#define MOST_RATE	500	/* parts per million. The kernel doesn't take more. */
#define MEASURE		300	/* seconds to find out how fast the clock is */
#define NEARBY		0.005	/* Good servers differ by this much. */

static struct line {
	char name[NI_MAXHOST];
	bool pool;
	int gone;		/* servers of it that stopped answering */
} lines[MOST_LINES];
static int line_count;

static struct server {
	struct sockaddr_storage addr;
	socklen_t size;
	int line;
	char name[NI_MAXHOST];
	double delays[MEMORY];
	int known;		/* of these */
	int missed;		/* in a row */
	int skip;		/* rounds, as it asked for less */
	bool fresh;
	struct sample last;
	struct opinion opinion;
} servers[MOST_SERVERS];
static int server_count;

static const struct settings *set;
static double rate;		/* parts per million that the clock has to go faster */
static double saved_rate;
static double jitter;
static int leap_now;
static int64_t written;

/* Lines that start with these are in settings for the other ntpd, and don't matter for
 * a computer that only asks. */
static const char *const no_matter[] = { "tos", "restrict", "leapfile", "tinker", "disable",
	"enable", "interface", "statsdir", "statistics", "filegen", "logconfig", NULL };

bool
read_config(const char *path)
{
	FILE *f = fopen(path, "re");
	char *text = NULL, *word, *rest_of_it;
	size_t size = 0;

	line_count = 0;
	if (!f) {
		note(LOG_ERR, "%s: %s", path, strerror(errno));
		return false;
	}
	for (int n = 1; getline(&text, &size, f) >= 0; n++) {
		bool known = false, key = false;

		text[strcspn(text, "#\n")] = '\0';
		rest_of_it = text;
		if (!(word = strtok_r(NULL, " \t", &rest_of_it)))
			continue;
		if (strcmp(word, "server") && strcmp(word, "pool")) {
			for (int i = 0; no_matter[i]; i++)
				known |= !strcmp(word, no_matter[i]);
			if (!known)
				note(LOG_WARNING, "%s:%d: %s isn't a setting here", path, n, word);
			continue;
		}
		known = *word == 'p';
		while ((word = strtok_r(NULL, " \t", &rest_of_it)) && *word == '-')
			;
		if (!word) {
			note(LOG_WARNING, "%s:%d: which server?", path, n);
			continue;
		}
		for (char *w; (w = strtok_r(NULL, " \t", &rest_of_it)); )
			key |= !strcmp(w, "key") || !strcmp(w, "autokey") || !strcmp(w, "nts");
		if (key || !strncmp(word, "127.127.", 8)) {
			note(LOG_WARNING, "%s:%d: %s is left out: %s", path, n, word, key ?
			    "keys don't work here" : "clocks on a cable don't work here");
			continue;
		}
		if (line_count == MOST_LINES || strlen(word) >= sizeof(lines->name)) {
			note(LOG_WARNING, "%s:%d: too much", path, n);
			continue;
		}
		strcpy(lines[line_count].name, word);
		lines[line_count].gone = 0;
		lines[line_count++].pool = known;
	}
	free(text);
	fclose(f);
	if (line_count == 0)
		note(LOG_ERR, "%s has no server to ask", path);
	return line_count > 0;
}

/* Puts others in place of servers that are gone. */
static void
find_servers(void)
{
	int pools = 0, from_pools = 0, n = 0;

	for (int i = 0; i < server_count; i++) {
		if (servers[i].missed < GONE)
			servers[n++] = servers[i];
		else
			lines[servers[i].line].gone++;
	}
	server_count = n;
	for (int i = 0; i < line_count; i++)
		pools += lines[i].pool;
	for (int i = 0; i < server_count; i++)
		from_pools += lines[servers[i].line].pool;
	for (int i = 0; i < line_count; i++) {
		struct sockaddr_storage to[MOST_SERVERS];
		socklen_t size[MOST_SERVERS];
		int want, found;

		if (lines[i].pool) {
			/* As many out of each of the pools that are left */
			want = from_pools >= WANTED ? 0 : (WANTED - from_pools + pools - 1) / pools;
			pools--;
		} else {
			want = 1;
			for (int j = 0; j < server_count; j++)
				if (servers[j].line == i)
					want = 0;
		}
		if (want == 0)
			continue;
		found = look_up(lines[i].name, set->family, to, size, MOST_SERVERS);
		for (int k = 0; k < found && want > 0 && server_count < MOST_SERVERS; k++) {
			struct server *s = &servers[server_count];
			bool there = false;
			int j = (k + lines[i].gone) % found;	/* not the same again */

			for (int l = 0; l < server_count; l++)
				there |= servers[l].size == size[j] &&
				    !memcmp(&servers[l].addr, &to[j], size[j]);
			if (there)
				continue;
			memset(s, 0, sizeof(*s));
			s->addr = to[j];
			s->size = size[j];
			s->line = i;
			if (getnameinfo((struct sockaddr *)&to[j], size[j], s->name,
			    sizeof(s->name), NULL, 0, NI_NUMERICHOST) != 0)
				strcpy(s->name, "?");
			server_count++;
			want--;
			from_pools += lines[i].pool;
		}
	}
}

/* Asks everybody once. Returns how many said something useful. */
static int
ask_all(bool burst)
{
	struct question q[MOST_SERVERS];
	struct server *who[MOST_SERVERS];
	int count = 0, good = 0;

	for (int i = 0; i < server_count; i++) {
		if (servers[i].skip > 0) {
			servers[i].skip--;
			continue;
		}
		who[count] = &servers[i];
		q[count].to = servers[i].addr;
		q[count].to_size = servers[i].size;
		write_question(&q[count++]);
	}
	ask(q, count, TIMEOUT);
	for (int i = 0; i < count; i++) {
		struct server *s = who[i];
		struct sample now;

		switch (read_answer(&q[i], &now)) {
		case ANSWER_GOOD:
			s->missed = 0;
			memmove(s->delays + 1, s->delays, (MEMORY - 1) * sizeof(*s->delays));
			s->delays[0] = now.delay;
			if (s->known < MEMORY)
				s->known++;
			/* Of a few that are close together, the fastest says the most. */
			if (!burst || !s->fresh || now.delay < s->last.delay)
				s->last = now;
			s->fresh = true;
			good++;
			break;
		case ANSWER_NEVER:
			note(LOG_NOTICE, "%s doesn't want to be asked", s->name);
			s->missed = GONE;
			break;
		case ANSWER_SLOWER:
			s->skip = 4;
			break;
		case ANSWER_USELESS:
		case ANSWER_NONE:
			/* There's no way to it at all, as with IPv6 in many places. */
			s->missed += q[i].failed ? GONE / 2 : 1;
			break;
		}
	}
	return good;
}

/* What all of them say together. Returns how many of them agree. */
static int
ask_for_time(int times, struct opinion *result)
{
	struct opinion o[MOST_SERVERS];
	int count = 0, all = 0, agree;

	for (int i = 0; i < server_count; i++)
		servers[i].fresh = false;
	for (int i = 0; i < times; i++) {
		if (i > 0 && !rest(BETWEEN))
			return 0;
		ask_all(times > 1);
	}
	for (int i = 0; i < server_count; i++) {
		struct server *s = &servers[i];
		double least = s->last.delay;

		s->opinion.good = false;
		all += s->known > 0;
		if (!s->fresh)
			continue;
		for (int j = 0; j < s->known; j++)
			least = fmin(least, s->delays[j]);
		s->opinion.offset = s->last.offset;
		s->opinion.most = s->last.delay / 2 + s->last.root + NEARBY;
		s->opinion.excess = (s->last.delay - least) / 2;
		s->opinion.leap = s->last.leap;
		o[count++] = s->opinion;
	}
	if (count == 0)
		return 0;
	agree = choose(o, count, result);
	for (int i = 0, n = 0; i < server_count; i++)
		if (servers[i].fresh)
			servers[i].opinion = o[n++];
	if (agree == 0)
		note(LOG_WARNING, "the %d servers that answered don't agree", count);
	/* If a few don't answer just now, the wrong ones may be the most. */
	return agree * 2 > all ? agree : 0;
}

static void
read_rate(void)
{
	FILE *f = fopen(set->rate_file, "re");
	double r;

	rate = saved_rate = NAN;
	if (f && fscanf(f, "%lf", &r) == 1 && fabs(r) <= MOST_RATE)
		rate = saved_rate = r;
	if (f)
		fclose(f);
}

/* Writes a file so that it's either the old one or the new one. */
static void
write_file(const char *path, const char *text)
{
	char new[1024];
	FILE *f;
	bool bad;

	if (!path || snprintf(new, sizeof(new), "%s.new", path) >= (int)sizeof(new))
		return;
	if (!(f = fopen(new, "we"))) {
		note(LOG_WARNING, "%s: %s", new, strerror(errno));
		return;
	}
	bad = fputs(text, f) < 0;
	bad |= fclose(f) != 0;
	if (bad || rename(new, path) != 0) {
		note(LOG_WARNING, "%s: %s", path, strerror(errno));
		unlink(new);
	}
}

static void
save_rate(void)
{
	char text[32];

	/* A disk isn't to be kept awake for nothing. */
	if (isnan(rate) || fabs(rate - saved_rate) < 0.01)
		return;
	snprintf(text, sizeof(text), "%.3f\n", rate);
	write_file(set->rate_file, text);
	saved_rate = rate;
	written = clock_steady();
}

static void
write_status(const struct opinion *o, double next)
{
	char text[4096], when[64], speed[64] = "being measured";
	time_t now = clock_real() / SECOND;
	size_t n;
	struct tm tm;

	if (!isnan(rate))
		snprintf(speed, sizeof(speed), "%.3f parts per million %s than without this",
		    fabs(rate), rate < 0 ? "slower" : "faster");
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S %Z", localtime_r(&now, &tm));
	n = snprintf(text, sizeof(text),
	    "Looked at:     %s, and again after %.0f seconds\n"
	    "Clock:         %.1f ms %s, which is being made up for\n"
	    "Can't be off:  by more than %.0f ms\n"
	    "Speed:         %s\n\n"
	    "  %-40s %8s %8s  %s\n",
	    when, next, fabs(o->offset) * 1e3, o->offset < 0 ? "ahead" : "behind",
	    (o->most + fabs(o->offset)) * 1e3, speed, "Server", "Says ms", "Takes ms", "Steps from a real clock");
	for (int i = 0; i < server_count && n < sizeof(text); i++) {
		const struct server *s = &servers[i];

		if (s->fresh)
			n += snprintf(text + n, sizeof(text) - n, "%c %-40s %+8.1f %8.1f  %d\n",
			    s->opinion.good ? '*' : 'x', s->name, s->last.offset * 1e3,
			    s->last.delay * 1e3, s->last.stratum);
		else
			n += snprintf(text + n, sizeof(text) - n, "- %-40s no answer\n", s->name);
	}
	write_file(set->status_file, text);
}

/* The difference to atomic time, out of the list of leap seconds: each line has the
 * seconds since 1900, and the difference from then on. */
static void
set_atomic(void)
{
	static int last;
	FILE *f = set->leap_file ? fopen(set->leap_file, "re") : NULL;
	long long now = clock_real() / SECOND + 2208988800LL, from;
	char text[256];
	int tai = 0, n;

	if (!f)
		return;
	while (fgets(text, sizeof(text), f))
		if (*text != '#' && sscanf(text, "%lld %d", &from, &n) == 2 && from <= now)
			tai = n;
	fclose(f);
	if (tai > 0 && tai != last && clock_atomic(tai))
		last = tai;
}

/* Leap seconds are at the end of a month. Servers say so for a whole month before, but the
 * kernel takes the end of the day. */
static int
leap_today(int leap)
{
	time_t now = clock_real() / SECOND, tomorrow = now + 86400;
	struct tm a, b;

	gmtime_r(&now, &a);
	gmtime_r(&tomorrow, &b);
	return a.tm_mon != b.tm_mon ? leap : 0;
}

/* The smallest change that fits what the servers say. If the network was slow for a
 * moment, the answer may be off by that much, so that part is no reason to do anything. */
static double
needed(const struct opinion *o)
{
	return copysign(fmax(0, fabs(o->offset) - o->excess), o->offset);
}

static bool
steer(double offset, int hold, const struct opinion *o)
{
	struct steering s = { .offset = offset, .rate = isnan(rate) ? 0 : rate, .hold = hold,
		.error = jitter, .most = o->most + fabs(offset), .leap = leap_today(o->leap) };

	if (s.leap != leap_now && s.leap)
		note(LOG_NOTICE, "the last minute of today has %d seconds, in UTC", 60 + s.leap);
	leap_now = s.leap;
	if (clock_steer(&s))
		return true;
	note(LOG_ERR, "can't set the clock: %s", strerror(errno));
	return false;
}

static bool
step(const struct opinion *o)
{
	struct opinion now = *o;
	int64_t by = llround(o->offset * 1e9);

	if (!clock_step(by)) {
		note(LOG_ERR, "can't set the clock: %s", strerror(errno));
		return false;
	}
	note(LOG_NOTICE, "set the clock %s by %.3f seconds", by < 0 ? "back" : "forward",
	    fabs(o->offset));
	for (int i = 0; i < server_count; i++)
		servers[i].last.offset -= o->offset;
	now.offset = 0;
	return steer(0, SHORTEST - 2, &now);
}

/* Asks until there's an answer, which may take until the network is there. */
static bool
first_time(struct opinion *o)
{
	double wait = 2;

	for (int tries = 1; ; tries++) {
		find_servers();
		if (ask_for_time(BURST, o) > 0)
			return true;
		if (set->once && tries == 3) {
			note(LOG_ERR, "no server says what time it is");
			return false;
		}
		if (!rest(wait))
			return false;
		wait = fmin(wait * 2, 64);
	}
}

/* Without knowing the clock, lets it go on its own for a while to see how fast it is. */
static bool
measure(struct opinion *o)
{
	int64_t start = clock_steady();
	double wait = MEASURE, all = 0, r;

	for (;;) {
		if (!rest(wait))
			return false;
		find_servers();
		if (ask_for_time(BURST, o) == 0) {
			wait = 64;
			continue;
		}
		all += needed(o);
		r = all / ((clock_steady() - start) / 1e9) * 1e6;
		if (fabs(r) <= MOST_RATE)
			break;
		/* No clock is that bad. Something else has set it. */
		note(LOG_NOTICE, "the clock went wrong by %.3f seconds", o->offset);
		if (!step(o))
			return false;
		start = clock_steady();
		all = 0;
		wait = MEASURE;
	}
	rate = r;
	note(LOG_INFO, "the clock is %.1f parts per million too %s", fabs(rate),
	    rate > 0 ? "slow" : "fast");
	save_rate();
	return steer(needed(o), SHORTEST - 2, o);
}

int
keep_time(const struct settings *settings)
{
	struct opinion o;
	int every = SHORTEST, calm = 0, misses = 0, far = 0;
	int64_t last;
	double wait, by;

	set = settings;
	jitter = 0.001;
	read_rate();
	if (!first_time(&o))
		return set->once;
	if (fabs(o.offset) > TOO_MUCH && !set->any_step) {
		note(LOG_ERR, "the clock is off by %.0f seconds. Set it with date(1), or use -g",
		    o.offset);
		return 1;
	}
	/* To see how fast the clock is, it has to start out right. */
	if (fabs(o.offset) > STEP || (isnan(rate) && !set->once)) {
		if (!step(&o))
			return 1;
		o.offset = 0;
	} else if (!steer(o.offset, SHORTEST - 2, &o))
		return 1;
	set_atomic();
	if (set->once)
		return 0;
	write_status(&o, isnan(rate) ? MEASURE : 1 << every);
	if (isnan(rate) && !measure(&o))
		return 0;
	last = clock_steady();
	wait = 1 << every;
	for (;;) {
		uint32_t any;
		double since, whole;
		int tries = 1;

		/* Not all computers at the same time */
		anything(&any, sizeof(any));
		if (!rest(wait * (0.95 + any / 42949672960.0)))
			break;
again:
		find_servers();
		if (ask_for_time(tries, &o) == 0) {
			/* Offline, most of the time. */
			misses++;
			wait = fmin(8 << (misses < 7 ? misses : 7), 1 << every);
			continue;
		}
		misses = 0;
		by = needed(&o);
		if (fabs(by) > STEP) {
			/* That's a lot, so look more closely. */
			if (tries == 1) {
				tries = BURST;
				goto again;
			}
			if (fabs(by) > TOO_MUCH) {
				/* Somebody set it, or it's a virtual machine that was
				 * stopped for a while. Wrong servers would be gone soon. */
				if (far++ == 0)
					note(LOG_WARNING, "the clock is off by %.0f seconds",
					    o.offset);
				if (!set->any_step || far < 4) {
					wait = 300;
					continue;
				}
			}
			if (!step(&o))
				return 1;
			o.offset = 0;
			far = calm = 0;
			every = SHORTEST;
			wait = 1 << every;
			last = clock_steady();
			write_status(&o, wait);
			continue;
		}
		far = 0;
		/* The offset is gone for the most part after this many seconds: "whole". If
		 * it's the speed that's wrong, it comes back, and so a part goes to that.
		 * After a long time offline that's different: then it has added up. */
		whole = 4 << every;
		since = (clock_steady() - last) / 1e9;
		last = clock_steady();
		rate += by * 1e6 * (since < whole ? since / (4 * whole * whole) : 1 / (4 * since));
		rate = fmax(-MOST_RATE, fmin(MOST_RATE, rate));
		if (!steer(by, every - 2, &o))
			return 1;
		/* When all is calm, it's enough to ask less often. */
		if (fabs(by) < fmax(0.004, 3 * jitter)) {
			if (++calm == CALM) {
				calm = 0;
				every += every < LONGEST;
			}
		} else {
			calm = 0;
			every -= every > SHORTEST;
		}
		jitter = sqrt((jitter * jitter * 7 + by * by) / 8);
		wait = 1 << every;
		set_atomic();
		write_status(&o, wait);
		if (clock_steady() - written > 3600 * SECOND)
			save_rate();
	}
	save_rate();
	return 0;
}
