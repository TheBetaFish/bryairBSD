/* SPDX-License-Identifier: 0BSD */
/*
 * update: get a newer bryairBSD.
 *
 * It asks for the list of what's in the newest version, and looks who signed that.
 * Then it only gets the files that are different here, while the system is in use.
 * They're put in their places by bryair-apply at the next start.
 */
#include <sys/file.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/wait.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "base.h"
#include "crypto.h"
#include "http.h"
#include "index.h"
#include "swap.h"

#define CONF	"/etc/update.conf"
#define KEYS	"/usr/share/keys/bryair"
#define RUN	"/var/run/bryair"
#define STATE	RUN "/update"		/* for the desktop */
#define SKIP	UPDATES "/skip"		/* one that was undone */
#define USUAL	"https://github.com/TheBetaFish/bryairBSD/releases/latest/download"

static char from[1024] = USUAL;
static bool automatic = true, tty;
enum { INDEX_MOST = 64 << 20 };

static struct index here, there;
static char *there_file;
static size_t there_size;

/* ---- What's going on ---- */

static struct {
	const char *state, *why;
	uint64_t size, done;
} now = { "none", "", 0, 0 };

static const char *
date_of(int64_t when)
{
	static char text[32];
	time_t t = when;
	struct tm *tm = localtime(&t);

	if (tm == NULL || strftime(text, sizeof(text), "%e %B %Y", tm) == 0)
		return "?";
	return text[0] == ' ' ? text + 1 : text;
}

/* Everyone can read this. "state" is one of: none, newest, found, getting, ready,
 * failed, nokey. */
static void
tell(void)
{
	const char *path = at(STATE), *new = at(STATE ".new");
	FILE *f;

	mkdir(at(RUN), 0755);
	unlink(new);
	f = fopen(new, "wx");
	if (f == NULL)
		return;
	fprintf(f, "state=%s\nwhy=%s\nsize=%ju\ndone=%ju\nhere=%jd\n"
	    "there=%jd\nname=%s\nstep=%s\nauto=%s\nbefore=%s\n", now.state, now.why,
	    (uintmax_t)now.size, (uintmax_t)now.done, (intmax_t)here.built,
	    (intmax_t)there.built, there.name != NULL ? there.name : "",
	    step_get(), automatic ? "yes" : "no", access(at(OLD "/plan"),
	    F_OK) == 0 ? "yes" : "no");
	fchmod(fileno(f), 0644);
	if (fclose(f) == 0)
		rename(new, path);
}

static int
fail(const char *why)
{
	now.state = "failed";
	now.why = why;
	tell();
	fprintf(stderr, "%supdate: %s\n", tty ? "\r\033[K" : "", why);
	return 1;
}

static void
progress(uint64_t more)
{
	static struct timespec last;
	struct timespec t;

	now.done += more;
	clock_gettime(CLOCK_MONOTONIC, &t);
	if ((t.tv_sec - last.tv_sec) * 1000 + (t.tv_nsec - last.tv_nsec) /
	    1000000 < 300)
		return;
	last = t;
	tell();
	if (tty && now.size > 0)
		printf("\rGetting it: %d%% of %.0f MB \033[K",
		    (int)(now.done * 100 / now.size), (double)now.size / 1e6);
	fflush(stdout);
}

/* ---- Settings ---- */

static void
conf_read(void)
{
	char line[1200], *p, *value;
	FILE *f = fopen(at(CONF), "r");

	while (f != NULL && fgets(line, sizeof(line), f) != NULL) {
		line[strcspn(line, "#\n")] = '\0';
		value = strchr(line, '=');
		if (value == NULL)
			continue;
		for (p = value; p > line && isspace((unsigned char)p[-1]); p--)
			;
		*p = '\0';
		value++;
		value += strspn(value, " \t");
		for (p = value + strlen(value); p > value && (isspace(
		    (unsigned char)p[-1]) || p[-1] == '/'); p--)
			;
		*p = '\0';
		if (strcmp(line, "from") == 0 && value[0] != '\0')
			snprintf(from, sizeof(from), "%s", value);
		else if (strcmp(line, "automatic") == 0)
			automatic = strcmp(value, "no") != 0;
	}
	if (f != NULL)
		fclose(f);
}

