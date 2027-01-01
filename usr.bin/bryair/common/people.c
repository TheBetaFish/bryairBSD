/* SPDX-License-Identifier: 0BSD */
#include "people.h"

#include <sys/types.h>
#include <sys/endian.h>
#include <sys/file.h>
#include <sys/stat.h>

#include <ctype.h>
#include <db.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { BIGGEST = 64 << 20, FIELDS = 10 };

/* ---- A line ---- */

bool
line_empty(const char *line)
{
	line += strspn(line, " \t");
	return !*line || *line == '\n' || *line == '#';
}

const char *
name_problem(const char *name)
{
	size_t n = strlen(name);

	if (!n)
		return "there has to be a name";
	if (n > NAME_MOST)
		return "the name is too long";
	if (*name == '-')
		return "a name can't begin with \"-\"";
	for (size_t i = 0; i < n; i++) {
		unsigned char c = (unsigned char)name[i];

		/* Samba has names that end with "$". */
		if (c == '$' && i && i == n - 1)
			continue;
		if (c <= ' ' || c >= 127 || strchr(",:+&#%$^()!@~*?<>=|\\/\";'`",
		    c))
			return "there's a letter in the name that can't be in one";
	}
	return NULL;
}

bool
number_read(const char *text, uint32_t *n)
{
	unsigned long long all = 0;

	if (!*text)
		return false;
	for (; *text; text++) {
		if (!isdigit((unsigned char)*text))
			return false;
		all = all * 10 + (unsigned long long)(*text - '0');
		if (all > UINT32_MAX)
			return false;
	}
	*n = (uint32_t)all;
	return true;
}

const char *
person_read(char *line, struct person *p)
{
	static const unsigned bit[FIELDS] = { _PWF_NAME, _PWF_PASSWD, _PWF_UID,
	    _PWF_GID, _PWF_CLASS, _PWF_CHANGE, _PWF_EXPIRE, _PWF_GECOS,
	    _PWF_DIR, _PWF_SHELL };
	static const char *const wrong[FIELDS] = { [2] = "the user ID isn't a "
	    "number that can be one", [3] = "the group ID isn't a number that "
	    "can be one", [5] = "the time to change the password isn't a "
	    "number", [6] = "the time when it expires isn't a number" };
	char *field[FIELDS];
	const char *name, *problem;
	int n = 0;

	*p = (struct person){ 0 };
	line[strcspn(line, "\n")] = '\0';
	while (n < FIELDS && line)
		field[n++] = strsep(&line, ":");
	if (n < FIELDS || line)
		return "there have to be ten fields, with \":\" between them";
	uint32_t *const number[FIELDS] = { [2] = &p->uid, [3] = &p->gid,
	    [5] = &p->change, [6] = &p->expire };

	name = p->name = field[0];
	if (*name == '+' || *name == '-') {
		p->nis = true;
		name++;
		if (*name == '@')
			name++;
	}
	/* "+" alone is everyone. */
	if (strcmp(p->name, "+") && (problem = name_problem(name)))
		return problem;
	for (int i = 0; i < FIELDS; i++) {
		if (*field[i])
			p->has |= bit[i];
		if (number[i] && *field[i] ? !number_read(field[i], number[i]) :
		    (i == 2 || i == 3) && !p->nis && !*field[i])
			return wrong[i];
	}
	/* That's how the C library knows these. */
	if (p->name[0] == '+' && p->name[1])
		p->has &= ~(unsigned)_PWF_NAME;
	p->password = field[1];
	p->class = field[4];
	p->gecos = field[7];
	p->dir = field[8];
	p->shell = field[9];
	return NULL;
}

/* ---- Files ---- */

int
people_lock(const char *path, int seconds)
{
	struct stat mine, now;
	int fd;

	for (int i = 0;; i++) {
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) {
			warn("%s", path);
			return -1;
		}
		if (!flock(fd, LOCK_EX | LOCK_NB) && !fstat(fd, &mine) &&
		    !stat(path, &now) && mine.st_ino == now.st_ino &&
		    mine.st_dev == now.st_dev)
			return fd;
		close(fd);
		if (i >= seconds * 10) {
			warnx("someone else is changing the accounts just now. "
			    "Try again later");
			return -1;
		}
		usleep(100000);
	}
}

void
people_forget(char *text, size_t size)
{
	if (text)
		explicit_bzero(text, size);
	free(text);
}

