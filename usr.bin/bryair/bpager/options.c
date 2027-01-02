/* SPDX-License-Identifier: 0BSD */
/* The options: those of less(1), from the command line, $LESS, and the - command. */
#include <ctype.h>
#include <err.h>
#include <stdarg.h>
#include <stdio.h>

#include "pager.h"

/* The defaults that aren't zero are in options_start. */
struct options opt;

static struct options usual;

enum kind { SWITCH, NUMBER, TEXT, SPECIAL, UNUSED, UNUSED_TEXT };

static const struct option {
	char letter, upper;	/* The second one sets it to 2. */
	enum kind kind;
	const char *name;
	int *to;
	char **text;
} options[] = {
	{ 'a', 'A', SWITCH, "search-skip-screen", &opt.skip, NULL },
	{ 'b', 0, UNUSED_TEXT, "buffers", NULL, NULL },
	{ 'B', 0, UNUSED, "auto-buffers", NULL, NULL },
	{ 'c', 'C', UNUSED, "clear-screen", NULL, NULL },
	{ 'd', 0, UNUSED, "dumb", NULL, NULL },
	{ 'D', 0, SPECIAL, "color", NULL, NULL },
	{ 'e', 'E', SWITCH, "quit-at-eof", &opt.quit_at_eof, NULL },
	{ 'f', 0, SWITCH, "force", &opt.force, NULL },
	{ 'F', 0, SWITCH, "quit-if-one-screen", &opt.quit_if_short, NULL },
	{ 'g', 'G', SWITCH, "hilite-search", &opt.hilite, NULL },
	{ 'h', 0, UNUSED_TEXT, "max-back-scroll", NULL, NULL },
	{ 'i', 'I', SWITCH, "ignore-case", &opt.icase, NULL },
	{ 'j', 0, SPECIAL, "jump-target", NULL, NULL },
	{ 'J', 0, SWITCH, "status-column", &opt.status, NULL },
	{ 'k', 0, UNUSED_TEXT, "lesskey-file", NULL, NULL },
	{ 'K', 0, SWITCH, "quit-on-intr", &opt.quit_intr, NULL },
	{ 'L', 0, SWITCH, "no-lessopen", &opt.no_open, NULL },
	{ 'm', 'M', SWITCH, "long-prompt", &opt.prompt, NULL },
	{ 'n', 'N', SWITCH, "line-numbers", &opt.numbers, NULL },
	{ 'o', 'O', SPECIAL, "log-file", NULL, NULL },
	{ 'p', 0, TEXT, "pattern", NULL, &opt.pattern },
	{ 'P', 0, SPECIAL, "prompt", NULL, NULL },
	{ 'q', 'Q', UNUSED, "quiet", NULL, NULL },
	{ 'r', 'R', UNUSED, "raw-control-chars", NULL, NULL },
	{ 's', 0, SWITCH, "squeeze-blank-lines", &opt.squeeze, NULL },
	{ 'S', 0, SWITCH, "chop-long-lines", &opt.chop, NULL },
	{ 't', 0, TEXT, "tag", NULL, &opt.tag },
	{ 'T', 0, TEXT, "tag-file", NULL, &opt.tags },
	{ 'u', 'U', SWITCH, "underline-special", &opt.control, NULL },
	{ 'V', 0, SWITCH, "version", NULL, NULL },
	{ 'w', 'W', SWITCH, "hilite-unread", &opt.unread, NULL },
	{ 'x', 0, SPECIAL, "tabs", NULL, NULL },
	{ 'X', 0, SWITCH, "no-init", &opt.same_screen, NULL },
	{ 'y', 0, UNUSED_TEXT, "max-forw-scroll", NULL, NULL },
	{ 'z', 0, NUMBER, "window", &opt.window, NULL },
	{ '"', 0, UNUSED_TEXT, "quotes", NULL, NULL },
	{ '~', 0, SWITCH, "tilde", &opt.no_tilde, NULL },
	{ '#', 0, SPECIAL, "shift", NULL, NULL },
	{ '?', 0, SWITCH, "help", NULL, NULL },
	{ 1, 0, UNUSED, "silent", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "autosave", NULL, NULL },
	{ 1, 0, TEXT, "cmd", NULL, &opt.command },
	{ 1, 0, SPECIAL, "emouse", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "end-prompt", NULL, NULL },
	{ 1, 0, SWITCH, "exit-follow-on-close", &opt.close_follow, NULL },
	{ 1, 0, SWITCH, "file-size", &opt.whole, NULL },
	{ 1, 0, SWITCH, "follow-name", &opt.follow_name, NULL },
	{ 1, 0, UNUSED, "form-feed", NULL, NULL },
	{ 1, 0, SPECIAL, "header", NULL, NULL },
	{ 1, 0, UNUSED, "hilite-target", NULL, NULL },
	{ 1, 0, UNUSED, "incsearch", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "intr", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "lesskey-content", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "lesskey-context", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "lesskey-src", NULL, NULL },
	{ 1, 0, NUMBER, "line-num-width", &opt.number_width, NULL },
	{ 1, 0, UNUSED_TEXT, "match-shift", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "modelines", NULL, NULL },
	{ 1, 2, SWITCH, "mouse", &opt.mouse, NULL },
	{ 1, 0, UNUSED, "no-edit-warn", NULL, NULL },
	{ 1, 0, UNUSED, "no-histdups", NULL, NULL },
	{ 1, 0, UNUSED, "no-keypad", NULL, NULL },
	{ 1, 0, UNUSED, "no-number-headers", NULL, NULL },
	{ 1, 0, UNUSED, "no-paste", NULL, NULL },
	{ 1, 0, UNUSED, "no-search-headers", NULL, NULL },
	{ 1, 0, UNUSED, "no-search-header-lines", NULL, NULL },
	{ 1, 0, UNUSED, "no-search-header-columns", NULL, NULL },
	{ 1, 0, UNUSED, "no-vbell", NULL, NULL },
	{ 1, 0, UNUSED, "past-eof", NULL, NULL },
	{ 1, 2, UNUSED, "proc-backspace", NULL, NULL },
	{ 1, 2, UNUSED, "proc-return", NULL, NULL },
	{ 1, 2, UNUSED, "proc-tab", NULL, NULL },
	{ 1, 0, SWITCH, "redraw-on-quit", &opt.redraw, NULL },
	{ 1, 0, UNUSED, "rmouse", NULL, NULL },
	{ 1, 0, UNUSED_TEXT, "rscroll", NULL, NULL },
	{ 1, 0, UNUSED, "save-marks", NULL, NULL },
	{ 1, 0, TEXT, "search-options", NULL, &opt.search },
	{ 1, 0, UNUSED, "show-preproc-errors", NULL, NULL },
	{ 1, 0, NUMBER, "status-col-width", &opt.status_width, NULL },
	{ 1, 0, UNUSED, "status-line", NULL, NULL },
	{ 1, 0, SWITCH, "use-backslash", &opt.backslash, NULL },
	{ 1, 0, SWITCH, "use-color", &opt.colors, NULL },
	{ 1, 0, NUMBER, "wheel-lines", &opt.wheel, NULL },
	{ 1, 0, SWITCH, "wordwrap", &opt.wrap_words, NULL },
};

