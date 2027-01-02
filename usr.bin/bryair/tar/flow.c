/* SPDX-License-Identifier: 0BSD */
#include <sys/stat.h>
#include <sys/wait.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "flow.h"

int status;

enum { PART = 1 << 16 };

/* ---- Memory and messages ---- */

void *
get(size_t n)
{
	void *p = calloc(1, n ? n : 1);

	if (!p)
		die("there isn't enough memory");
	return p;
}

void *
get_more(void *p, size_t n)
{
	if (!(p = realloc(p, n ? n : 1)))
		die("there isn't enough memory");
	return p;
}

char *
copy_n(const char *s, size_t n)
{
	char *p = get(n + 1);

	if (n)
		memcpy(p, s, n);
	return p;
}

char *
copy(const char *s)
{
	return copy_n(s, strlen(s));
}

char *
text(const char *format, ...)
{
	va_list ap;
	char *s;
	int n;

	va_start(ap, format);
	n = vasprintf(&s, format, ap);
	va_end(ap);
	if (n < 0)
		die("there isn't enough memory");
	return s;
}

void
bytes_add(struct bytes *b, const void *p, size_t n)
{
	if (b->room - b->n < n)
		b->p = get_more(b->p, b->room = (b->n + n) * 2);
	if (n)
		memcpy(b->p + b->n, p, n);
	b->n += n;
}

void
complain(const char *format, ...)
{
	va_list ap;

	(void)fflush(stdout);
	va_start(ap, format);
	vwarnx(format, ap);
	va_end(ap);
	status = 1;
}

void
die(const char *format, ...)
{
	va_list ap;

	(void)fflush(stdout);
	va_start(ap, format);
	vwarnx(format, ap);
	va_end(ap);
	exit(1);
}

/* ---- Reading ---- */

bool
in_next(struct in *in)
{
	if (in->error || !in->more)
		return false;
	in->done = in_place(in);
	in->start = in->p;
	in->n = 0;
	do {
		if (!in->more(in)) {
			in->n = 0;
			in->start = in->p;
			if (in->from && in->from->error && !in->error)
				in->error = in->from->error;
			in->more = NULL;
			return false;
		}
		in->start = in->p;
	} while (!in->n);
	return true;
}

static void
seam_room(struct in *in, size_t room)
{
	if (room <= in->seam_room)
		return;
	in->seam_room = room + PART;
	in->seam = get_more(in->seam, in->seam_room);
}

static bool
look(struct in *in, size_t n, bool keep)
{
	size_t have = in->n, behind;
	uint64_t place;

	if (have >= n)
		return true;
	if (!have && !keep) {
		if (!in_next(in))
			return false;
		if ((have = in->n) >= n)
			return true;
	}
	/* Put it together with what comes after it. */
	place = in_place(in);
	behind = (size_t)(in->p - in->start);
	if (behind > BEHIND)
		behind = BEHIND;
	if (in->seam && in->p >= in->seam && in->p <= in->seam + in->seam_room) {
		size_t at = (size_t)(in->p - in->seam);

		seam_room(in, BEHIND + have);
		in->p = in->seam + at;
	} else
		seam_room(in, BEHIND + have);
	if (behind + have)
		memmove(in->seam + BEHIND - behind, in->p - behind, behind + have);
	while (have < n) {
		in->start = in->p += in->n;
		if (!in_next(in))
			break;
		seam_room(in, BEHIND + have + in->n);
		memcpy(in->seam + BEHIND + have, in->p, in->n);
		have += in->n;
	}
	in->p = in->seam + BEHIND;
	in->start = in->p - behind;
	in->done = place - behind;
	in->n = have;
	return have >= n;
}

bool
in_look(struct in *in, size_t n)
{
	return look(in, n, false);
}

bool
in_look_on(struct in *in, size_t n)
{
	return look(in, n, true);
}

size_t
in_read(struct in *in, void *to, size_t n)
{
	uint8_t *p = to;
	size_t left = n;

	while (left && (in->n || in_next(in))) {
		size_t k = in->n < left ? in->n : left;

		memcpy(p, in->p, k);
		in_pass(in, k);
		p += k;
		left -= k;
	}
	return n - left;
}

