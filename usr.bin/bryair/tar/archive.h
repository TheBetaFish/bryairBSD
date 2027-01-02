/* SPDX-License-Identifier: 0BSD */
/* What's in archives, whatever their format is */
#ifndef ARCHIVE_H
#define ARCHIVE_H

#include <sys/stat.h>

#include <stdio.h>

#include "flow.h"

struct stamp {
	int64_t s;
	int32_t ns;
	bool set;
};

/* A piece of data about a file that has a name: an extended attribute */
struct note {
	char *name;
	uint8_t *p;
	size_t n;
	struct note *next;
};

struct piece {
	uint64_t at, n;
};

enum { ACL_ACCESS, ACL_DEFAULT, ACL_NFS4, ACL_KINDS };

struct entry {
	char *path;
	char *link;			/* Where a link leads */
	bool hard;			/* It's another name for link. */
	bool secret;			/* It needs a password. */
	bool has_size;
	mode_t mode;			/* With its kind */
	uint64_t size;
	int64_t uid, gid;
	char *uname, *gname;
	struct stamp mtime, atime, ctime, btime;
	uint32_t major, minor;		/* Of a device */
	uint64_t dev, ino;
	uint64_t links;
	char *fflags, *acl[ACL_KINDS];
	struct note *notes;
	struct piece *pieces;		/* Where there's data, if not everywhere */
	size_t piece_count;
	uint64_t packed;		/* In a zip file */
	const char *method;
	uint32_t crc;
};

void entry_clear(struct entry *e);
void entry_note(struct entry *e, const char *name, const void *p, size_t n);
void set_text(char **to, const char *s);	/* NULL takes it away. */

/* A value for each text */
struct table {
	struct slot {
		char *key;
		uint64_t n;
		char *s;
	} *slot;
	size_t count, room;
};
/* Finds it, or makes one with zeros. It can move when there are more. */
struct slot *table_at(struct table *t, const char *key);
void table_clear(struct table *t);

static inline bool
has_data(const struct entry *e)
{
	return S_ISREG(e->mode) && e->size && !(e->hard && !e->has_size);
}

/* ---- Reading ---- */

struct reader {
	const char *format;
	struct in *in;
	const char *error;
	void *state;
	uint64_t end;			/* Where more could be added, or 0 */

	int (*next)(struct reader *, struct entry *);	/* 1, 0 at the end, or -1 */
	/* The next part of the data, and where it belongs. Returns 0 at the end. */
	ssize_t (*data)(struct reader *, const uint8_t **p, uint64_t *at);
	void (*close)(struct reader *);
};

/* Finds out the format. If raw, anything else is a file called "data". */
struct reader *reader_open(struct in *in, bool raw);
void reader_close(struct reader *r);

/* Each returns whether it's this one, and sets up the rest of r if so. */
bool tar_open(struct reader *r);
bool cpio_open(struct reader *r);
bool zip_open(struct reader *r);
bool seven_open(struct reader *r);
bool iso_open(struct reader *r);
bool ar_open(struct reader *r);
bool mtree_open(struct reader *r);

/* ---- Writing ---- */

struct writer {
	struct out *out;
	const char *kind;		/* Of its format, of which there can be more */
	void *state;

	/* After an entry come exactly as many bytes as it has, and then end. Returns
	 * false, after a complaint, if the format can't have this one. */
	bool (*entry)(struct writer *, struct entry *);
	void (*data)(struct writer *, const uint8_t *p, size_t n);
	void (*end)(struct writer *);
	void (*close)(struct writer *);
	bool sparse;			/* It can leave out holes, */
	bool links;			/* have more names for one file, */
	bool each;			/* and wants its data with each of them. */
};

struct writer *writer_open(struct out *out, const char *format);
void writer_close(struct writer *w);
void tar_make(struct writer *w);
void cpio_make(struct writer *w);
void zip_make(struct writer *w);
void seven_make(struct writer *w);
void ar_make(struct writer *w);

/* ---- What was asked for ---- */

extern struct settings {
	bool ignore_zeros;
	const char *password;
	char *(*ask)(const char *path);	/* For one, if there is none */
	const char *charset;		/* Of names that don't say theirs */
	int level;			/* -1 if it wasn't said */
	int threads;
	bool store;			/* Zip files with nothing packed */
	const char *seal;		/* "zipcrypt", "aes128", or "aes256" */
	const char *pack;		/* How 7z files are packed */
	bool no_time;			/* None in gzip files */
	bool no_rock, no_joliet;
} set;