/* Only that line is changed. */
static int
conf_automatic(bool on)
{
	char line[1200];
	FILE *f = fopen(at(CONF), "r"), *to = fopen(at(CONF ".new"), "w");

	if (to == NULL) {
		if (f != NULL)
			fclose(f);
		return fail("The settings can't be written.");
	}
	while (f != NULL && fgets(line, sizeof(line), f) != NULL)
		if (strncmp(line, "automatic", 9) != 0)
			fputs(line, to);
	if (f != NULL)
		fclose(f);
	fprintf(to, "automatic = %s\n", on ? "yes" : "no");
	fchmod(fileno(to), 0644);
	if (fclose(to) != 0 || rename(at(CONF ".new"), at(CONF)) < 0)
		return fail("The settings can't be written.");
	automatic = on;
	return 0;
}

/* ---- Where it comes from ---- */

/* A file of a folder here, or one of a web server's */
struct source {
	FILE *file;
	struct http *web;
};

static const char *source_why = "";	/* what was wrong with the last one */

static void
source_close(struct source *f)
{
	if (f->file != NULL)
		fclose(f->file);
	http_close(f->web);
	*f = (struct source){ 0 };
}

/* One of the files there, from some place on. status is the server's answer. */
static bool
source_open(struct source *f, const char *name, uint64_t offset, int *status)
{
	char path[1200];

	*f = (struct source){ 0 };
	*status = 0;
	snprintf(path, sizeof(path), "%s/%s", from, name);
	if (from[0] != '/') {
		f->web = http_get(path, offset, status, &source_why);
		return f->web != NULL;
	}
	f->file = fopen(path, "r");
	if (f->file != NULL && fseeko(f->file, (off_t)offset, SEEK_SET) < 0)
		source_close(f);
	return f->file != NULL;
}

/* As many as there are, up to n. Less is the end, and -1 if it broke. */
static ssize_t
source_read(struct source *f, void *to, size_t n)
{
	size_t at = 0;
	ssize_t got;

	if (f->file != NULL) {
		at = fread(to, 1, n, f->file);
		return ferror(f->file) ? -1 : (ssize_t)at;
	}
	while (at < n) {
		got = http_read(f->web, (char *)to + at, n - at);
		if (got < 0)
			return -1;
		if (got == 0)
			break;
		at += (size_t)got;
	}
	return (ssize_t)at;
}

/* All of it, unless that's more than most */
static bool
read_all(struct source *f, size_t most, struct buf *all)
{
	static char part[1 << 16];
	ssize_t n;

	while ((n = source_read(f, part, sizeof(part))) > 0) {
		buf_add(all, part, (size_t)n);
		if (all->n > most)
			break;
	}
	if (n == 0)
		return true;
	buf_free(all);
	return false;
}

/* ---- Is there something new? ---- */

static void
here_read(void)
{
	struct source f = { .file = fopen(at(INDEX), "r") };
	struct buf all = { 0 };

	if (f.file == NULL)
		return;
	if (read_all(&f, INDEX_MOST, &all))
		index_read(&here, all.p, all.n);
	source_close(&f);
	buf_free(&all);
}

/* What's different from the version here, going by the two lists */
static uint64_t
about(void)
{
	uint64_t size = 0;
	size_t i;

	for (i = 0; i < there.n; i++) {
		const struct entry *e = &there.e[i], *was;

		if (e->kind != 'f')
			continue;
		was = index_find(&here, e->path);
		if (was == NULL || memcmp(was->sum, e->sum, 32) != 0)
			size += e->packed;
	}
	return size;
}

