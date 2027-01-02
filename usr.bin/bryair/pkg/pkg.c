/* SPDX-License-Identifier: 0BSD */
/* pkg: starts the real pkg(8), and gets it first if it isn't there
 *
 * It's an app, and doesn't come with the system. What's fetched has to be signed by
 * somebody whose key's fingerprint the system has. */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#ifdef __FreeBSD__
#include <sys/sysctl.h>
#endif

#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "base.h"
#include "crypto.h"
#include "http.h"

enum { MOST = 64 << 20 };

static bool quiet, detailed;
static int family;
static const char *root = "";

/* ---- Where to get it ---- */

struct repo {
	char *name, *url, *kind, *prints;	/* kind of signature, and its folder */
	bool off;
};

static struct repo *repos;
static int repo_n;

static const char *
abi(void)
{
	static char s[64];
	const char *set = getenv("ABI");

	if (set && *set)
		return set;
#ifdef __FreeBSD__
	{
		char arch[32];
		size_t n = sizeof(arch);

		if (sysctlbyname("hw.machine_arch", arch, &n, NULL, 0) < 0)
			err(1, "hw.machine_arch");
		snprintf(s, sizeof(s), "FreeBSD:%d:%s", getosreldate() / 100000, arch);
	}
#else
	snprintf(s, sizeof(s), "FreeBSD:16:amd64");
#endif
	return s;
}

static char *
slurp(const char *path, size_t *n)
{
	struct buf b = { 0 };
	char part[16384];
	FILE *f = fopen(path, "r");
	size_t got;

	if (!f)
		return NULL;
	while ((got = fread(part, 1, sizeof(part), f)) > 0 && b.n < MOST)
		buf_add(&b, part, got);
	fclose(f);
	buf_add(&b, "", 0);
	if (n)
		*n = b.n;
	return b.p ? b.p : xstrdup("");
}

/* A word, a text in quotes, or one of "{}:=;,[]". NULL at the end */
static char *
word_get(const char **at)
{
	const char *p = *at, *from;

	for (;;) {
		p += strspn(p, " \t\r\n");
		if (*p != '#')
			break;
		p += strcspn(p, "\n");
	}
	if (!*p)
		return NULL;
	from = p;
	if (*p == '"') {
		p += 1 + strcspn(p + 1, "\"");
		*at = p + (*p == '"');
		return xstrndup(from + 1, (size_t)(p - from - 1));
	}
	p += strchr("{}:=;,[]", *p) ? 1 : strcspn(p, " \t\r\n{}:=;,[]#\"");
	*at = p;
	return xstrndup(from, (size_t)(p - from));
}

static struct repo *
repo_for(const char *name)
{
	int i;

	for (i = 0; i < repo_n; i++)
		if (!strcmp(repos[i].name, name))
			return &repos[i];
	repos = xrealloc(repos, (size_t)(repo_n + 1) * sizeof(*repos));
	repos[repo_n] = (struct repo){ .name = xstrdup(name) };
	return &repos[repo_n++];
}

static void
put(struct repo *r, const char *key, char *value)
{
	if (same(key, "url"))
		r->url = value;
	else if (same(key, "signature_type"))
		r->kind = value;
	else if (same(key, "fingerprints"))
		r->prints = value;
	else if (same(key, "enabled"))
		r->off = same(value, "no") || same(value, "false") ||
		    same(value, "off") || !strcmp(value, "0");
}

/* NAME: { key: "value", ... }, and a later one with the same name adds to it. */
static void
read_conf(const char *path)
{
	char *text = slurp(path, NULL), *w, *key = NULL;
	const char *at = text;
	struct repo *r = NULL;
	int deep = 0;

	while (text && (w = word_get(&at))) {
		if (!strcmp(w, "{")) {
			if (deep++ == 0 && key)
				r = repo_for(key);
			key = NULL;
		} else if (!strcmp(w, "}")) {
			if (--deep <= 0) {
				deep = 0;
				r = NULL;
			}
			key = NULL;
		} else if (!strcmp(w, ",") || !strcmp(w, ";")) {
			key = NULL;
		} else if (strcmp(w, ":") && strcmp(w, "=")) {
			if (!key) {
				key = w;
				continue;
			}
			if (r && deep == 1)
				put(r, key, w);
			key = NULL;
		}
	}
	free(text);
}

static int
is_conf(const struct dirent *d)
{
	size_t n = strlen(d->d_name);

	return n > 5 && !strcmp(d->d_name + n - 5, ".conf");
}

