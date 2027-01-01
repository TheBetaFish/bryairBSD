/* SPDX-License-Identifier: 0BSD */
/* See index.h. */
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base.h"
#include "index.h"
#include "sign.h"

enum { MOST = 256 << 20 };

int
index_signed(const void *file, size_t size, const char *folder)
{
	const uint8_t *p = file;
	char path[PATH_MAX], text[4096];
	uint8_t key[KEY_SIZE];
	int found = -1;
	struct dirent *e;
	DIR *d = opendir(folder);

	while (d != NULL && found != 1 && (e = readdir(d)) != NULL) {
		size_t n = strlen(e->d_name);
		FILE *f;

		if (n < 5 || strcmp(e->d_name + n - 4, ".pub") != 0 ||
		    snprintf(path, sizeof(path), "%s/%s", folder, e->d_name) >=
		    (int)sizeof(path) || (f = fopen(path, "r")) == NULL)
			continue;
		n = fread(text, 1, sizeof(text) - 1, f);
		text[n] = '\0';
		fclose(f);
		if (!key_read(text, false, key))
			continue;
		found = size > SIGN_SIZE && sign_fits(key, p + SIGN_SIZE, size -
		    SIGN_SIZE, p) ? 1 : 0;
	}
	if (d != NULL)
		closedir(d);
	return found;
}

static char *
unpack(const void *from, size_t size)
{
	struct buf to = { 0 };

	if (inflate(from, size, INFLATE_GZIP, &to, MOST) && strlen(to.p) ==
	    to.n)
		return to.p;
	buf_free(&to);
	return NULL;
}

/* It starts at the top, and can't get out of there. */
static bool
path_fits(const char *p)
{
	if (p[0] != '/' || strlen(p) > PATH_MAX - 64)
		return false;
	for (; *p != '\0'; p++)
		if ((unsigned char)*p < ' ' || (p[0] == '/' && (p[1] == '/' ||
		    p[1] == '\0' || (p[1] == '.' && (p[2] == '/' || p[2] ==
		    '\0' || (p[2] == '.' && (p[3] == '/' || p[3] ==
		    '\0')))))))
			return false;
	return true;
}

static bool
sum_read(const char *s, uint8_t *sum)
{
	unsigned byte;
	int i;

	if (strlen(s) != 64)
		return false;
	for (i = 0; i < 32; i++) {
		if (sscanf(s + 2 * i, "%2x", &byte) != 1)
			return false;
		sum[i] = byte;
	}
	return true;
}

/* What people have their own settings in */
static bool
is_own(const char *path)
{
	static const char *const places[] = { "/etc/", "/boot/loader.conf",
	    "/boot/device.hints", "/root/", "/var/", "/usr/local/" };
	size_t i;

	for (i = 0; i < sizeof(places) / sizeof(*places); i++)
		if (strncmp(path, places[i], strlen(places[i])) == 0)
			return true;
	return false;
}

static bool
entry_read(struct entry *e, char *line)
{
	char *part[11];
	int n = 0, want;

	while (n < 11 && (part[n] = strsep(&line, "\t")) != NULL)
		n++;
	want = part[0][0] == 'h' || part[0][0] == 'l' ? 11 : 10;
	if (n != want || line != NULL || part[0][1] != '\0' ||
	    strchr("fhld", part[0][0]) == NULL || !path_fits(part[9]))
		return false;
	*e = (struct entry){ .kind = part[0][0],
	    .mode = strtoul(part[1], NULL, 8) & 07777,
	    .uid = strtoul(part[2], NULL, 10),
	    .gid = strtoul(part[3], NULL, 10),
	    .flags = strtoul(part[4], NULL, 16),
	    .size = strtoull(part[5], NULL, 10),
	    .where = strtoull(part[7], NULL, 10),
	    .packed = strtoull(part[8], NULL, 10),
	    .path = part[9], .to = n == 11 ? part[10] : NULL,
	    .own = is_own(part[9]) };
	if (e->kind == 'h' && !path_fits(e->to))
		return false;
	return e->kind == 'l' || e->kind == 'd' || sum_read(part[6], e->sum);
}

static int
compare(const void *a, const void *b)
{
	const struct entry *const *x = a, *const *y = b;

	return strcmp((*x)->path, (*y)->path);
}

const char *
index_read(struct index *x, const void *file, size_t size)
{
	char *p, *line;
	size_t lines = 0, i;
	int version = 0, used = 0;
	long long built;

	*x = (struct index){ 0 };
	if (size <= SIGN_SIZE || (x->text = unpack((const char *)file +
	    SIGN_SIZE, size - SIGN_SIZE)) == NULL)
		return "The list of files is damaged.";
	for (p = x->text; *p != '\0'; p++)
		lines += *p == '\n';
	x->e = calloc(lines + 1, sizeof(*x->e));
	x->by_path = calloc(lines + 1, sizeof(*x->by_path));
	x->accounts = calloc(lines + 1, sizeof(*x->accounts));
	p = x->text;
	line = strsep(&p, "\n");
	if (x->e == NULL || x->by_path == NULL || x->accounts == NULL ||
	    sscanf(line, "bryairBSD %d %lld %n", &version, &built, &used) < 2 ||
	    used == 0)
		goto bad;
	if (version != 1)
		return "This version is too old to understand the newest one.";
	x->built = built;
	x->name = line + used;
	while ((line = strsep(&p, "\n")) != NULL && line[0] != '\0') {
		if (line[0] == 'u' || line[0] == 'g')
			x->accounts[x->naccounts++] = line;
		else if (entry_read(&x->e[x->n], line)) {
			x->by_path[x->n] = &x->e[x->n];
			x->n++;
		} else
			goto bad;
	}
	qsort(x->by_path, x->n, sizeof(*x->by_path), compare);
	for (i = 1; i < x->n; i++)
		if (strcmp(x->by_path[i - 1]->path, x->by_path[i]->path) == 0)
			goto bad;
	if (x->n > 0)
		return NULL;
bad:
	index_free(x);
	return "The list of files makes no sense.";
}

void
index_free(struct index *x)
{
	free(x->e);
	free(x->by_path);
	free(x->accounts);
	free(x->text);
	*x = (struct index){ 0 };
}

struct entry *
index_find(const struct index *x, const char *path)
{
	size_t low = 0, high = x->n, middle;
	int way;

	while (low < high) {
		middle = (low + high) / 2;
		way = strcmp(path, x->by_path[middle]->path);
		if (way == 0)
			return x->by_path[middle];
		if (way < 0)
			high = middle;
		else
			low = middle + 1;
	}
	return NULL;
}
