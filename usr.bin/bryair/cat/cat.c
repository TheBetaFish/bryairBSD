/* SPDX-License-Identifier: 0BSD */
/* cat: write files to standard output, one after the other. */
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

static struct {
	int number, filled, ends, squeeze, tabs, visible, now;
} opt;
static int failed;

/* A file, or a socket that has a name like one */
static int
open_input(const char *name)
{
	struct sockaddr_un at = { .sun_family = AF_UNIX };
	int fd = open(name, O_RDONLY), saved = errno;

	if (fd >= 0 || errno != EOPNOTSUPP)
		return fd;
	if (strlcpy(at.sun_path, name, sizeof(at.sun_path)) >=
	    sizeof(at.sun_path) ||
	    (fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
		errno = saved;
		return -1;
	}
	if (connect(fd, (struct sockaddr *)&at, (socklen_t)SUN_LEN(&at))) {
		saved = errno;
		close(fd);
		errno = saved;
		return -1;
	}
	(void)shutdown(fd, SHUT_WR);
	return fd;
}

/* It would never end. */
static int
is_output(int fd)
{
	struct stat in, out;

	return !fstat(fd, &in) && !fstat(STDOUT_FILENO, &out) &&
	    S_ISREG(in.st_mode) && in.st_dev == out.st_dev &&
	    in.st_ino == out.st_ino && in.st_size > 0;
}

/* As it is, by the fastest way there is */
static void
copy(int fd, const char *name)
{
	static char *buf;
	const size_t size = 256 * 1024;
	ssize_t n, done;

	/* The kernel does it alone, unless one of them isn't a file. */
	while ((n = copy_file_range(fd, NULL, STDOUT_FILENO, NULL, SSIZE_MAX,
	    0)) > 0)
		;
	if (n == 0)
		return;
	if (errno != EINVAL && errno != EBADF && errno != EISDIR)
		err(1, "stdout");
	if (!buf && !(buf = malloc(size)))
		err(1, NULL);
	while ((n = read(fd, buf, size)) > 0)
		for (ssize_t at = 0; at < n; at += done)
			if ((done = write(STDOUT_FILENO, buf + at,
			    (size_t)(n - at))) < 0)
				err(1, "stdout");
	if (n < 0) {
		warn("%s", name);
		failed = 1;
	}
}

static void
put_visible(unsigned char c)
{
	if (c >= 0x80) {
		fputs("M-", stdout);
		c &= 0x7f;
	}
	if (c < 0x20 || c == 0x7f) {
		putchar('^');
		c ^= 0x40;
	}
	putchar(c);
}

/* Shows one character that isn't in ASCII: the letters of the user's language
 * stay as they are. */
static void
put_wide(FILE *f, int first)
{
	char bytes[MB_LEN_MAX];
	size_t n = 0, got;
	mbstate_t state;
	wchar_t wc;
	int c = first;

	for (;;) {
		bytes[n++] = (char)c;
		memset(&state, 0, sizeof(state));
		got = mbrtowc(&wc, bytes, n, &state);
		if (got != (size_t)-2 || n == sizeof(bytes) ||
		    (c = getc(f)) == EOF)
			break;
	}
	if (got <= n) {
		if (iswprint((wint_t)wc))
			fwrite(bytes, n, 1, stdout);
		else
			put_visible((unsigned char)(0x80 | (wc & 0x7f)));
		return;
	}
	/* Only its first byte is wrong for sure. */
	put_visible((unsigned char)bytes[0]);
	while (n > 1)
		ungetc((unsigned char)bytes[--n], f);
}

/* Line by line, with what was asked for. Each file starts with line 1. */
static void
cook(FILE *f, const char *name)
{
	int last = '\n', blank = 0;
	unsigned long line = 0;
	int c;

	while ((c = getc(f)) != EOF) {
		if (last == '\n') {
			if (c == '\n' && opt.squeeze && blank)
				continue;
			blank = c == '\n';
			if (opt.number && !(opt.filled && blank))
				printf("%6lu\t", ++line);
			else if (opt.number && opt.ends)
				printf("%6s\t", "");
		}
		last = c;
		if (c == '\n') {
			if (opt.ends)
				putchar('$');
			putchar('\n');
		} else if (c == '\t')
			opt.tabs ? fputs("^I", stdout) : putchar(c);
		else if (opt.visible && c >= 0x80)
			put_wide(f, c);
		else if (opt.visible)
			put_visible((unsigned char)c);
		else
			putchar(c);
		if (ferror(stdout))
			err(1, "stdout");
		if (opt.now)
			fflush(stdout);
	}
	if (ferror(f)) {
		warn("%s", name);
		failed = 1;
	}
}

int
main(int argc, char **argv)
{
	struct flock whole = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
	int ch, special;

	setlocale(LC_CTYPE, "");
	while ((ch = getopt(argc, argv, "AbeElnstTuv")) != -1) {
		switch (ch) {
		case 'A': opt.visible = opt.ends = opt.tabs = 1; break;
		case 'b': opt.number = opt.filled = 1; break;
		case 'e': opt.visible = opt.ends = 1; break;
		case 'E': opt.ends = 1; break;
		case 'l':
			if (fcntl(STDOUT_FILENO, F_SETLKW, &whole))
				err(1, "stdout");
			break;
		case 'n': opt.number = 1; break;
		case 's': opt.squeeze = 1; break;
		case 't': opt.visible = opt.tabs = 1; break;
		case 'T': opt.tabs = 1; break;
		case 'u': opt.now = 1; break;
		case 'v': opt.visible = 1; break;
		default:
			fprintf(stderr, "usage: cat [-AbeElnstTuv] "
			    "[file ...]\n");
			return 1;
		}
	}
	special = opt.number || opt.ends || opt.squeeze || opt.tabs ||
	    opt.visible;
	argv += optind;
	do {
		int input = !*argv || !strcmp(*argv, "-");
		const char *name = input ? "stdin" : *argv;
		int fd = input ? STDIN_FILENO : open_input(name);
		FILE *f;

		if (fd < 0) {
			warn("%s", name);
			failed = 1;
			continue;
		}
		if (is_output(fd)) {
			warnx("%s: is also what's written to", name);
			failed = 1;
		} else if (!special)
			copy(fd, name);
		else if (input) {
			cook(stdin, name);
			clearerr(stdin);
		} else {
			if (!(f = fdopen(fd, "r")))
				err(1, "%s", name);
			cook(f, name);
			fclose(f);
			continue;
		}
		if (!input)
			close(fd);
	} while (*argv && *++argv);
	if (fclose(stdout))
		err(1, "stdout");
	return failed;
}