uint64_t
in_skip(struct in *in, uint64_t n)
{
	uint64_t left = n;

	if (left > in->n + PART * 4 && in->can_seek) {
		struct stat st;
		uint64_t to = in_place(in) + n;

		if (!fstat(in->fd, &st) && to <= (uint64_t)st.st_size &&
		    in_seek(in, to))
			return n;
	}
	while (left && (in->n || in_next(in))) {
		size_t k = in->n < left ? in->n : (size_t)left;

		in_pass(in, k);
		left -= k;
	}
	return n - left;
}

struct in *
in_new(struct in *from, const char *name, bool (*more)(struct in *),
    void (*close)(struct in *), size_t state)
{
	struct in *in = get(sizeof(*in));

	in->from = from;
	in->name = name;
	in->more = more;
	in->close = close;
	in->state = state ? get(state) : NULL;
	in->fd = -1;
	return in;
}

void
in_close(struct in *in)
{
	while (in) {
		struct in *from = in->from;

		if (in->close)
			in->close(in);
		free(in->state);
		free(in->seam);
		free(in);
		in = from;
	}
}

static bool
file_more(struct in *in)
{
	ssize_t n;

	while ((n = read(in->fd, in->state, PART * 4)) < 0 && errno == EINTR)
		;
	if (n < 0) {
		in->error = text("%s: %s", in->name, strerror(errno));
		return false;
	}
	in->p = in->state;
	in->n = (size_t)n;
	return n > 0;
}

static void
file_close(struct in *in)
{
	/* If a program is writing into a pipe, don't let it fail. */
	if (!in->can_seek && in->fd == STDIN_FILENO && in->more && !in->error) {
		struct stat st;

		if (!fstat(in->fd, &st) && S_ISFIFO(st.st_mode))
			while (read(in->fd, in->state, PART * 4) > 0)
				;
	}
	if (in->fd > STDIN_FILENO)
		(void)close(in->fd);
}

struct in *
in_file(int fd, const char *name)
{
	struct in *in = in_new(NULL, name, file_more, file_close, PART * 4);
	off_t at = lseek(fd, 0, SEEK_CUR);
	struct stat st;

	in->fd = fd;
	in->can_seek = at >= 0 && !fstat(fd, &st) && S_ISREG(st.st_mode);
	if (at > 0)
		in->done = (uint64_t)at;
	return in;
}

bool
in_seek(struct in *in, uint64_t to)
{
	if (to >= in->done && to <= in_place(in) + in->n) {
		const uint8_t *p = in->start + (to - in->done);

		in->n -= (size_t)(p - in->p);
		in->p = p;
		return true;
	}
	if (!in->can_seek || to > INT64_MAX || lseek(in->fd, (off_t)to, SEEK_SET) < 0)
		return false;
	in->more = file_more;
	in->p = in->start;
	in->n = 0;
	in->done = to;
	return true;
}

struct part {
	struct in *of;
	uint64_t at, left;
};

static bool
part_more(struct in *in)
{
	struct part *p = in->state;
	struct in *of = p->of;

	if (!p->left)
		return false;
	if (!in_seek(of, p->at) || (!of->n && !in_next(of))) {
		in->error = of->error ? of->error : "the end is missing";
		return false;
	}
	in->p = of->p;
	in->n = of->n < p->left ? of->n : (size_t)p->left;
	p->at += in->n;
	p->left -= in->n;
	return true;
}

struct in *
in_part(struct in *of, uint64_t at, uint64_t n)
{
	struct in *in = in_new(NULL, NULL, part_more, NULL, sizeof(struct part));

	*(struct part *)in->state = (struct part){ of, at, n };
	return in;
}

struct in *
in_memory(const void *p, size_t n)
{
	struct in *in = in_new(NULL, NULL, NULL, NULL, 0);

	in->p = in->start = p;
	in->n = n;
	return in;
}

int
file_for_now(void)
{
	const char *folder = getenv("TMPDIR");
	char *name = text("%s/tar.XXXXXXXXXX", folder && *folder ? folder : "/tmp");
	int fd = mkstemp(name);

	if (fd < 0)
		die("%s: %s", name, strerror(errno));
	(void)unlink(name);
	free(name);
	(void)fcntl(fd, F_SETFD, FD_CLOEXEC);
	return fd;
}