/* 0 if there is a newer one, 1 if not, 2 if this didn't work */
static int
check(void)
{
	const char *wrong;
	struct source f;
	struct buf all = { 0 };
	int signer, status;
	bool good;

	now.state = "looking";
	tell();
	signer = index_signed("", 0, at(KEYS));
	if (signer < 0) {
		fail("This system doesn't know yet whose updates to trust.");
		now.state = "nokey";
		tell();
		return 2;
	}
	if (!source_open(&f, "bryairBSD.index", 0, &status)) {
		/* The newest release may have no update with it. */
		if (status == 404) {
			now.state = "newest";
			tell();
			return 1;
		}
		fail(strstr(source_why, "who it is") != NULL ? "The server where "
		    "updates come from can't prove who it is." : "There's no "
		    "connection to where updates come from.");
		return 2;
	}
	good = read_all(&f, INDEX_MOST, &all);
	source_close(&f);
	there_file = all.p;
	there_size = all.n;
	if (!good) {
		fail("The connection broke. Try it again later.");
		return 2;
	}
	/* Before this, nothing in it is looked at. */
	if (index_signed(there_file, there_size, at(KEYS)) != 1) {
		fail("What's there isn't from who makes bryairBSD, or it's "
		    "damaged.");
		return 2;
	}
	wrong = index_read(&there, there_file, there_size);
	if (wrong != NULL) {
		fail(wrong);
		return 2;
	}
	if (there.built <= here.built) {
		now.state = "newest";
		tell();
		return 1;
	}
	now.state = "found";
	now.size = about();
	tell();
	return 0;
}

/* ---- Comparing ---- */

static bool
file_sum(const char *path, uint8_t *sum)
{
	static char part[1 << 18];
	int fd = open(path, O_RDONLY | O_NOFOLLOW);
	struct hash h;
	ssize_t n;

	if (fd < 0)
		return false;
	hash_start(&h, SHA256);
	while ((n = read(fd, part, sizeof(part))) > 0)
		hash_add(&h, part, (size_t)n);
	hash_end(&h, sum);
	close(fd);
	return n == 0;
}

/* Is what's here the same as in that list? */
static bool
as_it_was(const struct entry *e, const struct stat *st)
{
	uint8_t sum[32];
	char to[PATH_MAX];
	ssize_t n;

	if (e->kind == 'l') {
		if (!S_ISLNK(st->st_mode))
			return false;
		n = readlink(at("%s", e->path), to, sizeof(to) - 1);
		if (n < 0)
			return false;
		to[n] = '\0';
		return strcmp(to, e->to) == 0;
	}
	return S_ISREG(st->st_mode) && (uint64_t)st->st_size == e->size &&
	    file_sum(at("%s", e->path), sum) && memcmp(sum, e->sum, 32) == 0;
}

static bool
same_owner(const struct entry *e, const struct stat *st)
{
	return e->kind == 'l' || ((st->st_mode & 07777) == e->mode &&
	    st->st_uid == e->uid && st->st_gid == e->gid);
}

static unsigned long
flags_of(const struct stat *st)
{
#ifdef __FreeBSD__
	return st->st_flags & (UF_SETTABLE | SF_SETTABLE) &
	    ~(unsigned long)(UF_ARCHIVE | SF_ARCHIVED);
#else
	(void)st;
	return 0;
#endif
}

enum need { NOTHING, NEW_ONE, SAME_ONE };	/* SAME_ONE: only its owner */
static enum need *need;
static struct line *lines;
static size_t nlines;

static void
line_add(enum what what, const struct entry *e, const struct stat *st)
{
	struct line *l = &lines[nlines++];

	*l = (struct line){ .what = what, .mode = e->mode, .uid = e->uid,
	    .gid = e->gid, .flags = e->flags };
	if (st != NULL)
		l->before = flags_of(st);
	snprintf(l->path, sizeof(l->path), "%s", e->path);
}

/* Apps use the system's libraries, so those that aren't made any more stay: an app
 * that needs one would stop working. */
static bool
for_apps(const char *path)
{
	static const char *const dirs[] = { "/lib/lib", "/usr/lib/lib" };
	size_t i;

	for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
		if (strncmp(path, dirs[i], strlen(dirs[i])) == 0 &&
		    strchr(path + strlen(dirs[i]), '/') == NULL &&
		    strstr(path, ".so.") != NULL)
			return strncmp(path, "/usr/lib/libprivate", 19) != 0;
	return false;
}