static bool inside;		/* It's running: messages go on the screen. */

static void __attribute__((format(printf, 1, 2)))
wrong(const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	if (inside)
		(void)vsnprintf(message, sizeof(message), format, ap);
	else
		verrx(1, format, ap);
	va_end(ap);
}

static const struct option *
by_letter(char c, bool *upper)
{
	*upper = false;
	for (size_t i = 0; i < KNOWN(options); i++)
		if (c > 2 && (options[i].letter == c || options[i].upper == c)) {
			*upper = options[i].upper == c;
			return &options[i];
		}
	return NULL;
}

/* It may be short, as long as it's clear what's meant. */
static const struct option *
by_name(const char *s, size_t n, bool *upper)
{
	const struct option *found = NULL;

	*upper = isupper((unsigned char)*s);
	for (size_t i = 0; n && i < KNOWN(options); i++) {
		const struct option *o = &options[i];

		if (strncasecmp(o->name, s, n) || (*upper && !o->upper))
			continue;
		if (!o->name[n])
			return o;
		if (found) {
			wrong("--%.*s: that could be several options", (int)n, s);
			return NULL;
		}
		found = o;
	}
	if (!found)
		wrong("there's no option --%.*s", (int)n, s);
	return found;
}

static bool
has_value(const struct option *o)
{
	return o->kind == TEXT || o->kind == SPECIAL || o->kind == UNUSED_TEXT ||
	    o->kind == NUMBER;
}