struct in *
in_seekable(struct in *in)
{
	struct in *new;
	int fd;

	if (in->can_seek)
		return in;
	fd = file_for_now();
	while (in->n || in_next(in)) {
		ssize_t n = write(fd, in->p, in->n);

		if (n < 0 && errno != EINTR)
			die("can't keep it for a moment: %s", strerror(errno));
		if (n > 0)
			in_pass(in, (size_t)n);
	}
	if (in->error)
		die("%s", in->error);
	(void)lseek(fd, 0, SEEK_SET);
	new = in_file(fd, in->name);
	in_close(in);
	return new;
}

/* ---- Writing ---- */

struct out *
out_new(struct out *to, void (*write)(struct out *, const uint8_t *, size_t),
    void (*finish)(struct out *), size_t state)
{
	struct out *out = get(sizeof(*out));

	out->to = to;
	out->write = write;
	out->finish = finish;
	out->state = state ? get(state) : NULL;
	return out;
}

void
out_write(struct out *out, const void *p, size_t n)
{
	if (!n)
		return;
	out->n += n;
	out->write(out, p, n);
}

void
out_zeros(struct out *out, uint64_t n)
{
	static const uint8_t zeros[4096];

	while (n) {
		size_t k = n < sizeof(zeros) ? (size_t)n : sizeof(zeros);

		out_write(out, zeros, k);
		n -= k;
	}
}

void
out_finish(struct out *out)
{
	while (out) {
		struct out *to = out->to;

		if (out->finish)
			out->finish(out);
		free(out->state);
		free(out);
		out = to;
	}
}

static void
bytes_write(struct out *out, const uint8_t *p, size_t n)
{
	bytes_add(*(struct bytes **)out->state, p, n);
}

struct out *
out_bytes(struct bytes *b)
{
	struct out *out = out_new(NULL, bytes_write, NULL, sizeof(b));

	*(struct bytes **)out->state = b;
	return out;
}

struct file {
	const char *name;
	size_t block, n, room;
	bool fill_up;
	int fd;
	uint8_t buf[];
};

static void
file_put(struct file *f, const uint8_t *p, size_t n)
{
	while (n) {
		ssize_t k = write(f->fd, p, n);

		if (k < 0 && errno == EINTR)
			continue;
		if (k < 0) {
			if (errno == EPIPE)
				exit(1);
			die("%s: %s", f->name, strerror(errno));
		}
		p += k;
		n -= (size_t)k;
	}
}

static void
file_write(struct out *out, const uint8_t *p, size_t n)
{
	struct file *f = out->state;

	while (n) {
		size_t k = f->room - f->n < n ? f->room - f->n : n;

		memcpy(f->buf + f->n, p, k);
		p += k;
		n -= k;
		if ((f->n += k) == f->room) {
			file_put(f, f->buf, f->n);
			f->n = 0;
		}
	}
}

static void
file_finish(struct out *out)
{
	struct file *f = out->state;

	if (f->n && f->fill_up && f->block) {
		size_t whole = (f->n + f->block - 1) / f->block * f->block;

		memset(f->buf + f->n, 0, whole - f->n);
		f->n = whole;
	}
	file_put(f, f->buf, f->n);
	if (close(f->fd))
		die("%s: %s", f->name, strerror(errno));
}

struct out *
out_file(int fd, const char *name, size_t block, bool fill_up)
{
	size_t room = block ? block : PART;
	struct out *out;
	struct file *f;

	/* To a pipe or a tape, exactly that much at a time; else more at once. */
	if (!fill_up && room < PART)
		room = PART / room * room;
	out = out_new(NULL, file_write, file_finish, sizeof(*f) + room);
	f = out->state;
	f->fd = fd;
	f->name = name;
	f->block = block;
	f->room = room;
	f->fill_up = fill_up;
	return out;
}

/* ---- Other programs ---- */

struct program {
	int fd;
	pid_t pid, helper;
	const char *command;
	uint8_t buf[PART];
};

static pid_t
start(const char *command, int in, int out, int other)
{
	pid_t pid = fork();

	if (pid < 0)
		die("can't start %s: %s", command, strerror(errno));
	if (pid)
		return pid;
	(void)close(other);
	if (dup2(in, STDIN_FILENO) < 0 || dup2(out, STDOUT_FILENO) < 0)
		_exit(127);
	(void)close(in);
	(void)close(out);
	(void)signal(SIGPIPE, SIG_DFL);
	execl("/bin/sh", "sh", "-c", command, (char *)NULL);
	_exit(127);
}

