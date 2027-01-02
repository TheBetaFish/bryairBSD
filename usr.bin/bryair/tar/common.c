/* SPDX-License-Identifier: 0BSD */
/* What tar, cpio, and unzip have in common */
#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

#include "archive.h"

/* ---- Copying an entry ---- */

static const uint8_t *
next_part(const struct entry *e, struct reader *r, uint64_t *at, size_t *n)
{
	const uint8_t *p = NULL;
	ssize_t k = r->data ? r->data(r, &p, at) : 0;

	if (k < 0) {
		complain("%s: %s", e->path, r->error);
		r->error = NULL;
	}
	*n = k > 0 ? (size_t)k : 0;
	return k > 0 ? p : NULL;
}

void
put_entry(struct writer *w, struct entry *e, struct reader *r)
{
	uint64_t done = 0, all = e->size, at;
	bool holes = w->sparse && e->pieces;
	const uint8_t *p;
	size_t n;

	if (e->hard && !w->links) {
		complain("%s: it's another name of %s, which this format can't say",
		    e->path, e->link);
		return;
	}
	if (holes) {
		all = 0;
		for (size_t i = 0; i < e->piece_count; i++)
			all += e->pieces[i].n;
	}
	if (!w->entry(w, e))
		return;
	if (has_data(e)) {
		static const uint8_t zeros[4096];

		/* The size is in the archive already, so it has to be that much. */
		while (done < all && (p = next_part(e, r, &at, &n))) {
			while (!holes && done < at && done < all) {
				size_t k = at - done < sizeof(zeros) ?
				    (size_t)(at - done) : sizeof(zeros);

				w->data(w, zeros, k);
				done += k;
			}
			if (n > all - done)
				n = (size_t)(all - done);
			w->data(w, p, n);
			done += n;
		}
		while (done < all) {
			size_t k = all - done < sizeof(zeros) ? (size_t)(all - done) :
			    sizeof(zeros);

			w->data(w, zeros, k);
			done += k;
		}
	}
	w->end(w);
}

bool
put_data(int fd, const struct entry *e, struct reader *r)
{
	uint64_t done = 0, at;
	const uint8_t *p;
	size_t n;
	int was = status;

	if (!has_data(e))
		return true;
	status = 0;
	while ((p = next_part(e, r, &at, &n)) || done < e->size) {
		static const uint8_t zeros[4096];
		uint64_t to = p ? at : e->size;

		if (!p && status)
			break;
		while (done < to) {
			size_t k = to - done < sizeof(zeros) ? (size_t)(to - done) :
			    sizeof(zeros);

			if (write(fd, zeros, k) < 0)
				die("%s", strerror(errno));
			done += k;
		}
		while (n) {
			ssize_t k = write(fd, p, n);

			if (k < 0 && errno == EINTR)
				continue;
			if (k < 0) {
				if (errno == EPIPE)
					exit(1);
				die("%s", strerror(errno));
			}
			p += k;
			n -= (size_t)k;
			done += (uint64_t)k;
		}
	}
	if (status)
		return false;
	status = was;
	return true;
}

/* ---- Patterns ---- */

/* One of [a-z]. Returns what's after it, or NULL if it isn't closed. */
static const char *
one_of(const char *p, char c, bool *is)
{
	bool other = *p == '!' || *p == '^', first = true;

	*is = false;
	if (other)
		p++;
	for (; *p && (*p != ']' || first); first = false) {
		unsigned char a, b;

		if (*p == '\\' && p[1])
			p++;
		a = b = (unsigned char)*p++;
		if (*p == '-' && p[1] && p[1] != ']') {
			p++;
			if (*p == '\\' && p[1])
				p++;
			b = (unsigned char)*p++;
		}
		if ((unsigned char)c >= a && (unsigned char)c <= b)
			*is = true;
	}
	if (*p != ']')
		return NULL;
	if (other)
		*is = !*is;
	return p + 1;
}

/* "a//b", "a/./b", and "a/b" are the same. */
static const char *
slashes(const char *s)
{
	while (*s == '/' || (s[0] == '.' && (s[1] == '/' || !s[1])))
		s++;
	return s;
}