/* Sets it; off is for -+ and -!. Messages are for when it's running. */
static void
set(const struct option *o, bool upper, const char *v)
{
	char *end, *copy;
	int level = upper ? 2 : 1;
	static const char which[] = "smM=wh";
	const char *p;
	double d;

	if (o->kind == SWITCH) {
		if (o->letter == 'V')
			opt.version = true;
		else if (o->letter == '?')
			opt.help = true;
		else
			*o->to = inside && *o->to == level ? 0 : level;
		return;
	}
	if (o->kind == NUMBER) {
		long n = strtol(v, &end, 10);

		if (end == v || n < -100000 || n > 100000)
			wrong("--%s: \"%s\" isn't a number", o->name, v);
		else
			*o->to = (int)n;
		return;
	}
	if (o->kind == TEXT) {
		if ((copy = strdup(v))) {
			free(*o->text);
			*o->text = copy;
		}
		return;
	}
	if (o->kind != SPECIAL)
		return;
	switch (o->letter) {
	case 'D':
		if (!look_color(v))
			wrong("--color: \"%s\" isn't a colour", v);
		break;
	case 'j': case '#':
		d = strtod(v, &end);
		if (end == v)
			wrong("--%s: \"%s\" isn't a number", o->name, v);
		else
			*(o->letter == 'j' ? &opt.target : &opt.shift) = d;
		break;
	case 'o':
		free(opt.log);
		opt.log = strdup(v);
		opt.log_over = upper;
		break;
	case 'P':
		p = *v ? strchr(which, *v) : NULL;
		if (p)
			v++;
		if ((copy = strdup(v))) {
			char **to = &opt.prompts[p ? p - which : SHORT];

			free(*to);
			*to = copy;
		}
		break;
	case 'x':
		opt.tab_count = 0;
		while (opt.tab_count < (int)KNOWN(opt.tabs)) {
			long n = strtol(v, &end, 10);

			if (end == v || n < 1 || n > 1000 || (opt.tab_count &&
			    n <= opt.tabs[opt.tab_count - 1]))
				break;
			opt.tabs[opt.tab_count++] = (int)n;
			v = end + (*end == ',');
		}
		if (!opt.tab_count)
			opt.tabs[opt.tab_count++] = 8;
		break;
	default:
		if (*o->name == 'e')		/* --emouse */
			opt.mouse = strcmp(v, "-") != 0;
		else {				/* --header=lines,columns,first */
			if (*v == '-')
				opt.header = opt.header_cols = 0;
			else {
				if (isdigit((unsigned char)*v))
					opt.header = (int)(strtol(v, &end, 10) &
					    1023);
				v += strcspn(v, ",");
				if (isdigit((unsigned char)*(v += *v == ',')))
					opt.header_cols = (int)(strtol(v, &end, 10) &
					    1023);
				v += strcspn(v, ",");
				if (isdigit((unsigned char)*(v += *v == ',')))
					opt.header_at = strtoull(v, NULL, 10);
			}
		}
	}
}

static void
reset(const struct option *o, bool other)
{
	if (o->kind == SWITCH && o->to) {
		int was = *(int *)(void *)((char *)&usual + ((char *)o->to -
		    (char *)&opt));

		*o->to = other ? !was : was;
	} else if (o->kind == NUMBER)
		*o->to = *(int *)(void *)((char *)&usual + ((char *)o->to -
		    (char *)&opt));
	else if (o->letter == 'j')
		opt.target = 0;
	else if (o->letter == '#')
		opt.shift = 0;
	else if (o->letter == 'x')
		set(o, false, "8");
}