/* What has to be done: the lines of the plan, and what each file needs */
static const char *
compare_all(void)
{
	static char why[200];
	struct stat st;
	size_t i;

	need = calloc(there.n, sizeof(*need));
	lines = calloc(there.n + here.n, sizeof(*lines));
	if (need == NULL || lines == NULL)
		return "There isn't enough memory.";
	now.size = 0;
	for (i = 0; i < there.n; i++) {
		const struct entry *e = &there.e[i], *was;
		bool is = lstat(at("%s", e->path), &st) == 0;

		if (e->kind == 'd') {
			if (!is)
				line_add(FOLDER, e, NULL);
			else if (!S_ISDIR(st.st_mode) && stat(at("%s",
			    e->path), &st) < 0)
				goto odd;
			continue;
		}
		if (is && S_ISDIR(st.st_mode))
			goto odd;
		was = index_find(&here, e->path);
		/* What someone took out, or has as they like it, stays so. */
		if (e->own && was != NULL && was->kind != 'd' && (!is ||
		    !as_it_was(was, &st)))
			continue;
		/* Nor is there a reason to touch what someone put there. */
		if (e->own && was == NULL && is)
			continue;
		if (is && as_it_was(e, &st)) {
			if (same_owner(e, &st) || (was != NULL && was->mode ==
			    e->mode && was->uid == e->uid && was->gid ==
			    e->gid))
				continue;
			need[i] = SAME_ONE;
		} else {
			need[i] = NEW_ONE;
			if (e->kind == 'f')
				now.size += e->packed;
		}
		line_add(is ? PUT : ADD, e, is ? &st : NULL);
	}
	for (i = 0; i < here.n; i++) {
		const struct entry *e = &here.e[i];

		if (e->kind == 'd' || index_find(&there, e->path) != NULL ||
		    lstat(at("%s", e->path), &st) < 0 || S_ISDIR(st.st_mode) ||
		    (e->own && !as_it_was(e, &st)) || for_apps(e->path))
			continue;
		line_add(GONE, e, &st);
	}
	return NULL;
odd:
	snprintf(why, sizeof(why), "There's something else at %.100s.",
	    there.e[i].path);
	return why;
}

/* ---- Getting it ---- */

static struct source stream;
static bool streams;
static uint64_t stream_at;

static void
stream_end(void)
{
	source_close(&stream);
	streams = false;
}

/* The next bytes at a place of bryairBSD.files. What's near is read over, as asking
 * again takes longer. */
static bool
stream_to(uint64_t where)
{
	static char over[1 << 16];
	int status;

	if (streams && (where < stream_at || where - stream_at > 1 << 20))
		stream_end();
	if (!streams) {
		streams = source_open(&stream, "bryairBSD.files", where,
		    &status);
		stream_at = where;
		return streams;
	}
	while (stream_at < where) {
		size_t n = where - stream_at < sizeof(over) ? where -
		    stream_at : sizeof(over);

		if (source_read(&stream, over, n) != (ssize_t)n)
			return false;
		stream_at += n;
	}
	return true;
}

static bool
write_all(int fd, const unsigned char *p, size_t n)
{
	ssize_t did;

	for (; n > 0; p += did, n -= did) {
		did = write(fd, p, n);
		if (did <= 0)
			return false;
	}
	return true;
}

/* Get a file, and see that it's the right one. */
static bool
unpack(const struct entry *e, int fd)
{
	enum { BACK = 1 << 15 };	/* what the next part can point to */
	static unsigned char in[1 << 14];
	struct gunzip *g = gunzip_new();
	struct buf out = { 0 };
	uint64_t left = e->packed, size = 0;
	uint8_t sum[32];
	struct hash h;
	size_t n, old = 0;
	bool good = true;

	hash_start(&h, SHA256);
	while (good && left > 0) {
		n = left < sizeof(in) ? left : sizeof(in);
		good = source_read(&stream, in, n) == (ssize_t)n;
		if (!good)
			break;
		stream_at += n;
		left -= n;
		progress(n);
		/* It can't fill the disk with something else. */
		good = gunzip_more(g, in, n, &out, old + (e->size - size)) &&
		    write_all(fd, (unsigned char *)out.p + old, out.n - old);
		if (!good)
			break;
		hash_add(&h, out.p + old, out.n - old);
		size += out.n - old;
		old = out.n < BACK ? out.n : BACK;
		memmove(out.p, out.p + out.n - old, old);
		out.n = old;
	}
	good = good && gunzip_done(g) && size == e->size;
	gunzip_free(g);
	buf_free(&out);
	hash_end(&h, sum);
	return good && memcmp(sum, e->sum, 32) == 0;
}