static bool
match_here(const char *p, const char *s)
{
	const char *star_p = NULL, *star_s = NULL;

	for (;;) {
		bool is = false;
		const char *next = p;

		if (!*p) {
			/* All that's in a folder belongs to it. */
			if (!*s || *s == '/')
				return true;
		} else if (*p == '$' && !p[1]) {
			if (!*slashes(s))
				return true;
			if (*s == '$') {
				p++;
				s++;
				continue;
			}
		} else if (*p == '*') {
			while (*p == '*')
				p++;
			if (!*p)
				return true;
			star_p = p;
			star_s = s;
			continue;
		} else if (*p == '/') {
			if (*s == '/' || !*s) {
				bool end = !*s;

				p = slashes(p);
				s = slashes(s);
				if (!*p)
					return true;
				if (end)
					return false;
				continue;
			}
		} else {
			if (*p == '?') {
				is = *s;
				next = p + 1;
			} else if (*p == '[' && (next = one_of(p + 1, *s, &is)))
				is = is && *s;
			else {
				next = p;
				if (*next == '\\' && next[1])
					next++;
				is = *next == *s;
				next++;
			}
			if (is) {
				p = next;
				s++;
				continue;
			}
		}
		/* Let the last star have one more. */
		if (!star_p || !*star_s)
			return false;
		p = star_p;
		s = ++star_s;
	}
}

bool
matches(const char *pattern, const char *path, bool anywhere)
{
	if (*pattern == '^') {
		pattern++;
		anywhere = false;
	}
	if (*pattern == '/') {
		if (*path != '/')
			return false;
		anywhere = false;
	}
	if (*pattern != '*' || !anywhere) {
		pattern = slashes(pattern);
		path = slashes(path);
	}
	if (match_here(pattern, path))
		return true;
	while (anywhere && (path = strchr(path, '/')))
		if (match_here(pattern, ++path))
			return true;
	return false;
}

/* ---- Showing ---- */

char *
safe(const char *s)
{
	size_t n = strlen(s);
	char *out = get(n * 4 + 1), *to = out;
	mbstate_t state = { 0 };

	while (n) {
		wchar_t c;
		size_t k = mbrtowc(&c, s, n, &state);

		if (k == (size_t)-1 || k == (size_t)-2 || !k || !iswprint((wint_t)c)) {
			static const char from[] = "\a\b\f\n\r\t\v", is[] = "abfnrtv";
			const char *at = *s ? strchr(from, *s) : NULL;

			if (at)
				to += sprintf(to, "\\%c", is[at - from]);
			else
				to += sprintf(to, "\\%03o", (unsigned char)*s);
			s++;
			n--;
			memset(&state, 0, sizeof(state));
		} else {
			if (*s == '\\')
				*to++ = '\\';
			memcpy(to, s, k);
			to += k;
			s += k;
			n -= k;
		}
	}
	return out;
}

void
show_long(FILE *f, const struct entry *e, bool numeric, bool wide)
{
	static const char kinds[] = "?pc?d?b?-?l?s???", bits[] = "rwxrwxrwx";
	static int user_width = 6, size_width = 13;
	static time_t now;
	char mode[11], user[24], group[24], size[40], when[64];
	const char *u = numeric || !e->uname ? NULL : e->uname;
	const char *g = numeric || !e->gname ? NULL : e->gname;
	time_t t = (time_t)e->mtime.s;
	struct tm tm = { 0 };
	int width;

	if (!now)
		(void)time(&now);
	mode[0] = e->hard ? 'h' : kinds[(e->mode & S_IFMT) >> 12 & 15];
	for (int i = 0; i < 9; i++)
		mode[i + 1] = e->mode >> (8 - i) & 1 ? bits[i] : '-';
	if (e->mode & S_ISUID)
		mode[3] = mode[3] == 'x' ? 's' : 'S';
	if (e->mode & S_ISGID)
		mode[6] = mode[6] == 'x' ? 's' : 'S';
	if (e->mode & S_ISVTX)
		mode[9] = mode[9] == 'x' ? 't' : 'T';
	mode[10] = '\0';
	if (!u) {
		(void)snprintf(user, sizeof(user), "%jd", (intmax_t)(e->uid < 0 ? 0 :
		    e->uid));
		u = user;
	}
	if (!g) {
		(void)snprintf(group, sizeof(group), "%jd", (intmax_t)(e->gid < 0 ? 0 :
		    e->gid));
		g = group;
	}
	if (S_ISCHR(e->mode) || S_ISBLK(e->mode))
		(void)snprintf(size, sizeof(size), "%u,%u", e->major, e->minor);
	else
		(void)snprintf(size, sizeof(size), "%ju", (uintmax_t)e->size);
	if ((width = (int)strlen(u)) > user_width)
		user_width = width;
	if ((width = (int)(strlen(g) + strlen(size))) >= size_width)
		size_width = width + 1;
	(void)localtime_r(&t, &tm);
	/* The time of day isn't that interesting after half a year. */
	(void)strftime(when, sizeof(when), t > now - 15778800 && t < now + 15778800 ?
	    "%b %e %H:%M" : "%b %e  %Y", &tm);
	if (wide)
		(void)fprintf(f, "%s %3ju %-8s %-8s %12s %s ", mode,
		    (uintmax_t)e->links, u, g, size, when);
	else
		(void)fprintf(f, "%s %2ju %-*s %s%*s %s ", mode, (uintmax_t)e->links, user_width,
	    u, g, size_width - (int)strlen(g), size, when);
}

