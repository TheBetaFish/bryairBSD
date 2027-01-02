/* SPDX-License-Identifier: 0BSD */
#pragma once
#include "system.h"

/* What an answer says, in seconds */
struct sample {
	double offset;		/* that the clock is behind */
	double delay;		/* there and back */
	double root;		/* what the server says it may be wrong by */
	int leap;
	int stratum;
};

/* One of those that were asked, for choose() */
struct opinion {
	double offset;
	double most;		/* it can't be wrong by more, if the server is right */
	double excess;		/* the part of that from a network that was slow just now */
	int leap;
	bool good;		/* set by choose() */
};

enum answer { ANSWER_NONE, ANSWER_GOOD, ANSWER_USELESS, ANSWER_SLOWER, ANSWER_NEVER };

void	write_question(struct question *q);
bool	is_answer(const struct question *q);
enum answer read_answer(const struct question *q, struct sample *s);
int	choose(struct opinion *o, int count, struct opinion *result);

/* The settings of the command line */
struct settings {
	const char *config, *rate_file, *status_file, *leap_file;
	int family;
	bool any_step;		/* the first time, by however much */
	bool once;
};

int	keep_time(const struct settings *s);
bool	read_config(const char *path);
void	note(int level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