static bool
copy(const char *path, const struct entry *e, int to)
{
	static unsigned char part[1 << 18];
	int fd = open(path, O_RDONLY | O_NOFOLLOW);
	uint8_t sum[32];
	ssize_t n = -1;

	while (fd >= 0 && (n = read(fd, part, sizeof(part))) > 0)
		if (!write_all(to, part, n)) {
			n = -1;
			break;
		}
	if (fd >= 0)
		close(fd);
	return n == 0 && file_sum(path, sum) && memcmp(sum, e->sum, 32) == 0;
}

/* Put a file where the new ones wait. */
static const char *
prepare(size_t i)
{
	const struct entry *e = &there.e[i], *first;
	const char *new = at(NEW "/tree%s", e->path);
	struct timeval times[2] = { { .tv_sec = there.built },
	    { .tv_sec = there.built } };
	struct stat st;
	int fd, turn;
	bool good = false;

	if (!folders_for(new))
		return "The disk can't be written to.";
	if (e->kind == 'l') {
		if (symlink(e->to, new) < 0 || lchown(new, e->uid, e->gid) < 0)
			return "The disk can't be written to.";
		return NULL;
	}
	if (e->kind == 'h') {
		/* Another name of one that's new, or of one that stays */
		first = index_find(&there, e->to);
		if (first == NULL || first->kind != 'f')
			return "The list of files makes no sense.";
		if (link(at(NEW "/tree%s", e->to), new) == 0)
			return NULL;
		if (lstat(at("%s", e->to), &st) == 0 && as_it_was(first, &st) &&
		    same_owner(first, &st) && link(at("%s", e->to), new) == 0)
			return NULL;
	}
	for (turn = 0; turn < 3 && !good; turn++) {
		unlink(new);
		fd = open(new, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
		if (fd < 0)
			return "The disk can't be written to.";
		if (e->kind == 'h')
			good = copy(at("%s", e->to), e, fd) || copy(at(NEW
			    "/tree%s", e->to), e, fd);
		else if (need[i] == SAME_ONE)
			good = copy(at("%s", e->path), e, fd);
		else {
			good = stream_to(e->where) && unpack(e, fd);
			if (!good)
				stream_end();
			if (!good)
				sleep(turn);
		}
		if (good && (fchown(fd, e->uid, e->gid) < 0 || fchmod(fd,
		    e->mode) < 0 || fsync(fd) < 0))
			good = false;
		close(fd);
	}
	if (!good)
		return "Something didn't arrive as it should. Try it again "
		    "later.";
	utimes(new, times);
	return NULL;
}

static bool
room_for_it(void)
{
	struct statvfs fs;
	uint64_t size = 64 << 20;
	size_t i;

	for (i = 0; i < there.n; i++)
		if (need[i] != NOTHING && there.e[i].kind == 'f')
			size += there.e[i].size + 32768;
	return statvfs(at(UPDATES), &fs) < 0 || (uint64_t)fs.f_bavail *
	    fs.f_frsize > size;
}

static bool
file_put(const char *path, const void *all, size_t size)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0644);
	bool good = fd >= 0 && write_all(fd, all, size) && fsync(fd) == 0;

	if (fd >= 0)
		close(fd);
	return good;
}