/* ---- Time ---- */

static bool
word_is(const char **s, const char *word, size_t least)
{
	size_t n = 0;

	while (isalpha((unsigned char)(*s)[n]))
		n++;
	if (n < least || n > strlen(word) || strncasecmp(*s, word, n))
		return false;
	*s += n;
	return true;
}

bool
time_read(const char *s, struct stamp *t)
{
	static const char *const months[] = { "january", "february", "march", "april",
	    "may", "june", "july", "august", "september", "october", "november",
	    "december" };
	static const char *const days[] = { "sunday", "monday", "tuesday", "wednesday",
	    "thursday", "friday", "saturday" };
	static const struct { const char *name; int hours; } zones[] = {
		{ "gmt", 0 }, { "utc", 0 }, { "ut", 0 }, { "z", 0 }, { "wet", 0 },
		{ "bst", 1 }, { "cet", 1 }, { "met", 1 }, { "cest", 2 }, { "eet", 2 },
		{ "jst", 9 }, { "est", -5 }, { "edt", -4 }, { "cst", -6 },
		{ "cdt", -5 }, { "mst", -7 }, { "mdt", -6 }, { "pst", -8 },
		{ "pdt", -7 }
	};
	static const struct { const char *name; int seconds, months; } units[] = {
		{ "seconds", 1, 0 }, { "secs", 1, 0 }, { "minutes", 60, 0 },
		{ "mins", 60, 0 }, { "hours", 3600, 0 }, { "days", 86400, 0 },
		{ "weeks", 7 * 86400, 0 }, { "fortnights", 14 * 86400, 0 },
		{ "months", 0, 1 }, { "years", 0, 12 }
	};
	time_t now = time(NULL);
	struct tm tm;
	bool has_time = false, has_date = false, has_zone = false;
	int64_t more = 0, last_seconds = 0;
	int zone = 0, more_months = 0, last_months = 0, week_day = -1;
	char *end;

	*t = (struct stamp){ 0, 0, true };
	if (*s == '@') {
		t->s = strtoll(s + 1, &end, 10);
		return end != s + 1 && !*end;
	}
	(void)localtime_r(&now, &tm);
	while (*s) {
		size_t i;

		if (isspace((unsigned char)*s) || *s == ',') {
			s++;
			continue;
		}
		if (isdigit((unsigned char)*s) || ((*s == '+' || *s == '-') &&
		    isdigit((unsigned char)s[1]))) {
			bool sign = !isdigit((unsigned char)*s);
			long v = strtol(s, &end, 10), b = 0, c = 0;
			size_t n = (size_t)(end - s);

			if (sign && has_time && (n == 5 || (n == 3 && *end == ':'))) {
				/* +0100, or +01:00 */
				if (*end == ':') {
					b = strtol(end + 1, &end, 10);
					zone = (int)(v * 3600 + (v < 0 ? -60 : 60) * b);
				} else
					zone = (int)(v / 100 * 3600 + v % 100 * 60);
				has_zone = true;
				s = end;
				continue;
			}
			if (*end == ':' && !sign) {		/* 7:14:29pm */
				b = strtol(end + 1, &end, 10);
				if (*end == ':')
					c = strtol(end + 1, &end, 10);
				if (*end == '.' && isdigit((unsigned char)end[1]))
					for (end++; isdigit((unsigned char)*end); )
						end++;
				s = end + strspn(end, " ");
				if (word_is(&s, "pm", 2))
					v = v % 12 + 12;
				else if (word_is(&s, "am", 2))
					v %= 12;
				if (v > 24 || b > 59 || c > 60)
					return false;
				tm.tm_hour = (int)v;
				tm.tm_min = (int)b;
				tm.tm_sec = (int)c;
				has_time = true;
				continue;
			}
			if ((*end == '-' || *end == '/') && !sign) {
				char between = *end;

				b = strtol(end + 1, &end, 10);
				if (*end == between)
					c = strtol(end + 1, &end, 10);
				else if (n < 3)
					c = tm.tm_year + 1900;
				if (n >= 3) {			/* 2005-03-12 */
					long year = v;

					v = b;
					b = c ? c : 1;
					c = year;
				}
				if (c < 100)			/* 3/12/05 */
					c += c < 70 ? 2000 : 1900;
				if (v < 1 || v > 12 || b < 1 || b > 31)
					return false;
				tm.tm_mon = (int)v - 1;
				tm.tm_mday = (int)b;
				tm.tm_year = (int)c - 1900;
				has_date = true;
				if ((*end == 'T' || *end == 't') && isdigit(
				    (unsigned char)end[1]))
					end++;
				s = end;
				continue;
			}
			s = end + strspn(end, " \t");
			for (i = 0; i < KNOWN(units); i++)
				if (word_is(&s, units[i].name, 3))
					break;
			if (i < KNOWN(units)) {			/* 5 minutes */
				more += last_seconds = v * units[i].seconds;
				more_months += last_months = (int)v * units[i].months;
				if (units[i].seconds && units[i].seconds < 86400)
					has_time = true;
			} else if (sign)
				return false;
			else if (word_is(&s, "pm", 2) || word_is(&s, "am", 2)) {
				tm.tm_hour = (int)(v % 12) + (tolower((unsigned char)
				    s[-2]) == 'p' ? 12 : 0);
				tm.tm_min = tm.tm_sec = 0;
				has_time = true;
			} else if (n == 8) {			/* 20050312 */
				tm.tm_year = (int)(v / 10000) - 1900;
				tm.tm_mon = (int)(v / 100 % 100) - 1;
				tm.tm_mday = (int)(v % 100);
				has_date = true;
			} else if (n == 4) {
				tm.tm_year = (int)v - 1900;
				has_date = true;
			} else if (v >= 1 && v <= 31) {
				tm.tm_mday = (int)v;
				has_date = true;
			} else
				return false;
			continue;
		}
		if (word_is(&s, "ago", 3)) {
			more -= 2 * last_seconds;
			more_months -= 2 * last_months;
			continue;
		}
		if (word_is(&s, "now", 3)) {
			has_time = true;
			continue;
		}
		if (word_is(&s, "today", 5) || word_is(&s, "midnight", 8))
			continue;
		if (word_is(&s, "yesterday", 9)) {
			tm.tm_mday--;
			has_date = true;
			continue;
		}
		if (word_is(&s, "tomorrow", 8)) {
			tm.tm_mday++;
			has_date = true;
			continue;
		}
		if (word_is(&s, "noon", 4)) {
			tm.tm_hour = 12;
			tm.tm_min = tm.tm_sec = 0;
			has_time = true;
			continue;
		}
		for (i = 0; i < KNOWN(months); i++)
			if (word_is(&s, months[i], 3))
				break;
		if (i < KNOWN(months)) {
			tm.tm_mon = (int)i;
			has_date = true;
			s += *s == '.';
			if (*s == '-')				/* 12-Mar-2005 */
				s++;
			continue;
		}
		for (i = 0; i < KNOWN(days); i++)
			if (word_is(&s, days[i], 3))
				break;
		if (i < KNOWN(days)) {
			week_day = (int)i;
			continue;
		}
		for (i = 0; i < KNOWN(zones); i++)
			if (word_is(&s, zones[i].name, strlen(zones[i].name)))
				break;
		if (i == KNOWN(zones))
			return false;
		zone = zones[i].hours * 3600;
		has_zone = true;
	}
	if (!has_time && !more)
		tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
	if (week_day >= 0 && !has_date)
		tm.tm_mday += (week_day - tm.tm_wday + 7) % 7;
	tm.tm_mon += more_months;
	tm.tm_isdst = -1;
	t->s = (int64_t)(has_zone ? timegm(&tm) - zone : mktime(&tm)) + more;
	return true;
}