/* What zip files are sealed with: PKWARE's old way, and WinZip's */
struct aes;
void old_start(uint32_t k[3], const char *word);
void old_seal(uint32_t k[3], uint8_t *p, size_t n);
void aes_mask(const struct aes *a, uint8_t count[16], uint8_t mask[16], int *used,
    uint8_t *p, size_t n);

/* In UTF-8. Returns a new one. */
char *to_utf8(const char *s, size_t n, const char *charset);

/* ---- Files on the disk ---- */

struct walk {
	bool follow_first, follow, recurse, one_disk, nodump, holes, keep_atime;
	bool notes, acls, fflags, links, each;
	/* NOT leaves out all that's below it, too. */
	enum want { NOT, WANTED, ONLY_BELOW } (*want)(const char *path,
	    const struct stat *st);
	/* r has its data. */
	void (*file)(struct entry *e, struct reader *r);

	struct table known;		/* Files with more than one name */
	struct table users, groups;
};
void walk(struct walk *w, const char *path);
/* Complains about files that have names elsewhere. */
void walk_missing(const struct walk *w);

struct extract {
	bool modes, owners, times, notes, acls, fflags;
	bool numeric;			/* Names of owners don't matter. */
	bool keep, keep_newer;		/* What's there already */
	bool unlink, secure, holes, safe, clear;
	bool no_folders;		/* Don't make what's missing above it. */
	mode_t mask;

	int base;			/* Where all of it goes: AT_FDCWD, or a folder */
	const char *source;		/* Make a link to this file instead of a copy. */

	int folder;			/* The last one that was used */
	char *folder_path;
	struct late *late;		/* What's done to folders at the end */
	size_t late_count;
	struct table made, users, groups;
};
/* path is without a / in front. Returns NULL, or what went wrong. */
const char *extract(struct extract *x, struct entry *e, struct reader *r);
void extract_end(struct extract *x);
/* Takes / away from the start, and says so once. */
char *path_inside(const char *path);

/* What only this system has: flags, lists of who may do what, and attributes */
void marks_read(int fd, const struct stat *st, struct entry *e, const struct walk *w);
const char *marks_write(int fd, const struct entry *e, const struct extract *x);
const char *flags_write(int fd, int folder, const char *name, const char *flags);
void flags_clear(int folder, const char *name);
bool flags_nodump(const struct stat *st);
struct stamp birth_time(const struct stat *st);

/* ---- For all programs ---- */

/* Writes an entry, with all of its data. */
void put_entry(struct writer *w, struct entry *e, struct reader *r);
/* Writes only the data, to a file that's open. Returns false after a complaint. */
bool put_data(int fd, const struct entry *e, struct reader *r);

/* Patterns as a shell has them, where * can be any number of folders */
bool matches(const char *pattern, const char *path, bool anywhere);

/* For the terminal: nothing in it can do anything to that. Returns a new one. */
char *safe(const char *s);
void show_long(FILE *f, const struct entry *e, bool numeric, bool wide);
/* Times in many forms. Returns false if it isn't one. */
bool time_read(const char *s, struct stamp *t);

/* Goes through the words of a command. */
struct option {
	const char *name;
	int id;				/* or the letter that's the same */
	bool value;
};
struct words {
	char **argv;
	const char *letters;		/* as getopt(3) has them */
	const struct option *options;	/* The last has no name. */
	char *value, *rest, *bundled;
	bool is_bundled;
};
int words_next(struct words *w);	/* -1 at the end, and '?' for unknown ones */

/* What to pack with: from "gz" and such. Returns false for what isn't known. */
bool pack_known(const char *kind);
struct out *pack_open(struct out *to, const char *kind);
/* "gzip:compression-level=9,!timestamp" */
void options_read(const char *s);

char *ask_password(const char *path);
char *ask_line(const char *question);

int tar_main(int argc, char **argv);
int cpio_main(int argc, char **argv);
int unzip_main(int argc, char **argv);
int cat_main(int argc, char **argv);

#endif
