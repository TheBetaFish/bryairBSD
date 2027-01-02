/* SPDX-License-Identifier: 0BSD */
#pragma once
/* What ntpd wants from the system. tools/bryair/tests/ntpd.c has another one of
 * these, with a clock, servers and a network that are made up. */
#include <sys/types.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <stdint.h>

#define SECOND		1000000000LL	/* All times are in nanoseconds. */
#define MESSAGE		48		/* bytes, without anything optional */
#define MOST_SERVERS	16

/* A question to one server, and its answer */
struct question {
	struct sockaddr_storage to;
	socklen_t to_size;
	uint8_t out[MESSAGE], in[MESSAGE];
	int64_t real;		/* the clock, when it was sent */
	int64_t sent, got;	/* the same on a clock that nobody sets */
	bool failed;		/* can't even be sent */
	bool answered;
};

struct steering {
	double offset;		/* seconds that the clock is behind */
	double rate;		/* parts per million to go faster */
	int hold;		/* log2 of how long that takes: see clock_steer() */
	double error, most;	/* how wrong the clock may be, in seconds */
	int leap;		/* 1 or -1 for a longer or shorter last minute today */
};

int64_t	clock_real(void);
int64_t	clock_steady(void);
bool	clock_step(int64_t by);
bool	clock_steer(const struct steering *s);
bool	clock_atomic(int seconds);
void	ask(struct question *q, int count, int64_t wait);
int	look_up(const char *name, int family, struct sockaddr_storage *to, socklen_t *size,
	    int most);
bool	rest(double seconds);		/* false if it's time to stop */
void	anything(void *to, size_t size);