static int
get(void)
{
	static const enum what turns[] = { FOLDER, ADD, PUT, GONE };
	const char *wrong;
	size_t i;
	FILE *f;
	bool good;
	int w;

	now.state = "getting";
	now.done = 0;
	tell();
	mkdir(at("/var/db"), 0755);
	mkdir(at(UPDATES), 0755);
	/* From here on, there is nothing that the next start could use. */
	if (strcmp(step_get(), "ready") == 0 && !step_set("good"))
		return fail("The disk can't be written to.");
	if (!remove_all(at(NEW)) || mkdir(at(NEW), 0755) < 0)
		return fail("The disk can't be written to.");
	wrong = compare_all();
	if (wrong != NULL)
		return fail(wrong);
	if (!room_for_it())
		return fail("There isn't enough room on the disk.");
	tell();
	for (i = 0; i < there.n; i++) {
		wrong = need[i] == NOTHING ? NULL : prepare(i);
		if (wrong != NULL) {
			remove_all(at(NEW));
			return fail(wrong);
		}
	}
	if (nlines == 0) {
		/* Only the list is another one. */
		remove_all(at(NEW));
		if (!file_put(at(INDEX), there_file, there_size))
			return fail("The disk can't be written to.");
		now.state = "newest";
		tell();
		return 0;
	}
	f = fopen(at(NEW "/plan"), "w");
	/* What's new comes first, as others can need it, and what goes is last.
	 * Undoing it takes the other way. */
	for (w = 0; f != NULL && w < (int)(sizeof(turns) / sizeof(*turns)); w++)
		for (i = 0; i < nlines; i++)
			if (lines[i].what == turns[w])
				plan_write(f, &lines[i]);
	good = f != NULL && fflush(f) == 0 && fsync(fileno(f)) == 0;
	good = f != NULL && fclose(f) == 0 && good;
	/* Now the one before the last isn't needed any more. */
	good = good && file_put(at(NEW "/index"), there_file, there_size) &&
	    on_disk(at(NEW)) && remove_all(at("/boot/kernel.old")) &&
	    remove_all(at(OLD)) && mkdir(at(OLD), 0755) == 0;
	sync();
	if (!good || !step_set("ready"))
		return fail("The disk can't be written to.");
	now.state = "ready";
	now.done = now.size;
	tell();
	return 0;
}

/* ---- After the start ---- */

static void
run(const char *const *args)
{
	pid_t pid = fork();

	if (pid == 0) {
		execv(args[0], (char *const *)(uintptr_t)args);
		_exit(127);
	}
	if (pid > 0)
		waitpid(pid, NULL, 0);
}

/* Is there a line that starts with this name? */
static bool
has_line(const char *path, const char *name)
{
	char line[1024];
	size_t n = strlen(name);
	bool found = false;
	FILE *f = fopen(path, "r");

	while (f != NULL && !found && fgets(line, sizeof(line), f) != NULL)
		found = strncmp(line, name, n) == 0 && line[n] == ':';
	if (f != NULL)
		fclose(f);
	return found || f == NULL;
}

/* Users and groups that the system has now, but didn't before */
static void
accounts(void)
{
	char *part[7], *p;
	size_t i;
	int n;

	for (i = 0; i < here.naccounts; i++) {
		p = here.accounts[i];
		for (n = 0; n < 7 && (part[n] = strsep(&p, "\t")) != NULL; n++)
			;
		if (n == 3 && !has_line(at("/etc/group"), part[1]))
			run((const char *const[]){ "/usr/sbin/pw", "groupadd",
			    "-n", part[1], "-g", part[2], NULL });
		else if (n == 7 && !has_line(at("/etc/passwd"), part[1]))
			run((const char *const[]){ "/usr/sbin/pw", "useradd",
			    "-n", part[1], "-u", part[2], "-g", part[3], "-d",
			    part[4], "-s", part[5], "-c", part[6], "-w", "no",
			    NULL });
	}
}

/* /etc/rc.d/bryair_update runs this at every start. */
static int
started(void)
{
	const char *step = step_get();
	FILE *f;

	/* The first start with another version: some files are made from others,
	 * and a driver that isn't ours may not fit any more, so that's only a
	 * try again. */
	if ((strcmp(step, "trying") == 0 || strcmp(step, "undone") == 0) &&
	    below[0] == '\0') {
		accounts();
		run((const char *const[]){ "/usr/bin/cap_mkdb",
		    "/etc/login.conf", NULL });
		run((const char *const[]){ "/usr/sbin/services_mkdb", "-l",
		    "-q", "-o", "/var/db/services.db", "/etc/services",
		    NULL });
		run((const char *const[]){ "/usr/libexec/bryair/graphics",
		    "updated", NULL });
	}
	if (strcmp(step, "ready") == 0)
		now.state = "ready";
	else if (strcmp(step, "undone") == 0 || strcmp(step, "failed") == 0) {
		/* Not again by itself */
		f = fopen(at(UPDATES "/tried"), "r");
		if (f != NULL) {
			fclose(f);
			rename(at(UPDATES "/tried"), at(SKIP));
		}
	}
	tell();
	return 0;
}

