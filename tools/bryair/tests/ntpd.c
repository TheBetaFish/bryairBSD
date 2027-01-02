/* SPDX-License-Identifier: 0BSD */
/* Lets ntpd keep a clock that's made up, with servers and a network that are too, so that
 * days go by in a moment. ntpd.sh builds this, on Linux too. */
#include "../../../usr.bin/bryair/ntpd/message.c"
#include "../../../usr.bin/bryair/ntpd/keep.c"
#include <assert.h>
#include <arpa/inet.h>
#include <stdarg.h>

static struct world {
	const char *name;
	double days;
	double at;		/* the right time at the start, or 0 for some day */
	double wrong;		/* seconds that the clock is off then */
	double ppm;		/* how fast it is */
	double wander;		/* and how much that changes in a day */
	const char *rate;	/* in the file */
	double way, noise;	/* seconds through the network */
	double busy;		/* one way, for some hours of the day */
	double off_from, off_to;	/* hours without a network */
	double stop_at, stop;	/* hour, and seconds that a virtual machine stands still */
	int liars, silent, deny, slower, no_idea, strangers;
	double lie;
	int servers;
	int leap;
	bool no_g;
	double settle, good;	/* after so many hours it's right, but for so many seconds */
	double most_after;	/* never off by more than that after the first time */
	int result;
	bool fails;		/* and isn't set at all */
} w;

static double right, t0, steady, phase, hz, mean_error, worst, worst_after;
static int hold, atomic_diff, steps, asked, leap_set, leapt;
static bool was_right, loud;
static long samples;
static unsigned long long seed = 1;
/* The clock, apart from the right time, so that there's enough precision */
static double diff;

static double
chance(void)
{
	seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
	return (seed >> 11) / 9007199254740992.0;
}

void
anything(void *to, size_t size)
{
	for (size_t i = 0; i < size; i++)
		((uint8_t *)to)[i] = chance() * 256;
}

static void
go(double seconds)
{
	while (seconds > 0) {
		double d = fmin(seconds, 1), h = (right - t0) / 3600;
		double p = w.ppm + w.wander * sin(h / 24 * 2 * M_PI);
		double part = phase * d / (16 << hold);

		if (w.stop && h * 3600 >= w.stop_at * 3600) {
			right += w.stop;
			diff -= w.stop;
			w.stop = 0;
			was_right = false;
		}
		phase -= part;
		diff += d * (p + hz) * 1e-6 + part;
		right += d;
		steady += d * (1 + p * 1e-6);
		if (leap_set && floor((right + diff) / 86400) > floor((right + diff - d) / 86400)) {
			diff -= leap_set;
			leapt++;
			leap_set = 0;
		}
		/* The right time has that second too. */
		if (w.leap && floor(right / 86400) > floor((right - d) / 86400)) {
			right -= w.leap;
			t0 -= w.leap;
			diff += w.leap;
			w.leap = 0;
		}
		if (fabs(diff) < 0.02)
			was_right = true;
		if (was_right && steps)
			worst_after = fmax(worst_after, fabs(diff));
		if ((right - t0) / 3600 > w.settle) {
			worst = fmax(worst, fabs(diff));
			mean_error += fabs(diff);
			samples++;
		}
		seconds -= d;
	}
}

int64_t
clock_real(void)
{
	return llround(right) * SECOND + llround((right - llround(right) + diff) * 1e9);
}

int64_t
clock_steady(void)
{
	return llround(steady * 1e9);
}

bool
clock_step(int64_t by)
{
	diff += by / 1e9;
	steps++;
	return true;
}

bool
clock_steer(const struct steering *s)
{
	assert(fabs(s->rate) <= 500 && s->hold >= 0 && s->hold <= 10 && isfinite(s->offset));
	assert(s->error >= 0 && s->most >= 0);
	phase = s->offset;
	hz = s->rate;
	hold = s->hold;
	leap_set = s->leap;
	return true;
}

bool
clock_atomic(int seconds)
{
	atomic_diff = seconds;
	return true;
}

bool
rest(double seconds)
{
	assert(seconds >= 0);
	go(seconds);
	return (right - t0) / 86400 < w.days;
}

static void
put_time(uint8_t *p, double whole, double part)
{
	uint32_t s, f;

	whole += floor(part);
	part -= floor(part);
	s = (uint32_t)(long long)(whole + 2208988800.0);
	f = part * 4294967296.0;
	for (int i = 0; i < 4; i++) {
		p[i] = s >> (24 - 8 * i);
		p[4 + i] = f >> (24 - 8 * i);
	}
}

static bool
offline(void)
{
	double h = (right - t0) / 3600;

	return h >= w.off_from && h < w.off_to;
}