static void
read_repos(void)
{
	const char *dirs = getenv("REPOS_DIR");
	char *list, *dir, *path, *at;
	struct dirent **all;
	int i, n;

	at = list = dirs && *dirs ? xstrdup(dirs) : xprintf(
	    "%s/etc/pkg,%s/usr/local/etc/pkg/repos", root, root);
	while ((dir = strsep(&at, ","))) {
		if (!*dir || (n = scandir(dir, &all, is_conf, alphasort)) < 0)
			continue;
		for (i = 0; i < n; i++) {
			path = xprintf("%s/%s", dir, all[i]->d_name);
			read_conf(path);
			free(path);
			free(all[i]);
		}
		free(all);
	}
	free(list);
}

/* "pkg+https://pkg.FreeBSD.org/${ABI}/latest" with what's to be in there */
static char *
address(const char *url)
{
	struct buf b = { 0 };

	if (!strncmp(url, "pkg+", 4))
		url += 4;
	for (; *url; url++)
		if (!strncmp(url, "${ABI}", 6)) {
			buf_str(&b, abi());
			url += 5;
		} else {
			buf_char(&b, *url);
		}
	return b.p ? b.p : xstrdup("");
}

/* ---- Getting it ---- */

static char *
get(const char *url, size_t *n, const char **why)
{
	struct http_want want = { .family = family };
	struct http_info info;
	struct http *h;
	struct buf b = { 0 };
	static char part[65536];
	ssize_t got;

	if (detailed)
		warnx("getting %s", url);
	if (starts(url, "file://")) {
		*why = "It can't be read.";
		return slurp(url + 7, n);
	}
	if (!(h = http_ask(url, &want, &info, why)))
		return NULL;
	while ((got = http_read(h, part, sizeof(part))) > 0 && b.n < MOST)
		buf_add(&b, part, (size_t)got);
	http_close(h);
	if (got != 0) {
		*why = b.n >= MOST ? "That's far too much." : "The connection broke.";
		buf_free(&b);
		return NULL;
	}
	*n = b.n;
	return b.p ? b.p : xstrdup("");
}

/* ---- Whether it's the right one ---- */

/* The next thing in DER: its tag has to be this one. */
static bool
next(const uint8_t **p, size_t *left, int tag, const uint8_t **in, size_t *n)
{
	size_t head = 2, size, more;

	if (*left < 2 || (*p)[0] != tag)
		return false;
	size = (*p)[1];
	if (size >= 128) {
		more = size - 128;
		if (more < 1 || more > 3 || *left < 2 + more)
			return false;
		for (size = 0; more > 0; more--)
			size = size << 8 | (*p)[head++];
	}
	if (size > *left - head)
		return false;
	*in = *p + head;
	*n = size;
	*p += head + size;
	*left -= head + size;
	return true;
}

static size_t
from_64(const char *s, size_t n, uint8_t *to)
{
	static const char letters[] =
	    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	const char *at;
	uint32_t v = 0;
	size_t i, k = 0;
	int bits = 0;

	for (i = 0; i < n && s[i] != '='; i++) {
		if (!s[i] || !(at = strchr(letters, s[i])))
			continue;
		v = v << 6 | (uint32_t)(at - letters);
		if ((bits += 6) >= 8)
			to[k++] = (uint8_t)(v >> (bits -= 8));
	}
	return k;
}

/* "-----BEGIN PUBLIC KEY-----" with an RSA key. k points into der. */
static bool
key_read(const char *pem, size_t n, uint8_t *der, struct public_key *k)
{
	static const char begin[] = "-----BEGIN PUBLIC KEY-----", end[] = "-----END";
	static const uint8_t rsa[] = { 6, 9, 0x2a, 0x86, 0x48, 0x86, 0xf7, 13, 1, 1, 1 };
	const char *s = memmem(pem, n, begin, sizeof(begin) - 1), *e;
	const uint8_t *p = der, *in, *list, *num;
	size_t left, size, list_n;

	if (!s)
		return false;
	s += sizeof(begin) - 1;
	if (!(e = memmem(s, n - (size_t)(s - pem), end, sizeof(end) - 1)))
		return false;
	left = from_64(s, (size_t)(e - s), der);
	if (!next(&p, &left, 0x30, &list, &list_n) ||
	    !next(&list, &list_n, 0x30, &in, &size) || size < sizeof(rsa) ||
	    memcmp(in, rsa, sizeof(rsa)) ||
	    !next(&list, &list_n, 3, &in, &size) || size < 1 || *in != 0)
		return false;
	in++;
	size--;
	if (!next(&in, &size, 0x30, &list, &list_n))
		return false;
	k->kind = KEY_RSA;
	if (!next(&list, &list_n, 2, &num, &size))
		return false;
	for (; size > 0 && *num == 0; num++, size--)
		;
	k->a = num;
	k->a_n = size;
	if (!next(&list, &list_n, 2, &num, &size))
		return false;
	for (; size > 0 && *num == 0; num++, size--)
		;
	k->b = num;
	k->b_n = size;
	return k->a_n >= 256;		/* Smaller ones can be broken. */
}