static bool
skipped(void)
{
	FILE *f = fopen(at(SKIP), "r");
	long long which = 0;

	if (f == NULL)
		return false;
	if (fscanf(f, "%lld", &which) != 1)
		which = 0;
	fclose(f);
	return which == there.built;
}

static int
lock(void)
{
	int fd;

	mkdir(at(RUN), 0755);
	fd = open(at(RUN "/update.lock"), O_RDWR | O_CREAT | O_CLOEXEC |
	    O_NOFOLLOW, 0600);
	return fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0 ? fd : -1;
}

static int
usage(void)
{
	fprintf(stderr, "usage: update [check | get | undo | automatic yes|no]\n");
	return 2;
}

int
main(int argc, char **argv)
{
	const char *what;
	char built[32];
	int found;

	if (argc > 3 && strcmp(argv[1], "-r") == 0) {
		below = argv[2];
		argv += 2;
		argc -= 2;
	}
	what = argc > 1 ? argv[1] : "";
	tty = isatty(STDOUT_FILENO) != 0;
	signal(SIGPIPE, SIG_IGN);
	if (argc > 2 && strcmp(what, "automatic") != 0)
		return usage();
	if (geteuid() != 0 && below[0] == '\0') {
		fprintf(stderr, "update: only root can do this: root update\n");
		return 1;
	}
	conf_read();
#ifdef __FreeBSD__
#endif
	if (strcmp(what, "worked") == 0) {
		if (strcmp(step_get(), "trying") == 0)
			step_set("good");
		if (lock() >= 0) {
			here_read();
			tell();
		}
		return 0;
	}
	if (strcmp(what, "automatic") == 0) {
		if (argc != 3 || (strcmp(argv[2], "yes") != 0 && strcmp(
		    argv[2], "no") != 0))
			return usage();
		found = conf_automatic(strcmp(argv[2], "yes") == 0);
		if (found != 0 || lock() < 0)
			return found;
		here_read();
		if (strcmp(step_get(), "ready") == 0)
			now.state = "ready";
		tell();
		return 0;
	}
	if (lock() < 0) {
		fprintf(stderr, "update: it's being updated already\n");
		return 1;
	}
	here_read();
	if (strcmp(what, "started") == 0)
		return started();
	if (strcmp(what, "undo") == 0) {
		if (access(at(OLD "/plan"), F_OK) < 0)
			return fail("There is no version before this one.");
		if (!step_set("undo"))
			return fail("The disk can't be written to.");
		snprintf(built, sizeof(built), "%jd\n", (intmax_t)here.built);
		file_put(at(SKIP), built, strlen(built));
		tell();
		printf("The next start puts the version before back.\n");
		return 0;
	}
	if (strcmp(what, "") != 0 && strcmp(what, "check") != 0 && strcmp(what,
	    "get") != 0 && strcmp(what, "auto") != 0)
		return usage();
	if (strcmp(what, "auto") == 0 && (!automatic || strcmp(step_get(),
	    "ready") == 0))
		return 0;
	/* One that still has to show that it works can be undone, so that one
	 * is needed. */
	if (strcmp(step_get(), "trying") == 0 || strcmp(step_get(), "undo") ==
	    0)
		return strcmp(what, "auto") == 0 ? 0 : fail("The last update "
		    "has to show first that it works. Log in, and try it "
		    "later.");
	found = check();
	if (found == 1)
		printf("This is the newest version, from %s.\n",
		    date_of(here.built));
	if (found != 0)
		return found == 2;
	printf("There is a newer version, from %s.\n", date_of(there.built));
	if (strcmp(what, "check") == 0 || (strcmp(what, "auto") == 0 &&
	    skipped()))
		return 0;
	if (get() != 0)
		return 1;
	snprintf(built, sizeof(built), "%jd\n", (intmax_t)there.built);
	file_put(at(UPDATES "/tried"), built, strlen(built));
	if (strcmp(now.state, "ready") == 0)
		printf("%sIt's ready. The next start finishes it.\n", tty ?
		    "\r\033[K" : "");
	return 0;
}