void
ask(struct question *q, int count, int64_t wait)
{
	double h = fmod((right - t0) / 3600, 24), longest = 0;

	asked++;
	for (int i = 0; i < count; i++) {
		int n = ntohl(((struct sockaddr_in *)&q[i].to)->sin_addr.s_addr) & 255;
		double there = w.way * (1 + n / 10.0) - w.noise * log(1 - chance()), back =
		    w.way * (1 + n / 10.0) - w.noise * log(1 - chance()), in, whole = floor(right);

		if (w.busy && h > 8 && h < 12 && chance() < 0.9)
			there += w.busy * chance();
		q[i].real = clock_real();
		q[i].sent = clock_steady();
		q[i].answered = false;
		if (offline()) {
			q[i].failed = true;
			continue;
		}
		if (there + back > wait / 1e9 || chance() < 0.02 || n <= w.silent) {
			longest = wait / 1e9;
			continue;
		}
		q[i].got = q[i].sent + llround((there + back + 0.0001) * 1e9);
		longest = fmax(longest, there + back);
		memset(q[i].in, 0, MESSAGE);
		q[i].in[0] = 4 << 3 | 4 | (n <= w.no_idea ? 3 : w.leap && right > t0 ? 1 : 0) << 6;
		q[i].in[1] = 2;
		q[i].in[6] = 1;		/* 4 ms */
		q[i].in[10] = 1;
		memcpy(q[i].in + 24, q[i].out + 40, 8);
		in = right - whole + there + (n <= w.liars ? w.lie : 0);
		put_time(q[i].in + 32, whole, in);
		put_time(q[i].in + 40, whole, in + 0.0001);
		if (n <= w.deny || n <= w.slower) {
			q[i].in[1] = 0;
			memcpy(q[i].in + 12, n <= w.deny ? "DENY" : "RATE", 4);
		}
		/* system.c would not even let that through. */
		if (n <= w.strangers)
			q[i].in[24] ^= 1;
		q[i].answered = true;
	}
	go(longest);
}

int
look_up(const char *name, int family, struct sockaddr_storage *to, socklen_t *size, int most)
{
	int n = w.servers ? w.servers : 4;

	if (offline())
		return 0;
	for (int i = 0; i < n && i < most; i++) {
		struct sockaddr_in *a = (struct sockaddr_in *)&to[i];

		memset(&to[i], 0, sizeof(*to));
		a->sin_family = AF_INET;
		a->sin_addr.s_addr = htonl(10 << 24 | (*name - '0') << 8 |
		    (i + 1 + (*name - '1') * 2));
		size[i] = sizeof(*a);
	}
	return n;
}

void
note(int level, const char *fmt, ...)
{
	va_list ap;

	if (!loud)
		return;
	printf("  %8.0f s: ", right - t0);
	va_start(ap, fmt);
	vprintf(fmt, ap);
	va_end(ap);
	printf("\n");
}

/* Whatever comes in, nothing but a sound answer gets through. */
static void
garbage(void)
{
	long good = 0;

	for (long i = 0; i < 3000000; i++) {
		struct question q = { .real = 1800000000 * SECOND, .sent = 5, .got = 30000000 };
		struct sample s;
		struct opinion o[MOST_SERVERS], all;
		int n = 1 + i % MOST_SERVERS;

		write_question(&q);
		anything(q.in, MESSAGE);
		if (i % 4) {
			q.in[0] = (q.in[0] & 0xf8) | 4;
			memcpy(q.in + 24, q.out + 40, 8);
			if (i % 4 > 1)
				memcpy(q.in + 40, q.in + 32, 6);
			if (i % 4 > 2)
				memset(q.in + 4, 0, 8);
		}
		q.answered = true;
		if (read_answer(&q, &s) == ANSWER_GOOD) {
			good++;
			assert(is_answer(&q) && isfinite(s.offset) && s.delay > 0 && s.root >= 0);
			assert(s.stratum > 0 && s.stratum < 16);
		}
		if (i % 64)
			continue;
		for (int j = 0; j < n; j++)
			o[j] = (struct opinion){ .offset = (chance() - 0.5) * pow(10, chance() * 9 - 3),
				.most = chance(), .excess = chance() };
		if (choose(o, n, &all)) {
			int in = 0;

			for (int j = 0; j < n; j++)
				in += fabs(o[j].offset - all.offset) <= o[j].most + all.most + 1;
			assert(in * 2 > n && isfinite(all.offset));
		}
	}
	assert(good > 1000);
	printf("ok  garbage: %ld of 3000000 would have been fine\n", good);
}