/* The value, up to a $ or the end. Returns what comes after it. */
static const char *
value(const char *s, char **v)
{
	char *to = *v = malloc(strlen(s) + 1);

	if (!to)
		err(1, NULL);
	for (; *s && *s != '$'; s++) {
		if (*s == '\\' && s[1] && opt.backslash)
			s++;
		*to++ = *s;
	}
	*to = '\0';
	return *s ? s + 1 : s;
}

/* Reads "iMRx4" or "--name=value". next is the argument after it, if there's one.
 * Returns whether that was used, too. */
static bool
read_some(const char *s, const char *next)
{
	while (*s) {
		const struct option *o;
		bool upper, off = false, other = false;
		char *v, *end;

		if (*s == ' ' || *s == '\t' || *s == '$') {
			s++;
			continue;
		}
		if (*s == '-' && s[1] != '-') {
			s++;
			continue;
		}
		if (*s == '+') {
			if (s[1] == '+' || !next) {
				s = value(s + 1, &v);
				free(opt.command);
				opt.command = v;
				continue;
			}
			off = true;
			s++;
		} else if (*s == '!') {
			other = true;
			s++;
		}
		if (*s == '-' && s[1] == '-') {
			size_t n;

			s += 2;
			off = *s == '+';
			other = *s == '!';
			s += off || other;
			n = strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTU"
			    "VWXYZ-_");
			if (!(o = by_name(s, n, &upper)))
				return false;
			s += n;
			if (off || other) {
				reset(o, other);
				continue;
			}
			if (!has_value(o)) {
				set(o, upper, "");
				continue;
			}
			if (*s == '=' || *s == ' ')
				s++;
			else if (!*s && next) {
				set(o, upper, next);
				return true;
			}
		} else {
			if (isdigit((unsigned char)*s)) {
				opt.window = (int)strtol(s, &end, 10);
				s = end;
				continue;
			}
			if (!(o = by_letter(*s, &upper))) {
				wrong("there's no option -%c (see less -?)", *s);
				return false;
			}
			if (opt.more && *s == 'n') {
				o = by_letter('z', &upper);
			} else if (opt.more && *s == 'e') {
				opt.quit_at_eof = 2;
				s++;
				continue;
			} else if (opt.more && *s == 'm') {
				opt.prompt = 0;
				s++;
				continue;
			}
			s++;
			if (off || other) {
				reset(o, other);
				continue;
			}
			if (!has_value(o)) {
				set(o, upper, "");
				continue;
			}
			if (!*s && next) {
				set(o, upper, next);
				return true;
			}
		}
		if (!*s || *s == '$') {
			wrong("--%s needs a value", o->name);
			return false;
		}
		if (o->kind == NUMBER || (o->letter && strchr("bhjyx#", o->letter))) {
			size_t n = strspn(s, "-+.,0123456789");
			char *copy = strndup(s, n);

			if (!copy)
				err(1, NULL);
			set(o, upper, copy);
			free(copy);
			s += n;
			continue;
		}
		s = value(s, &v);
		set(o, upper, v);
		free(v);
	}
	return false;
}

