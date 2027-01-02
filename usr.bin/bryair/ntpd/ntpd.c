/* SPDX-License-Identifier: 0BSD */
/* ntpd: sets the clock to what servers on the Internet say, and keeps it right. */
#include <sys/file.h>
#include <sys/stat.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

#include "ntpd.h"

#define STATUS	"/var/db/ntp/ntpd.status"
#define PID	"/var/db/ntp/ntpd.pid"

static bool talk;

void
note(int level, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	if (talk)
		vwarnx(fmt, ap);
	else
		vsyslog(level, fmt, ap);
	va_end(ap);
}

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: ntpd [-46gnq] [-c file] [-f file] [-p file]\n"
	    "       ntpd -s\n");
	exit(2);
}

/* -s */
static int
show_status(const char *pid_path)
{
	int fd = open(pid_path, O_RDONLY | O_CLOEXEC);
	FILE *f;
	char text[512];
	size_t n;

	/* The one that's running has it locked. */
	if (fd < 0 || flock(fd, LOCK_SH | LOCK_NB) == 0) {
		printf("ntpd isn't running. \"service ntpd start\" starts it.\n");
		return 1;
	}
	if (!(f = fopen(STATUS, "re"))) {
		printf("No server has answered yet.\n");
		return 1;
	}
	while ((n = fread(text, 1, sizeof(text), f)) > 0)
		fwrite(text, 1, n, stdout);
	return 0;
}

int
main(int argc, char *argv[])
{
	struct settings set = { .config = "/etc/ntp.conf", .rate_file = "/var/db/ntp/ntpd.drift",
		.status_file = STATUS, .leap_file = "/usr/share/misc/leap-seconds", .family = AF_UNSPEC };
	const char *pid_path = PID;
	bool foreground = false, status = false;
	sigset_t stop;
	int ch, fd = -1;

	while ((ch = getopt(argc, argv, "46c:f:gnp:qs")) != -1) {
		switch (ch) {
		case '4':
			set.family = AF_INET;
			break;
		case '6':
			set.family = AF_INET6;
			break;
		case 'c':
			set.config = optarg;
			break;
		case 'f':
			set.rate_file = optarg;
			break;
		case 'g':
			set.any_step = true;
			break;
		case 'n':
			foreground = true;
			break;
		case 'p':
			pid_path = optarg;
			break;
		case 'q':
			set.once = foreground = true;
			break;
		case 's':
			status = true;
			break;
		default:
			usage();
		}
	}
	if (argc > optind)
		usage();
	if (status)
		return show_status(pid_path);

	umask(022);
	talk = true;
	if (!read_config(set.config))
		return 1;
	if (!set.once) {
		if ((fd = open(pid_path, O_RDWR | O_CREAT | O_CLOEXEC, 0644)) < 0)
			err(1, "%s", pid_path);
		if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
			if (errno == EWOULDBLOCK)
				errx(1, "it's already running");
			err(1, "%s", pid_path);
		}
		/* What an earlier one wrote isn't true any more. */
		unlink(set.status_file);
	} else
		set.status_file = NULL;
	sigemptyset(&stop);
	sigaddset(&stop, SIGTERM);
	sigaddset(&stop, SIGINT);
	sigaddset(&stop, SIGHUP);
	sigprocmask(SIG_BLOCK, &stop, NULL);
	if (!foreground) {
		if (daemon(0, 0) != 0)
			err(1, "daemon");
		talk = false;
		openlog("ntpd", LOG_PID | LOG_NDELAY, LOG_NTP);
	}
	if (fd >= 0) {
		char text[16];
		int n = snprintf(text, sizeof(text), "%d\n", getpid());

		if (ftruncate(fd, 0) != 0 || pwrite(fd, text, n, 0) != n)
			note(LOG_WARNING, "%s: %s", pid_path, strerror(errno));
	}
	ch = keep_time(&set);
	if (fd >= 0) {
		unlink(set.status_file);
		unlink(pid_path);
	}
	return ch;
}
