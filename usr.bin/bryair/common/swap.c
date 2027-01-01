/* SPDX-License-Identifier: 0BSD */
/* See swap.h. */
#include <sys/stat.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "swap.h"

const char *below = "";

const char *
at(const char *format, ...)
{
	static char room[8][PATH_MAX];
	static int next;
	char *to = room[next++ % 8];
	size_t n = strlen(below);
	va_list list;
	int more;

	if (n >= PATH_MAX)
		n = 0;
	memcpy(to, below, n);
	va_start(list, format);
	more = vsnprintf(to + n, PATH_MAX - n, format, list);
	va_end(list);
	/* One that's cut off would be another file. */
	if (more < 0 || (size_t)more >= PATH_MAX - n)
		strcpy(to, "/nonexistent/too-long");
	return to;
}

static const char *const words[] = { [PUT] = "put", [ADD] = "add",
    [GONE] = "gone", [FOLDER] = "folder" };

bool
plan_read(FILE *f, struct line *l)
{
	char line[PATH_MAX + 128], word[16];
	int used = 0;
	size_t i, n;

	if (fgets(line, sizeof(line), f) == NULL)
		return false;
	n = strlen(line);
	if (n < 2 || line[n - 1] != '\n')
		return false;
	line[n - 1] = '\0';
	if (sscanf(line, "%15s %o %u %u %lx %lx %n", word, &l->mode, &l->uid,
	    &l->gid, &l->flags, &l->before, &used) != 6 || used == 0 ||
	    line[used] != '/' || strlen(line + used) >= sizeof(l->path))
		return false;
	strcpy(l->path, line + used);
	for (i = 0; i < sizeof(words) / sizeof(*words); i++)
		if (strcmp(word, words[i]) == 0) {
			l->what = i;
			return true;
		}
	return false;
}

void
plan_write(FILE *f, const struct line *l)
{
	fprintf(f, "%s %o %u %u %lx %lx %s\n", words[l->what], l->mode, l->uid,
	    l->gid, l->flags, l->before, l->path);
}

const char *
step_get(void)
{
	static char word[16];
	FILE *f = fopen(at(STEP), "r");

	word[0] = '\0';
	if (f != NULL) {
		if (fscanf(f, "%15s", word) != 1)
			word[0] = '\0';
		fclose(f);
	}
	return word;
}

bool
step_set(const char *step)
{
	FILE *f = fopen(at(STEP ".new"), "w");
	bool good;

	if (f == NULL)
		return false;
	/* The loader writes over this, and it can't make a file longer. */
	good = fprintf(f, "%-8s0\n%40s\n", step, "") > 0 && fflush(f) == 0 &&
	    fsync(fileno(f)) == 0;
	good = fclose(f) == 0 && good;
	return good && rename(at(STEP ".new"), at(STEP)) == 0 &&
	    on_disk(at(UPDATES));
}

bool
folders_for(const char *path)
{
	char part[PATH_MAX];
	char *p;

	if (strlen(path) >= sizeof(part))
		return false;
	strcpy(part, path);
	for (p = strchr(part + 1, '/'); p != NULL; p = strchr(p + 1, '/')) {
		*p = '\0';
		if (mkdir(part, 0755) < 0 && errno != EEXIST && errno !=
		    EISDIR && errno != EROFS)
			return false;
		*p = '/';
	}
	return true;
}

bool
flags_set(const char *path, unsigned long flags)
{
#ifdef __FreeBSD__
	return lchflags(path, flags) == 0;
#else
	(void)path;
	(void)flags;
	return true;
#endif
}

bool
remove_all(const char *path)
{
	char inside[PATH_MAX];
	struct dirent *e;
	struct stat st;
	bool good = true;
	DIR *d;

	if (lstat(path, &st) < 0)
		return errno == ENOENT;
#ifdef __FreeBSD__
	if (st.st_flags != 0) {
		/* It can have another name, and be the system's there. */
		int fd = S_ISREG(st.st_mode) ? open(path, O_RDONLY |
		    O_NOFOLLOW) : -1;

		if (!flags_set(path, 0)) {
			if (fd >= 0)
				close(fd);
			return false;
		}
		if (fd >= 0) {
			good = unlink(path) == 0;
			if (st.st_nlink > 1)
				fchflags(fd, st.st_flags);
			close(fd);
			return good;
		}
	}
#endif
	if (!S_ISDIR(st.st_mode))
		return unlink(path) == 0;
	d = opendir(path);
	if (d == NULL)
		return false;
	while ((e = readdir(d)) != NULL) {
		if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
			continue;
		if (snprintf(inside, sizeof(inside), "%s/%s", path,
		    e->d_name) >= (int)sizeof(inside) || !remove_all(inside))
			good = false;
	}
	closedir(d);
	return rmdir(path) == 0 && good;
}

bool
on_disk(const char *path)
{
	int fd = open(path, O_RDONLY | O_NOFOLLOW);
	bool good = fd >= 0 && fsync(fd) == 0;

	if (fd >= 0)
		close(fd);
	return good;
}