/* ---- The words of a command ---- */

static void
wrong(const char *what, const char *name)
{
	warnx("-%s%s %s", name[1] ? "-" : "", name, what);
}

static int
long_option(struct words *w, char *name)
{
	char *value = strchr(name, '=');
	const struct option *found = NULL;
	size_t n = value ? (size_t)(value - name) : strlen(name);
	int more = 0;

	for (const struct option *o = w->options; o->name; o++)
		if (!strncmp(o->name, name, n)) {
			if (!o->name[n]) {
				found = o;
				more = 0;
				break;
			}
			/* The start of it will do, if there's only one. */
			more += found && found->id != o->id;
			found = o;
		}
	if (!found || more) {
		wrong(found ? "can be several options" : "isn't known", name);
		return '?';
	}
	w->value = value ? value + 1 : NULL;
	if (found->value && !value && !(w->value = *w->argv ? *w->argv++ : NULL)) {
		wrong("needs a value", name);
		return '?';
	}
	if (!found->value && value) {
		wrong("takes no value", name);
		return '?';
	}
	return found->id;
}

int
words_next(struct words *w)
{
	const char *known;
	char c;

	for (;;) {
		while (!w->rest || !*w->rest) {
			char *s = *w->argv;

			if (w->bundled) {
				w->rest = w->bundled;
				w->bundled = NULL;
				w->is_bundled = true;
				continue;
			}
			w->is_bundled = false;
			if (!s || *s != '-' || !s[1])
				return -1;
			w->argv++;
			if (!strcmp(s, "--"))
				return -1;
			if (s[1] == '-')
				return long_option(w, s + 2);
			w->rest = s + 1;
		}
		c = *w->rest++;
		known = c == ':' ? NULL : strchr(w->letters, c);
		if (!known) {
			char s[2] = { c, 0 };

			wrong("isn't known", s);
			return '?';
		}
		if (known[1] != ':')
			return c;
		if (w->is_bundled || !*w->rest) {
			if (!*w->argv) {
				char s[2] = { c, 0 };

				wrong("needs a value", s);
				return '?';
			}
			w->value = *w->argv++;
		} else {
			w->value = w->rest;
			w->rest = NULL;
		}
		if (c != 'W')
			return c;
		return long_option(w, w->value);
	}
}