char *
people_read(int fd, size_t *size)
{
	struct stat st;
	char *text;
	ssize_t n;

	*size = 0;
	if (fstat(fd, &st))
		return NULL;
	if (!S_ISREG(st.st_mode) || st.st_size > BIGGEST) {
		errno = EFTYPE;
		return NULL;
	}
	if (!(text = malloc((size_t)st.st_size + 1)))
		return NULL;
	while (*size < (size_t)st.st_size && (n = pread(fd, text + *size,
	    (size_t)st.st_size - *size, (off_t)*size)) != 0) {
		if (n < 0) {
			people_forget(text, (size_t)st.st_size);
			return NULL;
		}
		*size += (size_t)n;
	}
	text[*size] = '\0';
	if (strlen(text) != *size) {
		people_forget(text, *size);
		errno = EFTYPE;
		return NULL;
	}
	return text;
}

/* New files begin under another name, next to the one that they'll replace. */
struct fresh {
	char path[PATH_MAX], temporary[PATH_MAX];
};

static int
fresh_open(struct fresh *f, const char *dir, const char *name)
{
	int fd;

	*f->temporary = '\0';
	if ((size_t)snprintf(f->path, sizeof(f->path), "%s%s%s", dir,
	    *dir ? "/" : "", name) + 8 > sizeof(f->path)) {
		errno = ENAMETOOLONG;
		warn("%s", dir);
		return -1;
	}
	snprintf(f->temporary, sizeof(f->temporary), "%s.XXXXXX", f->path);
	if ((fd = mkostemp(f->temporary, O_CLOEXEC)) < 0) {
		warn("%s", f->temporary);
		*f->temporary = '\0';
	}
	return fd;
}

static void
fresh_remove(struct fresh *f)
{
	if (*f->temporary)
		(void)unlink(f->temporary);
	*f->temporary = '\0';
}

/* All of it is on the disk, and belongs to root. */
static bool
fresh_finish(struct fresh *f, int fd, mode_t mode)
{
	if ((!geteuid() && fchown(fd, 0, 0)) || fchmod(fd, mode) || fsync(fd)) {
		warn("%s", f->temporary);
		return false;
	}
	return true;
}

static bool
fresh_install(struct fresh *f)
{
	if (rename(f->temporary, f->path)) {
		warn("%s", f->path);
		return false;
	}
	*f->temporary = '\0';
	return true;
}

static bool
write_all(int fd, const char *text, size_t size)
{
	ssize_t n;

	for (; size; text += n, size -= (size_t)n)
		if ((n = write(fd, text, size)) < 0)
			return false;
	return true;
}

static bool
fresh_text(struct fresh *f, const char *dir, const char *name,
    const char *text, size_t size, mode_t mode)
{
	int fd = fresh_open(f, dir, name);
	bool ok;

	if (fd < 0)
		return false;
	if (!(ok = write_all(fd, text, size)))
		warn("%s", f->temporary);
	ok = ok && fresh_finish(f, fd, mode);
	close(fd);
	return ok;
}

/* Halfway is the worst place to stop. */
static void
hold_signals(sigset_t *before)
{
	sigset_t most;

	sigfillset(&most);
	sigprocmask(SIG_BLOCK, &most, before);
}

bool
people_replace(const char *path, const char *text, size_t size, mode_t mode)
{
	struct fresh f;
	sigset_t before;
	bool ok;

	hold_signals(&before);
	ok = fresh_text(&f, "", path, text, size, mode) && fresh_install(&f);
	fresh_remove(&f);
	sigprocmask(SIG_SETMASK, &before, NULL);
	return ok;
}

/* ---- The databases ---- */

/* One for everybody, and one with the passwords, which only root can read */
struct base {
	struct fresh file;
	DB *db;
};

static bool
base_open(struct base *b, const char *dir, const char *name, unsigned cache)
{
	/* The order of bytes is the same on every kind of computer. */
	const HASHINFO how = { .bsize = 4096, .ffactor = 32, .nelem = 256,
	    .cachesize = (cache ? cache : 2) << 20, .lorder = BIG_ENDIAN };
	int fd = fresh_open(&b->file, dir, name);

	if (fd < 0)
		return false;
	close(fd);
	if (!(b->db = dbopen(b->file.temporary, O_RDWR | O_TRUNC | O_EXLOCK,
	    0600, DB_HASH, &how)))
		warn("%s", b->file.temporary);
	return b->db != NULL;
}

