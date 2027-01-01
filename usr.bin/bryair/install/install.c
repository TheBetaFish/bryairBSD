/* SPDX-License-Identifier: 0BSD */
/*
 * install: get apps. "install firefox" is all it takes.
 *
 * Where they come from is up to a small program, called a source, which the
 * settings choose. The one for FreeBSD's packages, pkg, comes with the system.
 *
 * Another install has been here for decades, which copies files, and which most
 * makefiles use. What's meant for that goes to that.
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <ctype.h>
#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define COPIER "/usr/libexec/bryair/install-files"
#define BOX "/usr/libexec/bryair/box"
#define SOURCES "/usr/libexec/bryair/sources"
#define MORE_SOURCES "/etc/install.d"
#define SETTINGS "/etc/install.conf"

enum { ADD, REMOVE, UPDATE, FIND };

static char source[MAXPATHLEN], source_name[64] = "pkg";
static char home[MAXPATHLEN];
static int everyone, sure;

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: install [-ay] [-w source] app ...\n"
	    "       install -r [-ay] [-w source] app ...   remove them\n"
	    "       install -u [-ay] [-w source]           update all apps\n"
	    "       install -q [-w source] word            look for apps\n"
	    "       install                                 list your apps\n"
	    "To copy files, see install-files(1).\n");
	exit(64);
}

static int
is_name(const char *s)
{
	if (!isalnum((unsigned char)*s) || strlen(s) > 64)
		return 0;
	for (; *s; s++)
		if (!isalnum((unsigned char)*s) && !strchr("._+-", *s))
			return 0;
	return 1;
}

/* Whether this is meant for the install that copies files */
static int
for_files(int argc, char **argv)
{
	int names = 0, ours = 0, i;
	const char *first = NULL;
	struct stat st;

	for (i = 1; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
		if (!strcmp(argv[i], "--"))
			return 1;
		for (const char *p = argv[i] + 1; *p; p++) {
			if (!strchr("aqruwy", *p))
				return 1;
			ours = 1;
			if (*p == 'w') {
				if (!p[1])
					i++;
				break;
			}
		}
	}
	for (; i < argc; i++) {
		if (!is_name(argv[i]))
			return !ours;
		if (!names++)
			first = argv[i];
	}
	if (ours)
		return 0;
	/* Two names could be a file and what its copy is called. */
	return !isatty(STDIN_FILENO) || (names > 1 && !stat(first, &st));
}

static void
read_settings(const char *path)
{
	FILE *f = fopen(path, "re");
	char line[512], *key, *value;

	while (f && fgets(line, sizeof(line), f)) {
		line[strcspn(line, "#\n")] = '\0';
		if (!(value = strchr(line, '=')))
			continue;
		*value++ = '\0';
		key = line + strspn(line, " \t");
		key[strcspn(key, " \t")] = '\0';
		value += strspn(value, " \t");
		value[strcspn(value, " \t")] = '\0';
		if (!strcmp(key, "with"))
			strlcpy(source_name, value, sizeof(source_name));
		else
			warnx("%s: \"%s\" is unknown", path, key);
	}
	if (f)
		fclose(f);
}

static void
find_source(void)
{
	static const char *const in[] = { SOURCES, MORE_SOURCES };

	if (!is_name(source_name))
		errx(1, "%s: this can't be a source's name", source_name);
	for (size_t i = 0; i < nitems(in); i++) {
		snprintf(source, sizeof(source), "%s/%s", in[i], source_name);
		if (!access(source, X_OK))
			return;
	}
	errx(1, "there's no source called %s, in " SOURCES " or " MORE_SOURCES,
	    source_name);
}

/* What it takes to start the source: in a box, or as root for everyone */
static char **
command(const char *verb, char **names, int as_root)
{
	size_t n = 0, k = 0;
	char **v;

	while (names && names[n])
		n++;
	if (!(v = calloc(n + 8, sizeof(*v))))
		err(1, NULL);
	if (!everyone) {
		v[k++] = __DECONST(char *, BOX);
		v[k++] = __DECONST(char *, "-i");
		v[k++] = source_name;
	} else if (as_root && geteuid())
		v[k++] = __DECONST(char *, "/usr/bin/root");
	v[k++] = source;
	v[k++] = __DECONST(char *, verb);
	for (size_t i = 0; i < n; i++)
		v[k++] = names[i];
	return v;
}