void
options_start(const char *program)
{
	static const char *const prompts[] = {
		[MEDIUM] = "?n?f%f .?m(%T %i of %m) ..?e(END) ?x- Next\\: %x.:"
		    "?pB%pB\\%:byte %bB?s/%s...%t",
		[LONG] = "?f%f .?n?m(%T %i of %m) ..?ltlines %lt-%lb?L/%L. :"
		    "byte %bB?s/%s. .?e(END) ?x- Next\\: %x.:?pB%pB\\%..?c (column "
		    "%c).%t",
		[INFO] = "?f%f .?m(%T %i of %m) .?ltlines %lt-%lb?L/%L. .byte "
		    "%bB?s/%s. ?e(END) :?pB%pB\\%..?c (column %c).%t",
	};
	const char *env = getenv("LESS_IS_MORE");

	opt.number_width = 7;
	opt.status_width = 2;
	opt.wheel = 3;
	opt.tabs[0] = 8;
	opt.tab_count = 1;
	opt.more = env && *env ? strcmp(env, "0") != 0 : !strcmp(program, "more");
	if (!strcmp(program, "bpager"))
		opt.icase = 1;
	if (opt.more) {
		opt.quit_at_eof = 1;
		opt.prompt = 1;
		opt.redraw = 1;
	}
	for (size_t i = 0; i < KNOWN(prompts); i++)
		opt.prompts[i] = prompts[i] ? strdup(prompts[i]) : NULL;
	look_start();
	usual = opt;
	if ((env = getenv(opt.more ? "MORE" : "LESS")))
		(void)read_some(env, NULL);
	usual.prompt = opt.more;
}

int
options_read(int argc, char **argv)
{
	int n = 0;

	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--")) {
			while (++i < argc)
				argv[n++] = argv[i];
			break;
		}
		if (argv[i][0] == '+') {
			free(opt.command);
			opt.command = strdup(argv[i] + 1);
		} else if (argv[i][0] == '-' && argv[i][1]) {
			/* Something has to be there, so that + isn't a command. */
			const char *next = i + 1 < argc ? argv[i + 1] : "";

			if (read_some(argv[i] + (argv[i][1] != '-'), next)) {
				if (++i >= argc)
					errx(1, "%s needs a value", argv[i - 1]);
			}
		} else
			argv[n++] = argv[i];
	}
	inside = true;
	return n;
}

static void
show(const struct option *o)
{
	static const char *const how[] = { "off", "on", "on, and more so" };
	char c[3] = { '-', o->letter > 2 ? o->letter : '-', '\0' };

	if (o->to)
		say(o->kind == NUMBER ? "%s (%s) is %d" : "%s (%s) is %.0d%s", c,
		    o->name, o->kind == NUMBER ? *o->to : 0, how[*o->to & 3 ?
		    (*o->to & 3) - (*o->to == 3) : 0]);
	else if (o->text && *o->text)
		say("%s (%s) is \"%s\"", c, o->name, *o->text);
	else if (o->kind == UNUSED || o->kind == UNUSED_TEXT)
		say("%s (%s) has no effect here", c, o->name);
	else
		say("%s (%s)", c, o->name);
}

void
option_ask(bool only_show)
{
	const struct option *o;
	char buf[256] = "", question[64];
	bool upper, off = false, other = false, quiet = false;
	int key;

	say(only_show ? "which option? _" : "which option? -");
	for (;;) {
		key = next_key();
		if (key == CTRL_KEY('p'))
			quiet = true;
		else if (key == '+')
			off = true;
		else if (key == '!')
			other = true;
		else
			break;
	}
	*message = '\0';
	if (key == '-' || key == '_') {
		if (!ask("--", buf, sizeof(buf)) || !*buf)
			return;
		off |= *buf == '+';
		other |= *buf == '!';
		key = (int)strcspn(buf, "= ");
		if (!(o = by_name(buf + (*buf == '+' || *buf == '!'), (size_t)key -
		    (*buf == '+' || *buf == '!'), &upper)))
			return;
		memmove(buf, buf + key + (buf[key] != '\0'), strlen(buf) - (size_t)key +
		    (buf[key] == '\0'));
	} else if (key < ' ' || key > '~')
		return;
	else if (!(o = by_letter((char)key, &upper))) {
		say("there's no option -%c", key);
		return;
	}
	if (only_show) {
		show(o);
		return;
	}
	if (off || other)
		reset(o, other);
	else {
		if (has_value(o) && !*buf) {
			(void)snprintf(question, sizeof(question), "%s: ", o->name);
			if (!ask(question, buf, sizeof(buf)))
				return;
		}
		if (has_value(o) && !*buf) {
			show(o);
			return;
		}
		set(o, upper, buf);
	}
	changed(*o->name == 'h' ? 'H' : o->letter);
	if (!*message && !quiet)
		show(o);
}