/* ---- Packing ---- */

static const char *const kinds[] = { "gz", "bz2", "xz", "lzma", "lz", "lz4", "zst", "Z",
    "lzo", "lrz", "grz" };

bool
pack_known(const char *kind)
{
	for (size_t i = 0; i < KNOWN(kinds); i++)
		if (!strcmp(kind, kinds[i]))
			return true;
	return false;
}

struct out *
pack_open(struct out *to, const char *kind)
{
	int level = set.level;

	if (!strcmp(kind, "gz"))
		return out_gzip(to, level < 0 ? 6 : level, !set.no_time);
	if (!strcmp(kind, "bz2"))
		return out_bzip2(to, level < 1 ? 9 : level);
	if (!strcmp(kind, "xz") || !strcmp(kind, "lzma") || !strcmp(kind, "lz"))
		return out_lzma(to, strcmp(kind, "lz") ? kind : "lzip", level < 0 ? 6 :
		    level, set.threads);
	if (!strcmp(kind, "lz4"))
		return out_lz4(to, level < 0 ? 1 : level);
	if (!strcmp(kind, "Z"))
		return out_compress(to);
	if (!strcmp(kind, "zst"))
		return out_program(to, text("zstd -q -c --ultra -%d -T%d", level < 0 ?
		    3 : level, set.threads));
	if (!strcmp(kind, "lzo"))
		return out_program(to, level < 0 ? "lzop" : text("lzop -%d", level));
	if (!strcmp(kind, "lrz"))
		return out_program(to, level < 0 ? "lrzip -q" : text("lrzip -q -L %d",
		    level));
	return out_program(to, "grzip");
}