static const struct world worlds[] = {
	{ "first start, clock 3 hours off", .days = 5, .wrong = -10800, .ppm = -47 },
	{ "first start, clock right", .days = 2, .wrong = 0.01, .ppm = 12 },
	{ "first start, a bad clock", .days = 3, .wrong = 40, .ppm = 380, .good = 0.02 },
	{ "known clock", .days = 5, .wrong = -2, .ppm = 31, .rate = "-31.0\n", .settle = 1 },
	{ "file is wrong", .days = 4, .wrong = -2, .ppm = 31, .rate = "40\n", .settle = 9 },
	{ "file is broken", .days = 2, .wrong = -2, .ppm = 31, .rate = "nonsense\n" },
	{ "warm days and cold nights", .days = 6, .wrong = 1, .ppm = 20, .wander = 3, .good = 0.02 },
	{ "bad network", .days = 6, .wrong = 1, .ppm = 20, .way = 0.15, .noise = 0.03, .good = 0.04 },
	{ "somebody uploads all morning", .days = 6, .wrong = 1, .ppm = 20, .busy = 1.5, .good = 0.03 },
	{ "one server lies", .days = 4, .wrong = 1, .ppm = 20, .liars = 1, .lie = 30 },
	{ "one server is a bit off", .days = 4, .wrong = 1, .ppm = 20, .liars = 1, .lie = 0.1,
	    .good = 0.02 },
	{ "three of four lie", .days = 2, .wrong = 1, .ppm = 20, .liars = 3, .lie = 30, .good = 32 },
	{ "two of four lie", .days = 1, .wrong = 1, .ppm = 20, .liars = 2, .lie = 30, .good = 3,
	    .fails = true },
	{ "one is silent, one says no", .days = 4, .wrong = 1, .ppm = 20, .silent = 1, .deny = 2 },
	{ "one says not so often", .days = 4, .wrong = 1, .ppm = 20, .slower = 1 },
	{ "one doesn't know", .days = 4, .wrong = 1, .ppm = 20, .no_idea = 1 },
	{ "answers from strangers", .days = 4, .wrong = 1, .ppm = 20, .strangers = 2 },
	{ "only strangers", .days = 1, .wrong = 1, .ppm = 20, .strangers = 9, .good = 3, .fails = true },
	{ "only one server", .days = 4, .wrong = 1, .ppm = 20, .servers = 1 },
	{ "offline for the first 5 hours", .days = 4, .wrong = 300, .ppm = 20, .off_to = 5,
	    .settle = 10 },
	{ "offline for 30 hours", .days = 5, .wrong = 1, .ppm = 20, .off_from = 20, .off_to = 50,
	    .wander = 1, .good = 0.1 },
	{ "stood still for 5 hours", .days = 4, .wrong = 1, .ppm = 20, .stop_at = 30, .stop = 18000,
	    .settle = 40 },
	{ "stood still for 1 minute", .days = 4, .wrong = 1, .ppm = 20, .stop_at = 30, .stop = 60,
	    .settle = 40 },
	{ "stood still while measuring", .days = 4, .wrong = 1, .ppm = 20, .stop_at = 0.05, .stop = 9 },
	{ "1970, without -g", .days = 1, .wrong = -1.8e9, .ppm = 20, .no_g = true, .result = 1,
	    .good = 2e9, .fails = true },
	{ "1970, with -g", .days = 3, .wrong = -1.8e9, .ppm = 20 },
	{ "2036, when the count starts again", .days = 3, .at = 2085978496 - 40000, .wrong = 5,
	    .ppm = 20 },
	{ "after 2036", .days = 2, .at = 2.3e9, .wrong = -6e8, .ppm = 20 },
	{ "a leap second", .days = 3, .at = 1861833600 + 43200.0 /* 2028-12-31 */, .wrong = 5,
	    .ppm = 20, .leap = 1 },
};

int
main(int argc, char *argv[])
{
	struct settings settings = { .config = "ntp.conf", .rate_file = "drift",
		.status_file = "status", .leap_file = argv[1] };
	int failed = 0;

	loud = argc > 2;
	setenv("TZ", "UTC", 1);
	for (size_t i = 0; i < sizeof(worlds) / sizeof(*worlds); i++) {
		FILE *f;
		int result;
		bool ok;

		w = worlds[i];
		if (argc > 2 && !strstr(w.name, argv[2]))
			continue;
		if (!w.way) w.way = 0.012;
		if (!w.noise) w.noise = 0.002;
		if (!w.good) w.good = 0.008;
		if (!w.settle) w.settle = 3;
		right = t0 = w.at ? w.at : 1800000000;
		diff = w.wrong;
		steady = 50;
		phase = hz = hold = steps = asked = leap_set = leapt = samples = 0;
		mean_error = worst = worst_after = 0;
		was_right = false;
		server_count = 0;
		leap_now = 0;
		written = 0;
		f = fopen("ntp.conf", "w");
		fputs(w.servers ? "server 1.test iburst\nrestrict default\n" :
		    "# x\npool 1.test iburst # y\npool -4 2.test\n", f);
		fclose(f);
		remove("drift");
		remove("status");
		if (w.rate) {
			f = fopen("drift", "w");
			fputs(w.rate, f);
			fclose(f);
		}
		assert(read_config("ntp.conf"));
		settings.any_step = !w.no_g;
		result = keep_time(&settings);
		ok = result == w.result && worst <= w.good && (steps == 0) == w.fails &&
		    atomic_diff == (w.fails ? atomic_diff : 37) && (!worlds[i].leap || leapt == 1);
		failed += !ok;
		printf("%s %s: off by %.1f ms, at most %.1f, set %d times, %.1f ppm, asked every "
		    "%.0f s\n", ok ? "ok " : "BAD", w.name, samples ? mean_error / samples * 1e3 : 0,
		    worst * 1e3, steps, isnan(rate) ? 0 : rate, (right - t0) / (asked ? asked : 1));
	}
	if (argc < 3)
		garbage();
	return failed != 0;
}