static pid_t
start(char **v, int out)
{
	pid_t pid = fork();

	if (pid < 0)
		err(1, "fork");
	if (!pid) {
		if (out >= 0)
			dup2(out, STDOUT_FILENO);
		execv(*v, v);
		err(127, "%s", *v);
	}
	free(v);
	return pid;
}

static int
finish(pid_t pid)
{
	int status;

	while (waitpid(pid, &status, 0) < 0)
		if (errno != EINTR)
			err(1, "waitpid");
	return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

/* --- Making the apps something to click and to type --- */

/* A word of a shell script, or of a .desktop file's Exec (which differ, but not
 * for the names that are let through here) */
static int
is_plain(const char *s)
{
	for (; *s; s++)
		if (!isalnum((unsigned char)*s) && !strchr("/._+-@,:", *s))
			return 0;
	return 1;
}

static void
folders(const char *path)
{
	char part[MAXPATHLEN];

	for (const char *p = path + strlen(home); (p = strchr(p + 1, '/')); ) {
		snprintf(part, sizeof(part), "%.*s", (int)(p - path), path);
		if (mkdir(part, 0755) && errno != EEXIST)
			err(1, "%s", part);
	}
}

/* Opens a new file that takes the old one's place when it's complete. */
static FILE *
begin(const char *path, char *temporary, size_t size)
{
	FILE *f;
	int fd;

	folders(path);
	snprintf(temporary, size, "%s.XXXXXX", path);
	if ((fd = mkstemp(temporary)) < 0 || !(f = fdopen(fd, "w")))
		err(1, "%s", temporary);
	return f;
}

static void
complete(FILE *f, const char *temporary, const char *path, mode_t mode)
{
	int bad = fchmod(fileno(f), mode) || ferror(f);

	if (fclose(f) || bad || rename(temporary, path)) {
		(void)unlink(temporary);
		err(1, "%s", path);
	}
}

/* The first line that says so shows that a file is one of these. */
static int
is_ours(const char *path)
{
	FILE *f = fopen(path, "re");
	char line[256];
	int found = 0;

	for (int i = 0; f && !found && i < 4 && fgets(line, sizeof(line), f);
	    i++)
		found = !strncmp(line, "# Made by install", 17);
	if (f)
		fclose(f);
	return found;
}

static void
clear(const char *folder)
{
	DIR *dir = opendir(folder);
	struct dirent *d;
	char path[2 * MAXPATHLEN];

	while (dir && (d = readdir(dir))) {
		snprintf(path, sizeof(path), "%s/%s", folder, d->d_name);
		if (d->d_name[0] != '.' && is_ours(path))
			(void)unlink(path);
	}
	if (dir)
		closedir(dir);
}

static void
make_command(const char *app, const char *program, int windows)
{
	char path[MAXPATHLEN], temporary[MAXPATHLEN];
	const char *last = strrchr(program, '/') + 1;
	FILE *f;

	snprintf(path, sizeof(path), "%s/.apps/bin/%s", home, last);
	if (!access(path, F_OK) && !is_ours(path))
		return;
	f = begin(path, temporary, sizeof(temporary));
	fprintf(f, "#!/bin/sh\n# Made by install, for %s\n"
	    "exec " BOX " %s%s %s \"$@\"\n", app, windows ? "" : "-c ", app,
	    program);
	complete(f, temporary, path, 0755);
}

/* Is it there? In the box, /usr/local is what ~/.apps/local is here, so a link
 * that has the whole path leads elsewhere, and has to be followed by hand. */
static int
there(char *path, size_t size)
{
	char to[MAXPATHLEN];
	ssize_t n;

	for (int i = 0; i < 4; i++) {
		if (!access(path, R_OK))
			return 1;
		if ((n = readlink(path, to, sizeof(to) - 1)) < 0)
			return 0;
		to[n] = '\0';
		if (strncmp(to, "/usr/local/", 11) || strstr(to, "/../"))
			return 0;
		snprintf(path, size, "%s/.apps/local/%s", home, to + 11);
	}
	return 0;
}

/* The picture's file, as only what's in the usual places is found by name */
static int
find_icon(const char *icon, char *path, size_t size)
{
	static const char *const sizes[] = { "64x64", "48x48", "128x128",
	    "96x96", "256x256", "32x32", "512x512" };

	if (*icon == '/') {
		if (strncmp(icon, "/usr/local/", 11))
			return 0;
		snprintf(path, size, "%s/.apps/local/%s", home, icon + 11);
		return there(path, size);
	}
	if (strchr(icon, '/'))
		return 0;
	for (size_t i = 0; i < nitems(sizes); i++) {
		snprintf(path, size, "%s/.apps/local/share/icons/hicolor/%s/"
		    "apps/%s.png", home, sizes[i], icon);
		if (there(path, size))
			return 1;
	}
	for (int i = 0; i < 2; i++) {
		snprintf(path, size, "%s/.apps/local/share/pixmaps/%s%s", home,
		    icon, i ? "" : ".png");
		if (there(path, size))
			return 1;
	}
	return 0;
}

/* The app's own entry for menus, but started in its box */
static void
make_entry(const char *app, const char *entry)
{
	char from[MAXPATHLEN], path[MAXPATHLEN], temporary[MAXPATHLEN],
	    line[4096], icon[MAXPATHLEN];
	const char *last = strrchr(entry, '/') + 1;
	FILE *in, *out;

	snprintf(from, sizeof(from), "%s/.apps/local/%s", home,
	    entry + strlen("/usr/local/"));
	snprintf(path, sizeof(path), "%s/.local/share/applications/%s", home,
	    last);
	if ((!access(path, F_OK) && !is_ours(path)) || !(in = fopen(from,
	    "re")))
		return;
	out = begin(path, temporary, sizeof(temporary));
	fprintf(out, "# Made by install, for %s\n", app);
	while (fgets(line, sizeof(line), in)) {
		line[strcspn(line, "\r\n")] = '\0';
		if (!strncmp(line, "Exec=", 5))
			fprintf(out, "Exec=" BOX " %s %s\n", app, line + 5);
		else if (!strncmp(line, "Icon=", 5) && find_icon(line + 5,
		    icon, sizeof(icon)))
			fprintf(out, "Icon=%s\n", icon);
		/* These would be looked for outside of the box. */
		else if (strncmp(line, "TryExec=", 8) &&
		    strncmp(line, "DBusActivatable=", 16))
			fprintf(out, "%s\n", line);
	}
	fclose(in);
	complete(out, temporary, path, 0644);
}

struct made {
	char app[65], *path;
	int entry;
};

/* All of them anew, so that nothing stays of what's gone */
static void
make_ways_in(void)
{
	char line[MAXPATHLEN + 128], path[MAXPATHLEN], *file;
	struct made *all = NULL, *more;
	size_t n = 0, room = 0;
	int fds[2];
	pid_t pid;
	FILE *f;

	if (pipe2(fds, O_CLOEXEC))
		err(1, "pipe");
	pid = start(command("files", NULL, 0), fds[1]);
	close(fds[1]);
	if (!(f = fdopen(fds[0], "r")))
		err(1, "pipe");
	while (fgets(line, sizeof(line), f)) {
		line[strcspn(line, "\n")] = '\0';
		if (!(file = strchr(line, ' ')))
			continue;
		*file++ = '\0';
		if (!is_name(line) || strncmp(file, "/usr/local/", 11) ||
		    !is_plain(file) || strstr(file, "/../") ||
		    !strrchr(file, '/')[1])
			continue;
		if (n == room) {
			room = room ? 2 * room : 64;
			if (!(more = realloc(all, room * sizeof(*all))))
				err(1, NULL);
			all = more;
		}
		strlcpy(all[n].app, line, sizeof(all[n].app));
		if (!(all[n].path = strdup(file)))
			err(1, NULL);
		all[n].entry = !strncmp(file, "/usr/local/share/"
		    "applications/", 30);
		n++;
	}
	fclose(f);
	if (finish(pid))
		errx(1, "couldn't find out what the apps are made of");
	snprintf(path, sizeof(path), "%s/.apps/bin", home);
	clear(path);
	snprintf(path, sizeof(path), "%s/.local/share/applications", home);
	clear(path);
	for (size_t i = 0; i < n; i++) {
		int windows = 0;

		if (all[i].entry) {
			make_entry(all[i].app, all[i].path);
			continue;
		}
		for (size_t j = 0; j < n && !windows; j++)
			windows = all[j].entry &&
			    !strcmp(all[j].app, all[i].app);
		make_command(all[i].app, all[i].path, windows);
	}
	for (size_t i = 0; i < n; i++)
		free(all[i].path);
	free(all);
}

/* --- */

static int
yes(const char *question)
{
	char answer[16];

	if (sure)
		return 1;
	if (!isatty(STDIN_FILENO))
		errx(1, "there's nobody to ask. With -y, it doesn't");
	printf("%s [Y/n] ", question);
	fflush(stdout);
	if (!fgets(answer, sizeof(answer), stdin))
		return 0;
	return answer[0] == '\n' || answer[0] == 'y' || answer[0] == 'Y';
}

static void
say_names(const char *before, char **names, const char *after)
{
	printf("%s", before);
	for (int i = 0; names[i]; i++)
		printf("%s%s", !i ? "" : names[i + 1] ? ", " : " and ",
		    names[i]);
	printf("%s\n", after);
}

int
main(int argc, char **argv)
{
	int what = !strcmp(getprogname(), "uninstall") ? REMOVE : ADD, ch, r;
	char own[MAXPATHLEN];
	const char *with = NULL;
	struct passwd *pw;

	if (what == ADD && for_files(argc, argv)) {
		execv(COPIER, argv);
		err(127, COPIER);
	}
	while ((ch = getopt(argc, argv, "aqruw:y")) != -1)
		switch (ch) {
		case 'a': everyone = 1; break;
		case 'q': what = FIND; break;
		case 'r': what = REMOVE; break;
		case 'u': what = UPDATE; break;
		case 'w': with = optarg; break;
		case 'y': sure = 1; break;
		default: usage();
		}
	argc -= optind;
	argv += optind;
	for (int i = 0; i < argc; i++)
		if (what == FIND ? !*argv[i] : !is_name(argv[i]))
			errx(1, "%s: this can't be an app's name", argv[i]);
	if ((what == UPDATE && argc) || (what == FIND && argc != 1) ||
	    (what == REMOVE && !argc))
		usage();

	if (!geteuid())
		everyone = 1;
	if (!(pw = getpwuid(getuid())) || !realpath(pw->pw_dir, home))
		errx(1, "you have no home folder");
	read_settings(SETTINGS);
	if (!everyone) {
		snprintf(own, sizeof(own), "%s/.apps/settings.install", home);
		read_settings(own);
	}
	if (with)
		strlcpy(source_name, with, sizeof(source_name));
	find_source();

	if (what == FIND)
		return finish(start(command("find", argv, 0), -1));
	if (what == ADD && !argc) {
		if ((r = finish(start(command("list", NULL, 0), -1))))
			return r;
		printf("To get an app: install NAME    To look for one: "
		    "install -q WORD\n");
		return 0;
	}
	if (what == ADD) {
		/* Says what would come, and where from. */
		r = finish(start(command("plan", argv, 1), -1));
		if (r == 3) {		/* it's all there already */
			if (!everyone)
				make_ways_in();
			return 0;
		}
		if (r)
			return r;
		if (!yes(everyone ? "Install it for everyone?" :
		    "Install it?"))
			return 1;
	} else if (what == REMOVE) {
		if ((r = finish(start(command("has", argv, 1), -1))))
			return r;
		say_names("This removes ", argv, ", and what nothing "
		    "else needs then.");
		if (!yes("Remove it?"))
			return 1;
	}
	r = finish(start(command(what == ADD ? "add" : what == REMOVE ?
	    "remove" : "update", argv, 1), -1));
	if (!everyone)
		make_ways_in();
	if (r)
		return r;
	if (what == ADD)
		say_names("Done. You can start ", argv, " now.");
	else
		printf("Done.\n");
	return 0;
}
