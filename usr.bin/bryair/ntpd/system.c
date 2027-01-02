/* SPDX-License-Identifier: 0BSD */
/* The clock of the kernel, and the network */
#include <sys/param.h>
#include <sys/timex.h>
#include <errno.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ntpd.h"

static int64_t
now(clockid_t which)
{
	struct timespec t;

	clock_gettime(which, &t);
	return t.tv_sec * SECOND + t.tv_nsec;
}

int64_t
clock_real(void)
{
	return now(CLOCK_REALTIME);
}

int64_t
clock_steady(void)
{
	return now(CLOCK_MONOTONIC);
}

bool
clock_step(int64_t by)
{
	int64_t to = now(CLOCK_REALTIME) + by;
	struct timespec t = { .tv_sec = to / SECOND, .tv_nsec = to % SECOND };

	return clock_settime(CLOCK_REALTIME, &t) == 0;
}

/* The kernel takes care of the offset a bit at a time: 1/2^(4 + hold) of what's left in
 * each second. It could find the rate too, but not if the computer was offline for
 * long, so that's done here, and STA_FREQHOLD tells it. */
bool
clock_steer(const struct steering *s)
{
	struct timex t = {
		.modes = MOD_OFFSET | MOD_FREQUENCY | MOD_MAXERROR | MOD_ESTERROR |
		    MOD_STATUS | MOD_TIMECONST | MOD_NANO,
		.offset = lround(s->offset * 1e9),
		.freq = lround(s->rate * 65536),
		.maxerror = lround(s->most * 1e6),
		.esterror = lround(s->error * 1e6),
		.constant = s->hold,
		.status = STA_PLL | STA_FREQHOLD |
		    (s->leap > 0 ? STA_INS : s->leap < 0 ? STA_DEL : 0),
	};

	return ntp_adjtime(&t) >= 0;
}

/* How far International Atomic Time is ahead, for CLOCK_TAI */
bool
clock_atomic(int seconds)
{
	struct timex t = { .modes = MOD_TAI, .constant = seconds };

	return ntp_adjtime(&t) >= 0;
}

/* Every question has a socket of its own. So its port is one that nobody can guess, and
 * it doesn't matter if the computer has another address since the last one. */
void
ask(struct question *q, int count, int64_t wait)
{
	struct pollfd p[MOST_SERVERS];
	int64_t end;
	int left = 0;

	for (int i = 0; i < count; i++) {
		q[i].answered = false;
		p[i] = (struct pollfd){ .events = POLLIN };
		p[i].fd = socket(q[i].to.ss_family, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
		if (p[i].fd >= 0 &&
		    connect(p[i].fd, (struct sockaddr *)&q[i].to, q[i].to_size) == 0) {
			q[i].real = clock_real();
			q[i].sent = clock_steady();
			if (send(p[i].fd, q[i].out, MESSAGE, 0) == MESSAGE) {
				left++;
				continue;
			}
		}
		q[i].failed = true;
		if (p[i].fd >= 0)
			close(p[i].fd);
		p[i].fd = -1;
	}
	end = clock_steady() + wait;
	while (left > 0) {
		int64_t rest_of_it = end - clock_steady();

		if (rest_of_it <= 0 || (poll(p, count, rest_of_it / 1000000 + 1) < 0 &&
		    errno != EINTR))
			break;
		for (int i = 0; i < count; i++) {
			uint8_t in[MESSAGE];
			ssize_t n;

			if (p[i].fd < 0 || !p[i].revents)
				continue;
			n = recv(p[i].fd, in, sizeof(in), 0);
			if (n < 0 && (errno == EAGAIN || errno == EINTR))
				continue;
			if (n == MESSAGE) {
				q[i].got = clock_steady();
				memcpy(q[i].in, in, MESSAGE);
				/* Somebody else may have guessed the port. */
				if (!is_answer(&q[i]))
					continue;
				q[i].answered = true;
			}
			close(p[i].fd);
			p[i].fd = -1;
			left--;
		}
	}
	for (int i = 0; i < count; i++)
		if (p[i].fd >= 0)
			close(p[i].fd);
}

int
look_up(const char *name, int family, struct sockaddr_storage *to, socklen_t *size, int most)
{
	struct addrinfo hints = { .ai_family = family, .ai_socktype = SOCK_DGRAM,
		.ai_flags = AI_ADDRCONFIG }, *all, *a;
	int n = 0;

	if (getaddrinfo(name, "123", &hints, &all) != 0)
		return 0;
	for (a = all; a && n < most; a = a->ai_next) {
		if (a->ai_addrlen > sizeof(*to))
			continue;
		memset(&to[n], 0, sizeof(*to));
		memcpy(&to[n], a->ai_addr, a->ai_addrlen);
		size[n++] = a->ai_addrlen;
	}
	freeaddrinfo(all);
	return n;
}

/* Signals are blocked except in here, so that none gets lost on the way. */
bool
rest(double seconds)
{
	struct timespec t = { .tv_sec = (time_t)seconds,
		.tv_nsec = (long)((seconds - floor(seconds)) * 1e9) };
	sigset_t set;

	sigemptyset(&set);
	sigaddset(&set, SIGTERM);
	sigaddset(&set, SIGINT);
	sigaddset(&set, SIGHUP);
	return sigtimedwait(&set, NULL, &t) < 0;
}

void
anything(void *to, size_t size)
{
	arc4random_buf(to, size);
}