static void
to_hex(const uint8_t *p, size_t n, char *to)
{
	for (size_t i = 0; i < n; i++)
		snprintf(to + 2 * i, 3, "%02x", p[i]);
}

/* Whether a folder has a file with this fingerprint */
static bool
has_print(const char *dir, const char *what, const char *print)
{
	char *folder = xprintf("%s%s/%s", root, dir, what), *path, *text, *w, *key = NULL;
	const char *at;
	struct dirent **all;
	bool found = false, hash;
	int i, n = scandir(folder, &all, NULL, alphasort);

	for (i = 0; i < n; i++) {
		path = xprintf("%s/%s", folder, all[i]->d_name);
		if (all[i]->d_name[0] != '.' && (text = slurp(path, NULL))) {
			hash = false;
			for (at = text, key = NULL; (w = word_get(&at));) {
				if (!strcmp(w, ":") || !strcmp(w, "=") ||
				    !strcmp(w, ",") || !strcmp(w, ";"))
					continue;
				if (!key) {
					key = w;
					continue;
				}
				if (same(key, "function"))
					hash = same(w, "sha256");
				else if (same(key, "fingerprint") && hash &&
				    same(w, print))
					found = true;
				key = NULL;
			}
			free(text);
		}
		free(path);
		free(all[i]);
	}
	if (n >= 0)
		free(all);
	free(folder);
	return found;
}

/* The signature is over the file's hash, as text. Next to it there's the key:
 * "SIGNATURE\n...\nCERT\n...END\n". NULL if all is well, or what's wrong */
static const char *
check(const char *data, size_t n, const char *sig, size_t sig_n, const char *prints)
{
	static const char first[] = "SIGNATURE\n", second[] = "\nCERT\n", last[] = "END\n";
	struct public_key k;
	uint8_t digest[SHA256], *der;
	char hex[2 * SHA256 + 1];
	const char *cert, *at;
	size_t cert_n;
	bool good;

	if (sig_n < sizeof(first) + sizeof(second) + sizeof(last) ||
	    memcmp(sig, first, sizeof(first) - 1) ||
	    memcmp(sig + sig_n - (sizeof(last) - 1), last, sizeof(last) - 1))
		return "Its signature can't be read.";
	sig += sizeof(first) - 1;
	sig_n -= sizeof(first) - 1 + sizeof(last) - 1;
	/* A signature can have anything in it, so it's the last one that counts. */
	cert = NULL;
	for (at = sig; (at = memmem(at, sig_n - (size_t)(at - sig), second,
	    sizeof(second) - 1)); at++)
		cert = at;
	if (!cert)
		return "Its signature can't be read.";
	cert_n = sig_n - (size_t)(cert - sig) - (sizeof(second) - 1);
	sig_n = (size_t)(cert - sig);
	cert += sizeof(second) - 1;

	hash_of(SHA256, cert, cert_n, digest);
	to_hex(digest, sizeof(digest), hex);
	if (!prints || has_print(prints, "revoked", hex) ||
	    !has_print(prints, "trusted", hex))
		return "It's signed by somebody that the system doesn't know.";
	hash_of(SHA256, data, n, digest);
	to_hex(digest, sizeof(digest), hex);
	hash_of(SHA256, hex, 2 * SHA256, digest);
	der = xmalloc(cert_n);
	good = key_read(cert, cert_n, der, &k) && signature_fits(&k, SIG_PKCS1, SHA256,
	    digest, (const uint8_t *)sig, sig_n);
	free(der);
	return good ? NULL : "It isn't what was signed.";
}

/* ---- Putting it in ---- */