static bool
base_close(struct base *b, mode_t mode)
{
	bool ok;
	int fd;

	ok = !b->db->close(b->db);
	b->db = NULL;
	if (!ok || (fd = open(b->file.temporary, O_RDWR | O_CLOEXEC)) < 0) {
		warn("%s", b->file.temporary);
		return false;
	}
	ok = fresh_finish(&b->file, fd, mode);
	close(fd);
	return ok;
}

static bool
base_put(struct base *b, char tag, const void *key, size_t n, const void *value,
    size_t size)
{
	unsigned char room[1 + NAME_MOST + 2];
	DBT k = { .data = room, .size = n + 1 }, v = { .size = size };
	void *copy;
	int r;

	if (n >= sizeof(room)) {
		errno = EINVAL;
		return false;
	}
	room[0] = _PW_VERSIONED(tag, _PWD_CURRENT_VERSION);
	memcpy(room + 1, key, n);
	if (!(copy = malloc(size)))
		return false;
	memcpy(copy, value, size);
	v.data = copy;
	/* The first line of a name or an ID is the one that counts. */
	r = b->db->put(b->db, &k, &v, R_NOOVERWRITE);
	explicit_bzero(copy, size);
	free(copy);
	return r >= 0;
}

/* Texts with a zero after each, and numbers with the high byte first */
static void *
record(const struct person *p, const char *password, size_t *size)
{
	const char *const before[] = { p->name, password }, *const after[] = {
	    p->class, p->gecos, p->dir, p->shell };
	size_t most = 5 * 4;
	char *all, *to;

	for (size_t i = 0; i < nitems(before); i++)
		most += strlen(before[i]) + 1;
	for (size_t i = 0; i < nitems(after); i++)
		most += strlen(after[i]) + 1;
	if (!(all = to = malloc(most)))
		return NULL;
	for (size_t i = 0; i < nitems(before); i++)
		to = stpcpy(to, before[i]) + 1;
	be32enc(to, p->uid);
	be32enc(to + 4, p->gid);
	be32enc(to + 8, p->change);
	to += 12;
	for (size_t i = 0; i < nitems(after); i++)
		to = stpcpy(to, after[i]) + 1;
	be32enc(to, p->expire);
	be32enc(to + 4, p->has);
	*size = most;
	return all;
}

static bool
add(struct base *b, const struct person *p, const char *password,
    uint32_t line, uint32_t nis)
{
	unsigned char n[4];
	size_t size;
	void *value = record(p, password, &size);
	bool ok = value && base_put(b, _PW_KEYBYNAME, p->name, strlen(p->name),
	    value, size);

	be32enc(n, line);
	ok = ok && base_put(b, _PW_KEYBYNUM, n, 4, value, size);
	be32enc(n, p->uid);
	if (p->has & _PWF_UID)
		ok = ok && base_put(b, _PW_KEYBYUID, n, 4, value, size);
	be32enc(n, nis);
	if (nis)
		ok = ok && base_put(b, _PW_KEYYPBYNUM, n, 4, value, size);
	if (!ok)
		warn("%s", b->file.temporary);
	if (value)
		explicit_bzero(value, size);
	free(value);
	return ok;
}

static bool
base_end(struct base *b, bool nis)
{
	DBT key = { .data = __DECONST(void *, _PWD_VERSION_KEY),
	    .size = sizeof(_PWD_VERSION_KEY) - 1 };
	unsigned char version = _PWD_CURRENT_VERSION;
	DBT value = { .data = &version, .size = 1 };

	/* What's in there doesn't matter. */
	if (b->db->put(b->db, &key, &value, 0) || (nis && !base_put(b,
	    _PW_KEYYPENABLED, "", 0, "\3", 1))) {
		warn("%s", b->file.temporary);
		return false;
	}
	return true;
}

/* ---- All together ---- */

typedef bool visit(void *with, const struct person *p, uint32_t line);