static void
ended(struct program *p, struct in *in)
{
	int how;

	while (waitpid(p->pid, &how, 0) < 0 && errno == EINTR)
		;
	if (WIFEXITED(how) && !WEXITSTATUS(how))
		return;
	if (in)
		in->error = WIFEXITED(how) && WEXITSTATUS(how) == 127 ?
		    text("this needs the program \"%s\", which isn't here",
		    p->command) : text("%s failed", p->command);
	else
		die("%s failed", p->command);
}

static bool
program_more(struct in *in)
{
	struct program *p = in->state;
	ssize_t n;

	while ((n = read(p->fd, p->buf, sizeof(p->buf))) < 0 && errno == EINTR)
		;
	if (n <= 0) {
		ended(p, in);
		p->pid = 0;
		return false;
	}
	in->p = p->buf;
	in->n = (size_t)n;
	return true;
}

static void
program_close(struct in *in)
{
	struct program *p = in->state;

	(void)close(p->fd);
	if (p->pid)
		(void)waitpid(p->pid, NULL, 0);
	(void)waitpid(p->helper, NULL, 0);
}

struct in *
in_program(struct in *from, const char *command)
{
	struct in *in = in_new(from, command, program_more, program_close,
	    sizeof(struct program));
	struct program *p = in->state;
	int there[2], back[2];

	if (pipe(there) || pipe(back))
		die("can't start %s: %s", command, strerror(errno));
	p->command = command;
	(void)fflush(stdout);
	(void)fcntl(there[1], F_SETFD, FD_CLOEXEC);
	p->pid = start(command, there[0], back[1], back[0]);
	if ((p->helper = fork()) < 0)
		die("can't start %s: %s", command, strerror(errno));
	if (!p->helper) {	/* It feeds the program with what we have. */
		(void)close(back[0]);
		(void)close(back[1]);
		(void)close(there[0]);
		(void)signal(SIGPIPE, SIG_DFL);
		while (from->n || in_next(from)) {
			ssize_t n = write(there[1], from->p, from->n);

			if (n < 0 && errno != EINTR)
				_exit(1);
			if (n > 0)
				in_pass(from, (size_t)n);
		}
		_exit(from->error ? 1 : 0);
	}
	(void)close(there[0]);
	(void)close(there[1]);
	(void)close(back[1]);
	p->fd = back[0];
	return in;
}

static void
program_write(struct out *out, const uint8_t *from, size_t n)
{
	struct program *p = out->state;

	while (n) {
		ssize_t k = write(p->fd, from, n);

		if (k < 0 && errno == EINTR)
			continue;
		if (k < 0) {
			ended(p, NULL);
			die("%s: %s", p->command, strerror(errno));
		}
		from += k;
		n -= (size_t)k;
	}
}

static void
program_finish(struct out *out)
{
	struct program *p = out->state;
	int how;

	(void)close(p->fd);
	ended(p, NULL);
	while (waitpid(p->helper, &how, 0) < 0 && errno == EINTR)
		;
	if (how)
		exit(1);
	/* The helper has finished all that it goes to. */
	out->to = NULL;
}

struct out *
out_program(struct out *to, const char *command)
{
	struct out *out = out_new(to, program_write, program_finish,
	    sizeof(struct program));
	struct program *p = out->state;
	int there[2], back[2];

	if (pipe(there) || pipe(back))
		die("can't start %s: %s", command, strerror(errno));
	p->command = command;
	(void)signal(SIGPIPE, SIG_IGN);
	(void)fflush(stdout);
	(void)fcntl(back[0], F_SETFD, FD_CLOEXEC);
	p->pid = start(command, there[0], back[1], there[1]);
	if ((p->helper = fork()) < 0)
		die("can't start %s: %s", command, strerror(errno));
	if (!p->helper) {	/* It takes what comes out. */
		ssize_t n;

		(void)close(there[0]);
		(void)close(there[1]);
		(void)close(back[1]);
		while ((n = read(back[0], p->buf, sizeof(p->buf))) > 0)
			out_write(to, p->buf, (size_t)n);
		out_finish(to);
		_exit(0);
	}
	(void)close(there[0]);
	(void)close(back[0]);
	(void)close(back[1]);
	p->fd = there[1];
	(void)fcntl(p->fd, F_SETFD, FD_CLOEXEC);
	return out;
}