static int
run(char *const *args, bool silent)
{
	int status;
	pid_t pid = fork();

	if (pid < 0)
		err(1, "fork");
	if (pid == 0) {
		if (quiet)
			dup2(open("/dev/null", O_WRONLY), STDOUT_FILENO);
		if (silent)
			dup2(open("/dev/null", O_WRONLY), STDERR_FILENO);
		execv(args[0], args);
		warn("%s", args[0]);
		_exit(127);
	}
	while (waitpid(pid, &status, 0) < 0)
		if (errno != EINTR)
			err(1, "waitpid");
	return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

/* Apps may need libraries that the system doesn't have, such as OpenSSL's, and the first
 * one that does is pkg. with is the one to get them with. */
static void
libraries(const char *how, const char *with)
{
	const char *args[] = { "/usr/libexec/bryair/libs", how, with, NULL };

	if (!*root && !getenv("BRYAIR_LIBS") && access(args[0], X_OK) == 0 &&
	    access("/usr/local", W_OK) == 0)
		run((char *const *)(uintptr_t)args, false);
}

/* A package has the program in it that can put it in place. */
static int
install(const char *data, size_t n, bool again)
{
	static const char in[] = "/usr/local/sbin/pkg-static";
	const char *where = getenv("TMPDIR");
	char *dir = xprintf("%s/pkg.XXXXXX", where && *where ? where : "/var/tmp"),
	    *file, *tool;
	const char *args[8];
	int status, i = 0, fd;

	if (!mkdtemp(dir))
		err(1, "%s", dir);
	file = xprintf("%s/pkg.pkg", dir);
	tool = xprintf("%s%s", dir, in);
	if ((fd = open(file, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0)
		err(1, "%s", file);
	while (n > 0) {
		ssize_t did = write(fd, data, n);

		if (did < 0)
			err(1, "%s", file);
		data += did;
		n -= (size_t)did;
	}
	close(fd);
	{
		const char *tar[] = { "/usr/bin/tar", "-x", "-f", file, "-C", dir, in,
		    NULL };

		/* It says that it takes the "/" off, each time. */
		if ((status = run((char *const *)(uintptr_t)tar, true)) != 0)
			warnx("%s can't be unpacked", file);
	}
	if (status == 0) {
		libraries("get", tool);
		args[i++] = tool;
		if (*root) {
			args[i++] = "-r";
			args[i++] = root;
		}
		args[i++] = "add";
		if (again)
			args[i++] = "-f";
		args[i++] = file;
		args[i] = NULL;
		status = run((char *const *)(uintptr_t)args, false);
	}
	{
		const char *rm[] = { "/bin/rm", "-rf", dir, NULL };

		run((char *const *)(uintptr_t)rm, false);
	}
	free(file);
	free(tool);
	free(dir);
	return status;
}

/* With a file, that one is used. */
static int
bootstrap(const char *only, const char *file, bool again)
{
	const char *why = "No place to get it from is set up.", *set, *kind;
	char *url, *at, *data, *sig;
	struct repo *r;
	size_t n, sig_n = 0;
	int i, status;

	read_repos();
	if ((set = getenv("PACKAGESITE")) && *set) {
		r = repo_for("PACKAGESITE");
		r->url = xstrdup(set);
		only = r->name;
	}
	for (i = 0; i < repo_n; i++) {
		r = &repos[i];
		if (only ? strcmp(only, r->name) : r->off)
			continue;
		if (!r->url)
			continue;
		if ((set = getenv("SIGNATURE_TYPE")) && *set)
			r->kind = xstrdup(set);
		if ((set = getenv("FINGERPRINTS")) && *set)
			r->prints = xstrdup(set);
		kind = r->kind ? r->kind : "none";
		url = address(r->url);
		at = file ? xstrdup(file) : xprintf("%s/Latest/pkg.pkg", url);
		if (!quiet && !file)
			printf("Getting pkg from %s\n", url);
		fflush(stdout);
		free(url);
		data = file ? slurp(at, &n) : get(at, &n, &why);
		if (!data) {
			if (file)
				err(1, "%s", file);
			free(at);
			continue;
		}
		if (same(kind, "fingerprints")) {
			url = xprintf("%s.sig", at);
			sig = file ? slurp(url, &sig_n) : get(url, &sig_n, &why);
			if (!sig)
				errx(1, "%s: there's no signature for it", url);
			if ((why = check(data, n, sig, sig_n, r->prints)))
				errx(1, "%s: %s", at, why);
			free(sig);
			free(url);
		} else if (same(kind, "none")) {
			warnx("%s isn't checked, as %s is set up that way", at, r->name);
		} else {
			errx(1, "%s: signatures of the kind \"%s\" can't be checked",
			    r->name, kind);
		}
		status = install(data, n, again);
		free(data);
		free(at);
		return status;
	}
	errx(1, "couldn't get pkg. %s", why);
}

/* ---- */

static bool
there(char **path)
{
	/* That one needs no libraries, which may be others by now. */
	*path = xprintf("%s/usr/local/sbin/pkg-static", root);
	if (access(*path, X_OK) == 0)
		return true;
	free(*path);
	*path = xprintf("%s/usr/local/sbin/pkg", root);
	return access(*path, X_OK) == 0;
}

static void __attribute__((noreturn))
usage(void)
{
	fprintf(stderr, "usage: pkg [-d] [-r rootdir] command ...\n"
	    "       pkg [-d] [-r rootdir] add [-fqy] [-r reponame] pkg.pkg\n"
	    "       pkg [-r rootdir] -N\n"
	    "       pkg [-46d] [-r rootdir] bootstrap [-fqy] [-r reponame]\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	char *tool, answer[16];
	const char *yes = getenv("ASSUME_ALWAYS_YES"), *repo = NULL, *file = NULL,
	    *what = NULL;
	bool sure = yes && *yes && !same(yes, "no") && !same(yes, "false") &&
	    strcmp(yes, "0"), again = false, only_ask = false, ours;
	int i, status;

	/* Most of what's said is for the real one: here only a little is looked at. */
	for (i = 1; i < argc && argv[i][0] == '-'; i++) {
		const char *a = argv[i];

		if (!strcmp(a, "-r") || !strcmp(a, "--rootdir")) {
			if (!argv[++i])
				usage();
			root = argv[i];
		} else if (!strncmp(a, "--rootdir=", 10)) {
			root = a + 10;
		} else if (!strcmp(a, "-c") || !strcmp(a, "-j") || !strcmp(a, "-o") ||
		    !strcmp(a, "-C") || !strcmp(a, "-R") || !strcmp(a, "--chroot") ||
		    !strcmp(a, "--jail") || !strcmp(a, "--option") ||
		    !strcmp(a, "--config") || !strcmp(a, "--repo-conf-dir")) {
			if (!argv[++i])
				usage();
			if (a[1] == 'c' || a[1] == 'j' || !strcmp(a, "--chroot") ||
			    !strcmp(a, "--jail"))
				only_ask = true;	/* It isn't here. */
		} else if (!strcmp(a, "-N")) {
			what = a;
		} else if (!strncmp(a, "--", 2)) {
			detailed |= !strcmp(a, "--debug");
			quiet |= !strcmp(a, "--quiet");
		} else {
			for (a++; *a; a++)
				if (*a == 'd')
					detailed = true;
				else if (*a == 'q')
					quiet = true;
				else if (*a == '4' || *a == '6')
					family = *a == '4' ? AF_INET : AF_INET6;
		}
	}
	if (i < argc)
		what = argv[i];
	ours = what && !strcmp(what, "bootstrap");
	if (ours || (what && !strcmp(what, "add"))) {
		for (i++; i < argc; i++) {
			const char *a = argv[i];

			if (!strcmp(a, "-r")) {
				if (!(repo = argv[++i]))
					usage();
			} else if (*a == '-') {
				if (ours && strspn(a + 1, "fqy") != strlen(a + 1))
					usage();
				again |= strchr(a, 'f') != NULL;
				quiet |= strchr(a, 'q') != NULL;
				sure |= strchr(a, 'y') != NULL;
			} else {
				file = a;
			}
		}
		if (ours && file)
			usage();
	}

	if (there(&tool) && !(ours && again)) {
		if (ours) {
			if (!quiet)
				printf("pkg is there already, at %s\n", tool);
			return 0;
		}
		if (what && (!strcmp(what, "install") || !strcmp(what, "upgrade")))
			libraries(*what == 'i' ? "get" : "new", tool);
		argv[0] = tool;
		execv(tool, argv);
		err(1, "%s", tool);
	}
	if (argc < 2)
		usage();
	if (what && !strcmp(what, "-N"))
		errx(1, "pkg isn't installed");
	if (only_ask)
		errx(1, "pkg isn't installed yet: \"pkg bootstrap\" gets it");
	if (file && (!strstr(file, "pkg") || access(file, R_OK) < 0))
		file = NULL;
	if (!sure) {
		if (!isatty(STDIN_FILENO))
			errx(1, "pkg isn't installed yet: \"pkg bootstrap -y\" gets it");
		printf("pkg, which manages apps, isn't installed yet. Get it now? [y/N] ");
		fflush(stdout);
		if (!fgets(answer, sizeof(answer), stdin) || (*answer != 'y' &&
		    *answer != 'Y'))
			return 1;
	}
	if ((status = bootstrap(repo, file, again)) != 0)
		return status;
	if (ours || file)
		return 0;
	if (!there(&tool))
		errx(1, "it didn't get to %s", tool);
	argv[0] = tool;
	execv(tool, argv);
	err(1, "%s", tool);
}