static bool
each(const char *called, const char *text, visit *v, void *with)
{
	size_t n = 0, room = 0;
	bool ok = true;
	char *line = NULL;
	uint32_t entry = 0;

	for (unsigned number = 1; ok && *text; number++, text += n) {
		struct person p;
		const char *problem;

		n = strcspn(text, "\n");
		n += text[n] == '\n';
		if (n + 1 > room) {
			people_forget(line, room);
			if (!(line = malloc(room = n + 256))) {
				warn(NULL);
				return false;
			}
		}
		memcpy(line, text, n);
		line[n] = '\0';
		if (line_empty(line))
			continue;
		if ((problem = person_read(line, &p))) {
			warnx("%s, line %u: %s", called, number, problem);
			ok = false;
		} else if (v)
			ok = v(with, &p, ++entry);
	}
	people_forget(line, room);
	return ok;
}

bool
people_check(const char *called, const char *text, size_t size)
{
	(void)size;
	return each(called, text, NULL, NULL);
}

struct making {
	struct base open, secret;
	FILE *passwd;
	uint32_t nis;
};

static bool
make_one(void *with, const struct person *p, uint32_t line)
{
	struct making *m = with;
	uint32_t nis = p->nis ? ++m->nis : 0;

	if (m->passwd) {
		fprintf(m->passwd, "%s:*:", p->name);
		if (p->has & _PWF_UID)
			fprintf(m->passwd, "%u", p->uid);
		fputc(':', m->passwd);
		if (p->has & _PWF_GID)
			fprintf(m->passwd, "%u", p->gid);
		fprintf(m->passwd, ":%s:%s:%s\n", p->gecos, p->dir, p->shell);
	}
	return add(&m->open, p, "*", line, nis) &&
	    add(&m->secret, p, p->password, line, nis);
}

static bool
make_passwd(struct making *m, struct fresh *f, const char *dir)
{
	int fd = fresh_open(f, dir, _PASSWD);

	if (fd < 0)
		return false;
	if (!(m->passwd = fdopen(fd, "w"))) {
		warn(NULL);
		close(fd);
	}
	return m->passwd != NULL;
}

/* The file that was given becomes master.passwd by getting its name. */
static bool
take(const struct people_install *how, struct fresh *master)
{
	struct stat st, there;
	int fd = open(how->from, O_RDWR | O_CLOEXEC);
	bool ok;

	if (fd < 0 || fstat(fd, &st) || stat(how->dir, &there)) {
		warn("%s", how->from);
		if (fd >= 0)
			close(fd);
		return false;
	}
	if (st.st_dev != there.st_dev) {
		warnx("%s has to be on the same disk as %s", how->from,
		    how->dir);
		close(fd);
		return false;
	}
	snprintf(master->path, sizeof(master->path), "%s/%s", how->dir,
	    _MASTERPASSWD);
	strlcpy(master->temporary, how->from, sizeof(master->temporary));
	ok = fresh_finish(master, fd, 0600);
	close(fd);
	return ok;
}

bool
people_install(const struct people_install *how, const char *text, size_t size)
{
	struct making m = { 0 };
	struct fresh passwd = { 0 }, master = { 0 };
	sigset_t before;
	bool ok;

	if (!people_check(how->called, text, size))
		return false;
	hold_signals(&before);
	ok = base_open(&m.open, how->dir, _MP_DB, how->cache) &&
	    base_open(&m.secret, how->dir, _SMP_DB, how->cache) &&
	    (!how->passwd || make_passwd(&m, &passwd, how->dir)) &&
	    each(how->called, text, make_one, &m) &&
	    base_end(&m.open, m.nis > 0) && base_end(&m.secret, m.nis > 0);
	if (m.open.db)
		ok = base_close(&m.open, 0644) && ok;
	if (m.secret.db)
		ok = base_close(&m.secret, 0600) && ok;
	if (m.passwd) {
		if (fflush(m.passwd) || ferror(m.passwd)) {
			warn("%s", passwd.temporary);
			ok = false;
		}
		ok = ok && fresh_finish(&passwd, fileno(m.passwd), 0644);
		fclose(m.passwd);
	}
	ok = ok && (how->from ? take(how, &master) : fresh_text(&master,
	    how->dir, _MASTERPASSWD, text, size, 0600));
	/* Nothing has changed until here, and now nothing should fail any more. */
	ok = ok && fresh_install(&m.secret.file) && fresh_install(&m.open.file) &&
	    (!how->passwd || fresh_install(&passwd)) && fresh_install(&master);
	fresh_remove(&m.secret.file);
	fresh_remove(&m.open.file);
	fresh_remove(&passwd);
	if (!how->from)
		fresh_remove(&master);
	sigprocmask(SIG_SETMASK, &before, NULL);
	return ok;
}