void
options_read(const char *s)
{
	static const char *const nothing[] = { "stream-checksum", "block-checksum",
	    "block-size", "block-dependence", "frame-per-file", "min-frame-in",
	    "min-frame-out", "min-frame-size", "max-frame-in", "max-frame-out",
	    "max-frame-size", "long", "xattrheader", "compat-2x", "ignorecrc32",
	    "mac-ext", "checkfs", "experimental", "fakecrc32", "zip64" };
	char *all = copy(s), *rest = all, *one;

	while ((one = strsep(&rest, ","))) {
		char *key = strchr(one, ':'), *value;
		bool on = true;
		size_t i;

		key = key ? key + 1 : one;
		if (!*key)
			continue;
		if (*key == '!') {
			on = false;
			key++;
		}
		value = strchr(key, '=');
		if (value)
			*value++ = '\0';
		if (!strcmp(key, "compression-level")) {
			char *end;
			long v = value ? strtol(value, &end, 10) : -1;

			if (v < 0 || v > 22 || *end)
				die("the level is a number, such as in "
				    "compression-level=9");
			set.level = (int)v;
		} else if (!strcmp(key, "threads"))
			set.threads = value ? atoi(value) : 0;
		else if (!strcmp(key, "timestamp"))
			set.no_time = !on;
		else if (!strcmp(key, "read_concatenated_archives"))
			set.ignore_zeros = on;
		else if (!strcmp(key, "hdrcharset"))
			set.charset = value ? copy(value) : NULL;
		else if (!strcmp(key, "rockridge"))
			set.no_rock = !on;
		else if (!strcmp(key, "joliet"))
			set.no_joliet = !on;
		else if (!strcmp(key, "encryption")) {
			set.seal = !on ? NULL : !value || !strcmp(value,
			    "traditional") ? "zipcrypt" : copy(value);
			if (set.seal && strcmp(set.seal, "zipcrypt") &&
			    strcmp(set.seal, "aes128") && strcmp(set.seal, "aes256"))
				die("there's no encryption \"%s\": zipcrypt, aes128, "
				    "aes256", set.seal);
		} else if (!strcmp(key, "compression") && value) {
			set.store = !strcmp(value, "store");
			set.pack = copy(value);
		} else {
			for (i = 0; i < KNOWN(nothing); i++)
				if (!strcmp(key, nothing[i]))
					break;
			if (i == KNOWN(nothing))
				die("--options: \"%s\" isn't known here", key);
		}
	}
	free(all);
}

/* ---- Questions ---- */

char *
ask_line(const char *question)
{
	FILE *in = fopen("/dev/tty", "r+e");
	char *line = NULL;
	size_t room = 0;
	ssize_t n;

	(void)fflush(stdout);
	if (!in)
		return NULL;
	(void)fputs(question, in);
	(void)fflush(in);
	(void)fseek(in, 0, SEEK_CUR);
	n = getline(&line, &room, in);
	(void)fclose(in);
	if (n < 0) {
		free(line);
		return NULL;
	}
	line[strcspn(line, "\n")] = '\0';
	return line;
}

char *
ask_password(const char *path)
{
	int fd = open("/dev/tty", O_RDWR | O_CLOEXEC);
	struct termios was, quiet;
	char *s, *question;

	if (fd < 0 || tcgetattr(fd, &was)) {
		if (fd >= 0)
			(void)close(fd);
		return NULL;
	}
	question = path ? text("Password for %s: ", path) : copy("New password: ");
	quiet = was;
	quiet.c_lflag &= ~(tcflag_t)ECHO;
	(void)tcsetattr(fd, TCSAFLUSH, &quiet);
	s = ask_line(question);
	(void)tcsetattr(fd, TCSAFLUSH, &was);
	if (write(fd, "\n", 1) < 0)
		warn("/dev/tty");
	(void)close(fd);
	free(question);
	return s;
}
