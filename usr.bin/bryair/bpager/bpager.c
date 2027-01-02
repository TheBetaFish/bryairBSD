/* SPDX-License-Identifier: 0BSD */
/* less: read text a screen at a time. It's also more, zless, and bpager. */
#include <sys/stat.h>
#include <sys/wait.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <unistd.h>

#include "pager.h"

char **names;
int name_count, name_now, shift;
const char *name;
char message[256];
struct shape shape;
struct pattern pattern;
bool highlight, new_file, end_visible;
struct shown *shown;
int shown_count;
size_t unread = SIZE_MAX;

struct pattern *filters;
size_t filter_count;

/* The view: the first line, and the first of its rows, on the screen. */
static size_t top, top_row;
static bool backwards, search_files, search_wraps, screen_open;
static const char *keys;		/* Commands that weren't typed. */
static char *last_name, *last_command, *replacement;
static size_t half, sideways;
static bool secure, leaving;
static pid_t opener;

static struct mark {
	uint64_t at;
	int file, row;
	bool set;
} marks[128];

static struct tag {
	char *file, *what;
} *tags;
static int tag_count, tag_now;

static struct term_past past_searches, past_commands, past_files;

static bool open_file(int i);

void
say(const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	(void)vsnprintf(message, sizeof(message), format, ap);
	va_end(ap);
}

/* With LESSSECURE=1, what reaches beyond the file is off. */
bool
allowed(const char *what)
{
	const char *s = getenv(secure ? "LESSSECURE_ALLOW" : "LESSSECURE_DISALLOW");

	for (; s && *s; s += strcspn(s, ","), s += *s == ',') {
		size_t n = strcspn(s, ",");

		if (n && !strncmp(what, s, n))
			return secure;
	}
	return !secure;
}

static bool
may(const char *what)
{
	if (!allowed(what))
		say("that isn't allowed here");
	return allowed(what);
}

/* ---- Keys ---- */

int
next_key(void)
{
	if (keys && *keys)
		return (unsigned char)*keys++;
	keys = NULL;
	return term_key(-1, -1);
}

static bool
ask_past(const char *question, char *buf, size_t size, struct term_past *past)
{
	if (keys) {
		size_t n = strcspn(keys, "\n");

		(void)strlcpy(buf, keys, n + 1 < size ? n + 1 : size);
		keys += n + (keys[n] == '\n');
		return true;
	}
	return term_ask_past(question, buf, size, past);
}

bool
ask(const char *question, char *buf, size_t size)
{
	return ask_past(question, buf, size, NULL);
}

static void draw(void);

static int
ask_key(const char *question)
{
	int key;

	say("%s", question);
	draw();
	*message = '\0';
	while ((key = next_key()) == KEY_NONE || key == KEY_RESIZE)
		;
	return key;
}

/* ---- Reading ---- */

/* Reads until there are more than n lines. ^C interrupts it. */
static bool
want_lines(size_t n)
{
	while (text.count <= n && !text.at_end) {
		int ready = term_wait(text.is_file ? 0 : 200, text.fd);

		if (ready < 0) {
			if (opt.quit_intr)
				exit(2);
			say("stopped reading");
			return false;
		}
		if (ready || text.is_file)
			(void)text_more();
	}
	return true;
}

static void
want_all(void)
{
	(void)want_lines(SIZE_MAX - 1);
}

/* ---- Drawing ---- */

char
mark_at(const struct line *l)
{
	for (int i = 'A'; i <= 'z'; i++)
		if (marks[i].set && marks[i].file == name_now && marks[i].at == l->at)
			return (char)i;
	return 0;
}

static int
text_rows(void)
{
	return term_rows > 1 ? term_rows - 1 : 1;
}

/* Where lines that were looked for go. */
int
target_row(void)
{
	int rows = text_rows() - opt.header, row;

	if (opt.target > -1 && opt.target < 1)
		row = (int)(opt.target * rows);
	else
		row = (int)opt.target + (opt.target < 0 ? rows : -1);
	return row < 0 ? 0 : row >= rows ? rows - 1 : row;
}

static void
draw_line(size_t i, size_t row, int at)
{
	struct line l = text_line(i);

	term_printf("\033[%d;1H", at + 1);
	if (opt.status) {
		char c = row ? 0 : mark_at(&l), s[2] = { c ? c : '*', '\0' };

		if (c || (shape.found && !row && !pattern.not))
			look_put("M", s);
		else
			term_puts(" ");
		term_printf("%*s", opt.status_width - 1, "");
	}
	if (opt.numbers == 2) {
		char s[32];

		if (row || l.more)
			*s = '\0';
		else
			(void)snprintf(s, sizeof(s), "%ju", (uintmax_t)l.number);
		term_printf("%*s", opt.number_width - (int)strlen(s), "");
		look_put("N", s);
		term_puts(" ");
	}
	if (i == unread && shape.n)
		for (size_t k = 0; k < shape.n; k++)
			shape.g[k].style.flags ^= REVERSE;
	look_row(&shape, row);
	term_puts("\033[K");
}

static void
draw_status(void)
{
	char status[1024];
	const char *s, *part = *message ? "E" : "P";
	int len, w, used = 0;
	uint32_t c;

	s = opt.prompts[opt.prompt];
	if (*message)
		(void)snprintf(status, sizeof(status), "%s", message);
	else if (s) {
		s = prompt_make(s);
		if (opt.more)
			(void)snprintf(status, sizeof(status), "--More--%s%s%s",
			    *s ? "(" : "", s, *s ? ")" : "");
		else
			(void)snprintf(status, sizeof(status), "%s", *s ? s : ":");
	} else {
		/* Of a long path, the end says most. */
		const char *what = strcmp(name, "-") ? name : "standard input";
		int room = term_cols / 3, n = (int)strlen(what);

		len = snprintf(status, sizeof(status), "%s%.200s",
		    n > room ? "..." : "", what + (n > room ? n - room : 0));
		if (name_count > 1)
			len += snprintf(status + len, sizeof(status) - (size_t)len,
			    " (%d of %d)", name_now + 1, name_count);
		if (text.count)
			len += snprintf(status + len, sizeof(status) - (size_t)len,
			    "  line %ju", (uintmax_t)text_line(top).number);
		if (end_visible)
			len += snprintf(status + len, sizeof(status) - (size_t)len,
			    "  (end)");
		else if (text.at_end) {
			len += snprintf(status + len, sizeof(status) - (size_t)len,
			    " of %ju  %s%%", (uintmax_t)text.last,
			    prompt_make("%pb"));
		}
		(void)snprintf(status + len, sizeof(status) - (size_t)len,
		    "  h: help  q: quit");
	}
	term_printf("\033[%d;1H\033[K", term_rows);
	if (filter_count && !*message) {
		term_puts("& ");
		used = 2;
	}
	/* Only what fits, and nothing that the terminal would act on. */
	for (len = 0; status[len];) {
		size_t n = utf8_read(status + len, strlen(status + len), &c, &w);

		if (used + w >= term_cols)
			break;
		if (c == UTF8_BAD || c < ' ' || c == 0x7f)
			status[len] = '?';
		used += w;
		len += (int)n;
	}
	status[len] = '\0';
	look_put(part, status);
}

static void
draw(void)
{
	static struct shown *new;
	static size_t room, new_room;
	int rows = text_rows(), used = 0, moved = 0, was = shown_count;
	size_t i, row = top_row;

	if (!screen_open)
		return;
	shown = grow(shown, &room, (size_t)rows, sizeof(*shown));
	new = grow(new, &new_room, (size_t)rows, sizeof(*new));
	term_puts("\033[?25l");

	/* First what goes where. */
	if (opt.header) {
		size_t first = opt.header_at ? text_number(opt.header_at) : 0;

		for (; used < opt.header && used < rows - 1 && first + (size_t)used <
		    text.count; used++)
			new[used] = (struct shown){ first + (size_t)used, 0, false };
		if (top < first + (size_t)used)
			top = first + (size_t)used;
	}
	for (i = top; used < rows && i < text.count; i++, row = 0) {
		look_line(&shape, i);
		for (; row < shape.rows && used < rows; row++)
			new[used++] = (struct shown){ i, row, false };
		if (row < shape.rows)
			break;
	}
	end_visible = text.at_end && i >= text.count;
	for (; used < rows; used++)
		new[used] = (struct shown){ 0, 0, true };

	/* Without a second screen, what was read stays above. */
	if (opt.same_screen && was == rows && !opt.header) {
		for (moved = 0; moved < rows && (shown[moved].line != new[0].line ||
		    shown[moved].row != new[0].row || shown[moved].none); moved++)
			;
		if (moved && moved < rows) {
			term_printf("\033[%d;1H\033[K", term_rows);
			for (int k = 0; k < moved; k++)
				term_puts("\n");
		}
	}
	memcpy(shown, new, (size_t)rows * sizeof(*new));
	shown_count = rows;

	for (int k = 0; k < rows; k++) {
		if (new[k].none) {
			term_printf("\033[%d;1H", k + 1);
			if (!opt.no_tilde)
				look_put("T", "~");
			term_puts("\033[K");
			continue;
		}
		look_line(&shape, new[k].line);
		do
			draw_line(new[k].line, new[k].row, k);
		while (k + 1 < rows && !new[k + 1].none && new[k + 1].line ==
		    new[k].line && new[k + 1].row && ++k);
	}
	draw_status();
}

static void
screen(bool on)
{
	if (on) {
		term_open(!opt.same_screen);
		term_mouse(opt.mouse);
		/* What's there stays, further up. */
		if (opt.same_screen) {
			term_printf("\033[%d;1H", term_rows);
			for (int i = 1; i < term_rows; i++)
				term_puts("\n");
		}
	} else {
		if (screen_open)
			term_printf("\033[%d;1H\033[K", term_rows);
		term_close();
	}
	screen_open = on;
	shown_count = 0;
}

/* Everything as it looked, but on the ordinary screen. */
static void
print_rows(size_t from, size_t row, size_t max)
{
	size_t n = 0;

	term_open(0);
	for (size_t i = from; i < text.count && n < max; i++, row = 0) {
		look_line(&shape, i);
		for (; row < shape.rows && n < max; row++, n++) {
			look_row(&shape, row);
			/* A full row goes on below by itself. */
			if (row + 1 == shape.rows || n + 1 == max || opt.wrap_words)
				term_puts("\r\n");
		}
	}
	term_close();
}

/* ---- Moving ---- */

/* Moves the view by whole rows. */
static size_t
move_down(size_t n)
{
	size_t moved = 0;

	while (moved < n) {
		if (!want_lines(top + 1) && top + 1 >= text.count)
			break;
		if (top >= text.count)
			break;
		look_line(&shape, top);
		if (top_row + 1 < shape.rows)
			top_row++;
		else if (top + 1 < text.count) {
			top++;
			top_row = 0;
		} else
			break;
		moved++;
	}
	return moved;
}

static void
move_up(size_t n)
{
	while (n--) {
		if (top_row)
			top_row--;
		else if (top) {
			look_line(&shape, --top);
			top_row = shape.rows - 1;
		} else
			break;
	}
}

/* Puts the last line at the bottom of the screen. */
static void
go_to_end(void)
{
	int room = text_rows() - opt.header;

	if (!text.count)
		return;
	top = text.count - 1;
	look_line(&shape, top);
	top_row = shape.rows - 1;
	move_up(room > 1 ? (size_t)room - 1 : 0);
}

static bool
after(size_t a, size_t a_row, size_t b, size_t b_row)
{
	return a > b || (a == b && a_row > b_row);
}

static void
quit(void)
{
	leaving = true;
}

/* Moves down, but not past the point where the last line is at the bottom. */
static void
scroll_down(size_t n, bool beyond)
{
	size_t end_top, end_row, old_top = top, old_row = top_row;

	if (end_visible && !beyond) {
		if (opt.quit_at_eof) {
			if (name_now + 1 < name_count)
				(void)open_file(name_now + 1);
			else
				quit();
		} else if (name_now + 1 < name_count)
			say("(end)  :n goes to the next file");
		return;
	}
	(void)move_down(n);
	(void)want_lines(top + (size_t)term_rows);
	if (beyond || !text.at_end || top + (size_t)term_rows < text.count)
		return;
	end_top = top;
	end_row = top_row;
	go_to_end();
	if (after(top, top_row, end_top, end_row)) {
		top = end_top;		/* Not that far yet. */
		top_row = end_row;
	} else if (after(old_top, old_row, top, top_row)) {
		top = old_top;
		top_row = old_row;
	}
}

static void
mark_set(int c, int row)
{
	if (!text.count || row >= shown_count || shown[row].none)
		return;
	marks[c] = (struct mark){ .at = text_line(shown[row].line).at,
	    .file = name_now, .row = row, .set = true };
}

/* From here, '' goes back. */
static void
leave(void)
{
	if (text.count)
		marks['\''] = (struct mark){ .at = text_line(top).at,
		    .file = name_now, .set = true };
}

/* Shows line i, in the row that's for it. */
static void
show_line(size_t i, int row)
{
	top = i;
	top_row = 0;
	move_up((size_t)row);
	(void)want_lines(top + (size_t)term_rows);
}

static void
go_to_line(uint64_t number)
{
	while (text.last < number && !text.at_end && want_lines(text.count))
		;
	if (!text.count)
		return;
	if (number > text.last)
		say("there are only %ju lines", (uintmax_t)text.last);
	show_line(text_number(number), target_row());
}

static void
go_to_byte(uint64_t at)
{
	while (text.size <= at && !text.at_end && want_lines(text.count))
		;
	if (text.count)
		show_line(text_find(at), target_row());
}

static void
go_to_mark(int c, int row)
{
	struct mark m;

	if (c == '\'' || c == CTRL_KEY('x'))
		c = '\'';
	else if (c == '^') {
		leave();
		top = top_row = 0;
		return;
	} else if (c == '$') {
		leave();
		want_all();
		go_to_end();
		return;
	} else if (c > 'z' || !isalpha(c)) {
		say("a mark is a letter");
		return;
	}
	if (!(m = marks[c]).set) {
		say("there's no mark %c", c);
		return;
	}
	leave();
	if (m.file != name_now && !open_file(m.file))
		return;
	go_to_byte(m.at);
	if (text.count)
		show_line(text_find(m.at), row > 0 ? row - 1 : m.row);
}

/* ---- Searching ---- */

/* A match can be far into a line: then that part of it is shown. */
static void
show_match(size_t i)
{
	int at = 0, room = term_cols - look_gutter();
	size_t a, b, k, row = 0;

	look_line(&shape, i);
	if (pattern.not || !pattern_find(&pattern, shape.text, shape.len, 0, &a, &b))
		return;
	for (k = 0; k < shape.n && shape.g[k].at < a; k++)
		at += shape.g[k].width;
	if (opt.chop) {
		if (at < shift || at >= shift + room - 1)
			shift = at > room / 2 ? at - room / 2 : 0;
		return;
	}
	while (row + 1 < shape.rows && shape.row[row + 1] <= k)
		row++;
	if (row >= (size_t)(text_rows() - opt.header - target_row())) {
		top = i;
		top_row = row;
	}
}

/* The n-th line that fits, from line i on. Leaves the view if there's none. */
static void
search(bool up, size_t i, bool inside, long n)
{
	size_t len, start = i;
	bool wrapped = false;
	int file = name_now, was = name_now;

	if (!pattern.text) {
		say("nothing to search for yet: type / first");
		return;
	}
	highlight = opt.hilite != 2;
	for (;; inside = false) {
		if (!inside && up && !i--)
			;
		else {
			if (!inside && !up)
				i++;
			if (!want_lines(i))
				return;
			if (i < text.count) {
				struct line l = text_line(i);
				const char *p = text_bytes(l.at, l.len, &len);

				p = look_plain(p, l.len, &len);
				if (pattern_fits(&pattern, p, len) && --n <= 0)
					break;
				if (wrapped && i == start)
					goto none;
				continue;
			}
		}
		/* At an end of this file. */
		if (search_files && open_file(file += up ? -1 : 1)) {
			if (up)
				want_all();
		} else if (search_wraps && !wrapped && !search_files) {
			wrapped = true;
			if (up)
				want_all();
		} else
			goto none;
		i = up ? text.count : 0;
		if (!up) {
			inside = true;
			i = SIZE_MAX;
		}
	}
	if (name_now == was)
		leave();
	show_line(i, target_row());
	if (opt.hilite == 1)
		unread = i;
	show_match(i);
	return;
none:
	if (name_now != was)
		(void)open_file(was);
	*message = '\0';
	say("not found: %.200s", pattern.text);
}

static size_t
visible(bool last)
{
	int i = last ? shown_count - 1 : target_row();

	while (i > 0 && (i >= shown_count || shown[i].none))
		i--;
	return shown_count ? shown[i].line : top;
}

static void
search_again(bool up, long n)
{
	size_t i = opt.skip ? visible(!up) : visible(false);

	/* If it's near the end of the file, it couldn't go to its row. */
	search(up, opt.target != 0 || opt.skip ? i : top, false, n);
}

/* The characters before a pattern that change how it's meant. */
static const char *
modifiers(const char *s, bool *not, bool *plain, bool *first, bool *stay)
{
	for (const char *d = opt.search; d && *d; d++)
		switch (toupper((unsigned char)*d)) {
		case 'E': search_files = true; break;
		case 'F': *first = true; break;
		case 'K': *stay = true; break;
		case 'N': *not = true; break;
		case 'R': *plain = true; break;
		case 'W': search_wraps = true; break;
		}
	for (;; s++)
		switch (*s) {
		case CTRL_KEY('n'): case '!': *not = true; break;
		case CTRL_KEY('e'): case '*': search_files = true; break;
		case CTRL_KEY('f'): case '@': *first = true; break;
		case CTRL_KEY('k'): *stay = true; break;
		case CTRL_KEY('r'): *plain = true; break;
		case CTRL_KEY('w'): search_wraps = true; break;
		case CTRL_KEY('s'):
			if (s[1])
				s++;
			break;
		case CTRL_KEY('l'): return s + 1;
		default: return s;
		}
}

static void
search_for(const char *s, bool up, bool files, long n)
{
	bool not = false, plain = false, first = false, stay = false;

	backwards = up;
	search_files = files;
	search_wraps = false;
	s = modifiers(s, &not, &plain, &first, &stay);
	if (*s && !pattern_set(&pattern, s, plain))
		return;
	if (*s)
		pattern.not = not;
	highlight = opt.hilite != 2;
	if (stay)
		return;
	if (first && open_file(up ? name_count - 1 : 0)) {
		if (up)
			want_all();
		search(up, up ? text.count : 0, !up, n);
	} else if (!*s)
		search_again(up, n);
	else if (opt.skip)
		search(up, visible(!up), false, n);
	else
		search(up, up ? visible(true) : top, true, n);
}

static void
ask_search(bool up, bool files, long n)
{
	char buf[256] = "";

	if (ask_past(files ? up ? "Search up in all files: " :
	    "Search in all files: " : up ? "Search up: " : "Search: ", buf,
	    sizeof(buf), &past_searches))
		search_for(buf, up, files, n);
}

/* Once the lines that are left out have changed. */
static void
lines_again(void)
{
	uint64_t at = text.count ? text_line(top).at : 0;

	text_again();
	top = top_row = 0;
	if (at)
		go_to_byte(at);
}

static void
ask_filter(void)
{
	char buf[256] = "";
	bool not = false, plain = false, none;
	static size_t room;
	const char *s;
	struct pattern p = { 0 };

	if (!ask_past("Only lines with: ", buf, sizeof(buf), &past_searches))
		return;
	s = modifiers(buf, &not, &plain, &none, &none);
	if (!*s)
		filter_count = 0;
	else if (pattern_set(&p, s, plain)) {
		p.not = not;
		filters = grow(filters, &room, filter_count + 1, sizeof(*filters));
		filters[filter_count++] = p;
	} else
		return;
	lines_again();
	(void)want_lines((size_t)term_rows);
	if (!text.count)
		say("there are no such lines");
}

/* From the n-th bracket of the top or bottom line to the one that matches. */
static void
bracket(char open, char close, bool up, long n)
{
	size_t i = visible(up), at, len;
	struct line l = text_line(i);
	const char *p = text_bytes(l.at, l.len, &len);
	long deep = 0;

	if (!text.count)
		return;
	if (n < 1)
		n = 1;
	for (at = up ? l.len : 0; up ? at > 0 : at < l.len; at += !up) {
		at -= up;
		if (p[at] == (up ? close : open) && !--n)
			break;
	}
	if (n) {
		say("there's no %c in the %s line", up ? close : open, up ? "bottom" :
		    "top");
		return;
	}
	/* Both ends of it are counted. */
	at += up;
	for (;;) {
		for (; up ? at > 0 : at < l.len; at += !up) {
			at -= up;
			deep += p[at] == (up ? close : open);
			deep -= p[at] == (up ? open : close);
			if (!deep) {
				leave();
				show_line(i, up ? 0 : text_rows() - 1);
				return;
			}
		}
		if (up ? !i-- : (!want_lines(++i) || i >= text.count))
			break;
		l = text_line(i);
		p = text_bytes(l.at, l.len, &len);
		at = up ? l.len : 0;
	}
	say("it has no match");
}

/* ---- Other programs ---- */

/* %s becomes the names, quoted, one after another. */
static char *
command_make(const char *s, const char *a, const char *b)
{
	char *q[2] = { prompt_quote(a), prompt_quote(b ? b : "") }, *to, *p;
	int n = 0;

	if (!q[0] || !q[1] || !(to = p = malloc(strlen(s) * (strlen(q[0]) +
	    strlen(q[1]) + 1) + 1)))
		err(1, NULL);
	for (; *s; s++) {
		if (*s == '%' && s[1] == 's') {
			p = stpcpy(p, q[n < 1 ? 0 : 1]);
			n++;
			s++;
		} else {
			if (*s == '%' && s[1] == '%')
				s++;
			*p++ = *s;
		}
	}
	*p = '\0';
	free(q[0]);
	free(q[1]);
	return to;
}

static const char *
shell(void)
{
	const char *s = getenv("SHELL");

	return s && *s ? s : "/bin/sh";
}

/* in and out are what it reads from and writes to, or -1. */
static pid_t
start(const char *sh, const char *command, int in, int out)
{
	pid_t pid = fork();

	if (pid)
		return pid;
	if (in >= 0)
		(void)dup2(in, STDIN_FILENO);
	if (out >= 0)
		(void)dup2(out, STDOUT_FILENO);
	(void)signal(SIGPIPE, SIG_DFL);
	if (*command)
		execl(sh, sh, "-c", command, (char *)NULL);
	else
		execl(sh, sh, (char *)NULL);
	_exit(127);
}

static int
finish(pid_t pid)
{
	int status = -1;

	while (pid > 0 && waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	return status;
}

/* Runs a command on the ordinary screen, with some lines as its input. */
static void
run(const char *command, bool pipe_it, uint64_t from, uint64_t to, bool wait)
{
	int fd[2] = { -1, -1 }, tty = -1;
	pid_t pid;

	if (pipe_it && pipe(fd)) {
		say("%s", strerror(errno));
		return;
	}
	screen(false);
	if (!pipe_it && !isatty(STDIN_FILENO))
		tty = open("/dev/tty", O_RDWR | O_CLOEXEC);
	if (pipe_it)
		(void)fcntl(fd[1], F_SETFD, FD_CLOEXEC);
	pid = start(shell(), command, pipe_it ? fd[0] : tty, -1);
	if (pipe_it) {
		(void)close(fd[0]);
		while (from < to) {
			size_t n;
			const char *p = text_bytes(from, 1, &n);
			ssize_t k;

			if (n > to - from)
				n = (size_t)(to - from);
			if (!n || (k = write(fd[1], p, n)) < 0)
				break;
			from += (uint64_t)k;
		}
		(void)close(fd[1]);
	}
	if (tty >= 0)
		(void)close(tty);
	(void)finish(pid);
	if (wait) {
		(void)printf("done  (press Return)");
		(void)fflush(stdout);
		term_open(0);
		while (term_key(-1, -1) == KEY_NONE)
			;
		term_close();
		(void)printf("\n");
		(void)fflush(stdout);
	}
	screen(true);
}

/* % is this file, and # the one before it. */
static char *
names_in(const char *s)
{
	size_t n = strlen(s), a = strlen(name), b = last_name ? strlen(last_name) : 0;
	char *to = malloc(n * (a + b + 1) + 1), *p = to;

	if (!to)
		err(1, NULL);
	for (; *s; s++) {
		if ((*s == '%' || *s == '#') && s[1] == *s)
			s++;
		else if (*s == '%' || (*s == '#' && last_name)) {
			p = stpcpy(p, *s == '%' ? name : last_name);
			continue;
		}
		*p++ = *s;
	}
	*p = '\0';
	return to;
}

static void
ask_shell(bool as_prompt)
{
	char buf[1024] = "", *command;
	bool wait = true;
	const char *s = buf;

	if (!may("shell") || !ask_past(as_prompt ? "#" : "!", buf, sizeof(buf),
	    &past_commands))
		return;
	if (*s == CTRL_KEY('p')) {
		wait = false;
		s++;
	}
	if (*s == '!' && last_command)
		command = strdup(last_command);
	else
		command = as_prompt ? strdup(prompt_make(s)) : names_in(s);
	if (!command)
		return;
	free(last_command);
	last_command = command;
	run(command, false, 0, 0, wait && *command);
}

static bool
mark_range(int c, uint64_t *from, uint64_t *to)
{
	struct line first = text_line(top), last = text_line(visible(true));
	uint64_t at;

	*from = first.at;
	*to = last.at + last.len + 1;
	if (c == '.' || c == '\r' || c == '\n')
		return true;
	if (c == '^')
		*from = 0;
	else if (c == '$') {
		want_all();
		*to = text.size;
	} else if (c < 0 || c > 'z' || !isalpha(c) || !marks[c].set ||
	    marks[c].file != name_now) {
		say("there's no such mark");
		return false;
	} else if ((at = marks[c].at) < *from)
		*from = at;
	else {
		first = text_line(text_find(at));
		*to = first.at + first.len + 1;
	}
	if (*to > text.size)
		*to = text.size;
	return true;
}

static void
ask_pipe(void)
{
	char buf[1024] = "", *command;
	uint64_t from, to;
	int c;

	if (!may("pipe") || !text.count)
		return;
	c = ask_key("from here to which mark? (. is the screen, ^ the start, $ the end)");
	if (c == '\033' || !mark_range(c, &from, &to) ||
	    !ask_past("!", buf, sizeof(buf), &past_commands) || !*buf)
		return;
	command = names_in(buf);
	run(command, true, from, to, true);
	free(command);
}

static void
save(const char *path, bool over)
{
	int fd;

	if (!may("logfile"))
		return;
	if (text.is_file) {
		say("this is a file already");
		return;
	}
	if (!over && !access(path, F_OK)) {
		char question[200];

		(void)snprintf(question, sizeof(question),
		    "%.100s is there already. Replace it? (y/n)", path);
		if (ask_key(question) != 'y')
			return;
	}
	if ((fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666)) < 0) {
		say("%s: %s", path, strerror(errno));
		return;
	}
	for (uint64_t at = 0; at < text.size;) {
		size_t n;
		const char *p = text_bytes(at, 1, &n);
		ssize_t k = write(fd, p, n);

		if (k <= 0) {
			say("%s: %s", path, strerror(errno));
			break;
		}
		at += (uint64_t)k;
	}
	/* And whatever is still to come. */
	if (text.log >= 0)
		(void)close(text.log);
	text.log = fd;
}

static void
edit(void)
{
	const char *s = getenv("LESSEDIT");
	uint64_t number;
	char *command;

	if (!may("edit"))
		return;
	if (!text.is_file || !strcmp(name, "-") || replacement) {
		say("this isn't a file");
		return;
	}
	number = text.count ? text_line(visible(false)).number : 1;
	command = strdup(prompt_make(s && *s ? s : "%E ?lj+%lj. %g"));
	if (command)
		run(command, false, 0, 0, false);
	free(command);
	if (open_file(name_now))
		go_to_line(number);
}

/* ---- Files ---- */

static void
close_file(void)
{
	const char *s = getenv("LESSCLOSE");

	text_close();
	if (opener > 0) {
		(void)finish(opener);
		opener = 0;
	}
	if (replacement && s && *s && allowed("lessopen")) {
		char *command = command_make(s, name, replacement);

		(void)finish(start(shell(), command, -1, -1));
		free(command);
	}
	free(replacement);
	replacement = NULL;
}

/* $LESSOPEN's command may have something to show in place of a file. Returns what to
 * read, or -1 if it's the file itself. */
static int
open_other(const char *path, const char *how, char *first, size_t *n)
{
	bool piped = *how == '|', strict = piped && how[1] == '|';
	int fd[2], new;
	char *command;
	ssize_t k;

	how += piped + strict;
	if (*how == '-')
		how++;
	else if (!strcmp(path, "-"))
		return -1;
	if (pipe2(fd, O_CLOEXEC))
		return -1;
	command = command_make(how, path, NULL);
	opener = start(shell(), command, -1, fd[1]);
	free(command);
	(void)close(fd[1]);
	while ((k = read(fd[0], first, *n)) < 0 && errno == EINTR)
		;
	*n = k > 0 ? (size_t)k : 0;
	if (piped && *n) {
		replacement = strdup("-");
		return fd[0];
	}
	if (!piped) {
		while (*n && first[*n - 1] == '\n')
			--*n;
		first[*n] = '\0';
		*n = 0;
	}
	k = finish(opener);
	opener = 0;
	if (piped && strict && !k) {
		replacement = strdup("-");
		return fd[0];
	}
	(void)close(fd[0]);
	if (piped || !*first || (new = open(first, O_RDONLY | O_CLOEXEC)) < 0)
		return -1;
	replacement = strdup(first);
	return new;
}

static bool
is_binary(const char *p, size_t n)
{
	size_t odd = 0, k;
	struct style st;
	uint32_t c;
	int w;

	(void)st;
	if (n > 1024)
		n = 1024;
	for (size_t i = 0; i < n; i += k) {
		k = utf8_read(p + i, n - i, &c, &w);
		if (!c)
			return true;
		odd += (c == UTF8_BAD && i + 4 < n) || (c < ' ' &&
		    !strchr("\t\n\r\b\033\f\v", (int)c));
	}
	return odd > 5 && odd * 20 > n;
}

/* Opens file number i of the list. If it can't be, the one that's open stays. */
static bool
open_file(int i)
{
	static char first[65536 + 1];
	const char *path, *how = getenv("LESSOPEN");
	char *was = replacement;
	pid_t was_opener = opener;
	struct stat st;
	size_t n = sizeof(first) - 1;
	int new = -1, old_now = name_now;
	bool is_file;

	if (i < 0 || i >= name_count)
		return false;
	path = names[i];
	replacement = NULL;
	opener = 0;
	*first = '\0';
	if (how && *how && !opt.no_open && allowed("lessopen"))
		new = open_other(path, how, first, &n);
	if (!replacement)
		n = 0;
	if (new < 0) {
		new = strcmp(path, "-") ? open(path, O_RDONLY | O_CLOEXEC |
		    O_NONBLOCK) : STDIN_FILENO;
		if (new > STDIN_FILENO)
			(void)fcntl(new, F_SETFL, 0);
	}
	if (new < 0 || fstat(new, &st)) {
		say("%s: %s", path, strerror(errno));
		goto no;
	}
	if (S_ISDIR(st.st_mode)) {
		say("%s is a directory", path);
		goto no;
	}
	is_file = S_ISREG(st.st_mode) && lseek(new, 0, SEEK_CUR) == 0;
	if (!is_file && !S_ISREG(st.st_mode) && new != STDIN_FILENO && !replacement &&
	    !opt.force && !S_ISFIFO(st.st_mode)) {
		say("%s isn't an ordinary file (-f opens it anyway)", path);
		goto no;
	}
	if (is_file) {
		ssize_t k = pread(new, first, 1024, 0);

		n = k > 0 ? (size_t)k : 0;
	}
	if (!opt.force && isatty(STDOUT_FILENO) && is_binary(first, n)) {
		char question[200];
		int key;

		(void)snprintf(question, sizeof(question),
		    "%.100s may not be text. Show it anyway? (y/n)", path);
		if (!screen_open) {
			(void)fprintf(stderr, "%s ", question);
			term_open(0);
			key = term_key(-1, -1);
			term_close();
			(void)fprintf(stderr, "\n");
		} else
			key = ask_key(question);
		if (key != 'y' && key != 'Y') {
			say("%s isn't text", path);
			goto no;
		}
	}
	if (name && name != path && strcmp(name, path)) {
		free(last_name);
		last_name = strdup(name);
	}
	{
		char *now = replacement;
		pid_t now_opener = opener;

		replacement = was;
		opener = was_opener;
		if (name) {
			leave();
			marks['\''].file = old_now;
			close_file();
		}
		replacement = now;
		opener = now_opener;
	}
	name = path;
	name_now = i;
	text_open(new, is_file, first, is_file ? 0 : n);
	top = top_row = 0;
	shift = 0;
	new_file = true;
	unread = SIZE_MAX;
	shown_count = 0;
	if (opt.whole)
		want_all();
	return true;
no:
	if (new > STDIN_FILENO)
		(void)close(new);
	free(replacement);
	replacement = was;
	opener = was_opener;
	return false;
}

static void
next_file(long step)
{
	long i = name_now + step;

	if (i < 0 || i >= name_count)
		say("there is no %s file", step > 0 ? "next" : "previous");
	else
		(void)open_file((int)i);
}

/* Puts another file into the list, after this one. */
static bool
add_file(const char *path)
{
	char **new = reallocarray(NULL, (size_t)name_count + 2, sizeof(*names));
	int at = name_count ? name_now + 1 : 0;

	if (!new || !(path = strdup(path)))
		err(1, NULL);
	memcpy(new, names, (size_t)at * sizeof(*names));
	new[at] = (char *)(uintptr_t)path;
	memcpy(new + at + 1, names + at, (size_t)(name_count - at) * sizeof(*names));
	names = new;
	name_count++;
	return true;
}

static void
ask_file(void)
{
	char buf[1024] = "", *s;
	glob_t g;

	if (!may("examine") || !ask_past("File: ", buf, sizeof(buf), &past_files))
		return;
	if (!*buf) {
		(void)open_file(name_now);
		return;
	}
	s = names_in(buf + strspn(buf, " "));
	if (!glob(s, GLOB_NOCHECK | GLOB_TILDE, NULL, &g)) {
		int at = name_now + 1;

		for (size_t i = g.gl_pathc; i--;)
			(void)add_file(g.gl_pathv[i]);
		if (!open_file(at) && name_count > 1) {
			name_count--;
			memmove(names + at, names + at + 1, (size_t)(name_count - at) *
			    sizeof(*names));
		}
		globfree(&g);
	}
	free(s);
}

static void
drop_file(void)
{
	int i = name_now;

	if (name_count < 2) {
		say("it's the only file");
		return;
	}
	if (!open_file(i + 1 < name_count ? i + 1 : i - 1))
		return;
	name_count--;
	memmove(names + i, names + i + 1, (size_t)(name_count - i) * sizeof(*names));
	for (int k = 0; k < 128; k++) {
		if (marks[k].file == i)
			marks[k].set = false;
		marks[k].file -= marks[k].file > i;
	}
	name_now -= name_now > i;
}

/* ---- Tags, from ctags(1) ---- */

static bool
tag_show(int i)
{
	struct pattern p = { 0 };
	const char *s;
	int at;

	if (i < 0 || i >= tag_count) {
		say(tag_count ? "that's all of them" : "no tag was looked for");
		return false;
	}
	for (at = 0; at < name_count && strcmp(names[at], tags[i].file); at++)
		;
	if (at == name_count)
		(void)add_file(tags[i].file);
	if ((at != name_now || !name) && !open_file(at == name_count - 1 && name ?
	    name_now + 1 : at))
		return false;
	tag_now = i;
	s = tags[i].what;
	if (isdigit((unsigned char)*s)) {
		go_to_line(strtoull(s, NULL, 10));
		return true;
	}
	/* It's the whole line, in the form of a simple pattern. */
	if (!pattern_set(&p, s, true))
		return false;
	for (size_t k = 0, n; want_lines(k) && k < text.count; k++) {
		struct line l = text_line(k);

		if (pattern_fits(&p, text_bytes(l.at, l.len, &n), l.len)) {
			show_line(k, target_row());
			return true;
		}
	}
	say("the tag's line isn't there anymore");
	return true;
}

static bool
tag_find(const char *tag)
{
	FILE *f;
	char *line = NULL, *file, *what, *to, end;
	const char *path = opt.tags ? opt.tags : "tags";
	size_t room = 0, n = strlen(tag), cap = 0;

	if (!may("tags"))
		return false;
	if (!(f = fopen(path, "re"))) {
		say("%s: %s", path, strerror(errno));
		return false;
	}
	tags = NULL;
	tag_count = 0;
	while (getline(&line, &room, f) > 0) {
		if (strncmp(line, tag, n) || line[n] != '\t')
			continue;
		file = line + n + 1;
		if (!(what = strchr(file, '\t')))
			continue;
		*what++ = '\0';
		end = *what;
		if (end == '/' || end == '?') {
			/* "/^the line$/", with \ before some characters. */
			what += 1 + (what[1] == '^');
			to = what;
			for (const char *s = what; *s && *s != end && *s != '\n'; s++) {
				if (*s == '\\' && s[1])
					s++;
				else if (*s == '$' && s[1] == end)
					break;
				*to++ = *s;
			}
			*to = '\0';
		}
		tags = grow(tags, &cap, (size_t)tag_count + 1, sizeof(*tags));
		tags[tag_count++] = (struct tag){ strdup(file), strdup(what) };
	}
	free(line);
	(void)fclose(f);
	if (!tag_count)
		say("there's no tag \"%s\"", tag);
	return tag_count > 0;
}

/* ---- Waiting for more ---- */

/* 1: a line that fits rings the bell. 2: and then it stops. */
static void
follow(int bell)
{
	struct stat now, st;
	int ticks = 0;

	for (;;) {
		size_t was = text.count, n;
		int key;

		if (text.is_file) {
			/* It may have been cut off, or there's a new one. */
			if (!fstat(text.fd, &st) && ((uint64_t)st.st_size < text.size ||
			    (opt.follow_name && ++ticks % 8 == 0 && strcmp(name, "-") &&
			    !stat(name, &now) && (now.st_ino != st.st_ino ||
			    now.st_dev != st.st_dev)))) {
				(void)open_file(name_now);
				was = 0;
			}
			do {
				(void)text_more();
			} while (!text.at_end);
		} else
			while (!text.at_end && term_key(0, text.fd) == KEY_INPUT &&
			    text_more())
				;
		if (text.at_end && !text.is_file && opt.close_follow)
			break;
		go_to_end();
		if (!*message) {
			if (opt.prompts[WAITING])
				say("%s", prompt_make(opt.prompts[WAITING]));
			else
				say("%.*s  waiting for more; press a key to stop",
				    200, strcmp(name, "-") ? name : "");
		}
		draw();
		for (; bell && pattern.text && was < text.count; was++) {
			struct line l = text_line(was);
			const char *p = text_bytes(l.at, l.len, &n);

			p = look_plain(p, l.len, &n);
			if (!pattern_fits(&pattern, p, n))
				continue;
			term_puts("\a");
			if (bell == 2) {
				*message = '\0';
				return;
			}
			break;
		}
		key = term_key(text.is_file ? 250 : -1, text.is_file || text.at_end ?
		    -1 : text.fd);
		if (key == KEY_HANGUP)
			exit(1);
		if (key == CTRL_KEY('c') && opt.quit_intr)
			exit(2);
		if (key != KEY_NONE && key != KEY_INPUT && key != KEY_RESIZE)
			break;
	}
	*message = '\0';
}

/* ---- Help ---- */

static const char *const help_text[] = {
	"  Space, PgDn, f    a screen down            b, PgUp      a screen up",
	"  d, u              half a screen down, up   j, k, arrows a row down, up",
	"  g, Home           the start                G, End       the end",
	"  42g               line 42                  50%          halfway",
	"  ma, 'a            mark a place as a, go there; '' goes back",
	"  {  (  [           from one in the top line to the one that closes it",
	"",
	"  /, ?              search down, up          n, N         again, the other way",
	"                    first !: lines without it; *: in all files; ^R: as it is",
	"  &                 show only some lines     ESC u        highlight or don't",
	"",
	"  S                 cut long lines off       Left, Right  move sideways",
	"  #                 line numbers             F            wait for more",
	"  -i                change an option, as on the command line (_i shows it)",
	"  :n, :p, :e        next file, previous one, another one       =  where am I",
	"  v                 open it in $EDITOR       s            save a pipe's text",
	"  !, |a             run a command, or one that reads from here to mark a",
	"  q                 quit                     r, R         draw, read it again",
};

static void
help(void)
{
	term_puts("\033[?25l\033[m\033[2J");
	for (int i = 0; i < (int)KNOWN(help_text) && i < term_rows - 2; i++)
		term_printf("\033[%d;1H%.*s", i + 1, term_cols, help_text[i]);
	term_printf("\033[%d;1H\033[7m press a key to go back \033[m", term_rows);
	(void)next_key();
	term_puts("\033[2J");
}

static void
suspend(void)
{
	if (!may("stop"))
		return;
	screen(false);
	(void)kill(0, SIGTSTP);
	screen(true);
}

/* An option has changed while it's running. */
void
changed(int letter)
{
	switch (letter) {
	case 's':
		lines_again();
		break;
	case 'i':
		if (pattern.text) {
			char *s = strdup(pattern.text);
			bool not = pattern.not;

			if (s && pattern_set(&pattern, s, !pattern.regex))
				pattern.not = not;
			free(s);
		}
		break;
	case 'o':
		save(opt.log, opt.log_over);
		break;
	case 'p':
		search_for(opt.pattern, false, false, 1);
		break;
	case 't':
		if (tag_find(opt.tag))
			(void)tag_show(0);
		break;
	case 'H':
		if (opt.header && !opt.header_at)
			opt.header_at = text.count ? text_line(top).number : 1;
		break;
	}
	term_mouse(opt.mouse);
	top_row = 0;
	shift = opt.chop || opt.header || opt.header_cols ? shift : 0;
}

/* ---- Commands ---- */

static void
go_sideways(int way, size_t count)
{
	int room = term_cols - look_gutter();

	if (count)
		sideways = count;
	if (!opt.chop) {
		opt.chop = 1;
		top_row = 0;
	}
	shift += way * (int)(sideways ? sideways : opt.shift >= 1 ? (size_t)opt.shift :
	    opt.shift > 0 ? (size_t)(opt.shift * room) : (size_t)(room / 2));
	if (shift < 0)
		shift = 0;
}

static void
go_to_side(bool right)
{
	int width = 0;

	opt.chop = 1;
	for (int i = 0; right && i < shown_count && !shown[i].none; i++) {
		look_line(&shape, shown[i].line);
		if (shape.width > width)
			width = shape.width;
	}
	width -= term_cols - look_gutter();
	shift = width > 0 ? width : 0;
}

static void
end_command(size_t count)
{
	leave();
	if (count)
		go_to_line(count);
	else {
		want_all();
		go_to_end();
	}
}

static void
colon(size_t count)
{
	char buf[256] = "";

	switch (ask_key(":")) {
	case 'n': next_file(count ? (long)count : 1); break;
	case 'p': next_file(count ? -(long)count : -1); break;
	case 'x': (void)open_file(count ? (int)count - 1 : 0); break;
	case 'd': drop_file(); break;
	case 'e': ask_file(); break;
	case 'f': say("%s", prompt_make(opt.prompts[INFO])); break;
	case 't':
		if (ask("Tag: ", buf, sizeof(buf)) && *buf && tag_find(buf))
			(void)tag_show(0);
		break;
	case 'q': case 'Q': quit(); break;
	default: say("after : comes n, p, x, d, e, f, t, or q");
	}
}

/* ESC and a letter, or that with Alt. */
static void
escaped(int c, size_t count)
{
	size_t n = count ? count : 1;

	switch (c) {
	case 'v': move_up(count ? count : (size_t)text_rows()); break;
	case ' ':
		scroll_down(count ? count : (size_t)text_rows(), true);
		break;
	case 'b': move_up(count ? count : (size_t)text_rows()); break;
	case 'j':
		while (n-- && want_lines(top + 1) && top + 1 < text.count)
			top++;
		top_row = 0;
		break;
	case 'k':
		top = top > n ? top - n : 0;
		top_row = 0;
		break;
	case ')': case ']': go_sideways(1, count); break;
	case '(': go_sideways(-1, count); break;
	case '}': go_to_side(true); break;
	case '{': go_to_side(false); break;
	case '<': leave(); go_to_line(n); break;
	case '>': end_command(count); break;
	case 'G':
		leave();
		if (count)
			go_to_line(count);
		else
			go_to_end();
		break;
	case 'f': follow(1); break;
	case 'F': follow(2); break;
	case '/': ask_search(false, true, (long)n); break;
	case '?': ask_search(true, true, (long)n); break;
	case 'n': case 'N': {
		bool was = search_files;

		search_files = true;
		search_again(backwards != (c == 'N'), (long)n);
		search_files = was;
		break;
	}
	case 'u': highlight = !highlight; break;
	case 'U':
		highlight = false;
		free(pattern.text);
		pattern.text = NULL;
		break;
	case 'm':
		c = ask_key("clear which mark?");
		if (c > 0 && c < 128)
			marks[c].set = false;
		break;
	case CTRL_KEY('f'): case CTRL_KEY('b'): {
		int a = ask_key("the two brackets:"), b = next_key();

		if (a > ' ' && a < 128 && b > ' ' && b < 128)
			bracket((char)a, (char)b, c == CTRL_KEY('b'), (long)n);
		break;
	}
	}
}

/* One command. Returns whether the number before it is used up. */
static bool
command(int key, size_t count, double exact)
{
	size_t all = (size_t)(text_rows() - opt.header), page, n = count ? count : 1;
	size_t old_bottom = shown_count ? visible(true) : SIZE_MAX, old_top = top;
	int c;

	page = opt.window > 0 ? (size_t)opt.window : opt.window < 0 &&
	    term_rows + opt.window > 0 ? (size_t)(term_rows + opt.window) : all;
	if (key & KEY_ALT && (key & 0xffffff) < 0x200000) {
		escaped(key & 0xffffff, count);
		return true;
	}
	switch (key) {
	case '\033':
		c = ask_key("ESC");
		if (c == '\033' || c == CTRL_KEY('c'))
			break;
		escaped(c, count);
		break;
	case 'q': case 'Q':
		quit();
		break;
	case 'Z':
		if (ask_key("Z again quits") == 'Z')
			quit();
		break;
	case CTRL_KEY('c'):
		if (opt.quit_intr)
			exit(2);
		say("q quits");
		break;
	case KEY_HANGUP:
		exit(1);
	case 'z':
		if (count)
			opt.window = (int)(page = count);
		/* FALLTHROUGH */
	case ' ': case 'f': case CTRL_KEY('f'): case CTRL_KEY('v'): case KEY_PAGE_DOWN:
		scroll_down(count ? count : page, false);
		if (opt.unread && top != old_top && old_bottom < text.count)
			unread = old_bottom + 1;
		break;
	case 'w':
		if (count)
			opt.window = (int)(page = count);
		/* FALLTHROUGH */
	case 'b': case CTRL_KEY('b'): case KEY_PAGE_UP:
		move_up(count ? count : page);
		break;
	case 'd': case CTRL_KEY('d'): case 'u': case CTRL_KEY('u'):
		if (count)
			half = count;
		n = half ? half : (all + 1) / 2;
		if (key == 'd' || key == CTRL_KEY('d'))
			scroll_down(n, false);
		else
			move_up(n);
		if (opt.unread == 2 && top != old_top)
			unread = old_bottom + 1;
		break;
	case 'j': case 'e': case '\r': case '\n': case CTRL_KEY('n'):
	case CTRL_KEY('e'): case KEY_DOWN:
		scroll_down(n, false);
		break;
	case 'J':
		scroll_down(n, true);
		break;
	case 'k': case 'K': case 'y': case 'Y': case CTRL_KEY('y'): case CTRL_KEY('p'):
	case CTRL_KEY('k'): case KEY_UP:
		move_up(n);
		break;
	case KEY_WHEEL_DOWN:
		scroll_down((size_t)(opt.wheel > 0 ? opt.wheel : 1), false);
		break;
	case KEY_WHEEL_UP:
		move_up((size_t)(opt.wheel > 0 ? opt.wheel : 1));
		break;
	case KEY_HOME | KEY_CTRL: case KEY_HOME | KEY_SHIFT:
		shift = 0;
		/* FALLTHROUGH */
	case 'g': case '<': case KEY_HOME:
		leave();
		go_to_line(n);
		break;
	case 'G': case '>': case KEY_END:
		end_command(count);
		break;
	case KEY_END | KEY_CTRL: case KEY_END | KEY_SHIFT:
		end_command(count);
		draw();
		go_to_side(true);
		break;
	case 'p': case '%':
		leave();
		want_all();
		go_to_byte((uint64_t)((exact < 100 ? exact : 100) / 100 *
		    (double)(text.size ? text.size - 1 : 0)));
		break;
	case 'P':
		leave();
		go_to_byte(count);
		break;
	case '{': bracket('{', '}', false, (long)n); break;
	case '}': bracket('{', '}', true, (long)n); break;
	case '(': bracket('(', ')', false, (long)n); break;
	case ')': bracket('(', ')', true, (long)n); break;
	case '[': bracket('[', ']', false, (long)n); break;
	case ']': bracket('[', ']', true, (long)n); break;
	case 'm': case 'M':
		c = ask_key("mark this place as which letter?");
		if (c > 0 && c < 128 && isalpha(c)) {
			mark_set(c, key == 'm' ? opt.header : shown_count - 1);
			if (count && text.count) {
				go_to_line(0);
				marks[c] = (struct mark){ .at = text_line(
				    text_number(count)).at, .file = name_now,
				    .set = true };
				top = old_top;
			}
		} else
			say("a mark is a letter");
		break;
	case '\'':
		go_to_mark(ask_key("go to which mark?"), (int)count);
		break;
	case CTRL_KEY('x'):
		c = ask_key("^X");
		if (c == CTRL_KEY('x'))
			go_to_mark('\'', 0);
		else if (c == CTRL_KEY('v'))
			ask_file();
		break;
	case '/': ask_search(false, false, (long)n); break;
	case '?': ask_search(true, false, (long)n); break;
	case 'n': search_again(backwards, (long)n); break;
	case 'N': search_again(!backwards, (long)n); break;
	case '&': ask_filter(); break;
	case 'S':
		opt.chop = !opt.chop;
		shift = 0;
		top_row = 0;
		break;
	case KEY_RIGHT: case KEY_LEFT:
		go_sideways(key == KEY_RIGHT ? 1 : -1, count);
		break;
	case KEY_RIGHT | KEY_CTRL: case KEY_RIGHT | KEY_SHIFT:
	case KEY_LEFT | KEY_CTRL: case KEY_LEFT | KEY_SHIFT:
		go_to_side((key & 0xffffff) == (KEY_RIGHT & 0xffffff));
		break;
	case '#':
		opt.numbers = opt.numbers == 2 ? 0 : 2;
		top_row = 0;
		break;
	case '-': option_ask(false); break;
	case '_': option_ask(true); break;
	case '=': case CTRL_KEY('g'):
		say("%s", prompt_make(opt.prompts[INFO]));
		break;
	case 'F': follow(0); break;
	case 'v': edit(); break;
	case '!': ask_shell(false); break;
	case '|': ask_pipe(); break;
	case 's': {
		char buf[1024] = "";

		if (ask("Save as: ", buf, sizeof(buf)) && *buf)
			save(buf + strspn(buf, " "), false);
		break;
	}
	case 'E': ask_file(); break;
	case 't': (void)tag_show(tag_now + 1); break;
	case 'T': (void)tag_show(tag_now - 1); break;
	case 'V': say("less, bryairBSD"); break;
	case 'h': case 'H': case KEY_F1: help(); break;
	case ':': colon(count); break;
	case CTRL_KEY('z'): suspend(); break;
	case 'R': {
		uint64_t at = text.count ? text_line(top).at : 0;

		if (text.is_file && open_file(name_now))
			go_to_byte(at);
	}
		/* FALLTHROUGH */
	case 'r': case CTRL_KEY('l'): case CTRL_KEY('r'):
		term_puts("\033[2J");
		break;
	case KEY_RESIZE:
		top_row = 0;
		shown_count = 0;
		term_puts("\033[2J");
		return false;
	case KEY_NONE:
		return false;
	case 'k' | KEY_ALT: break;
	default:
		if (key > ' ' && key < 127)
			say("there's no command %c: h shows them", key);
	}
	if (top != old_top && unread != SIZE_MAX && unread != old_bottom + 1)
		unread = SIZE_MAX;
	return true;
}

static int
view(void)
{
	char number[24] = "";	/* Typed before a command. */
	size_t len = 0;

	while (!leaving) {
		int key;
		bool waiting = !text.at_end && text.count <= top + (size_t)term_rows;

		/* Read what the screen needs, without ignoring the keyboard. */
		if (waiting && (text.is_file || keys)) {
			if (keys)
				(void)want_lines(top + (size_t)term_rows);
			else
				(void)text_more();
			continue;
		}
		if (keys && !*keys)
			keys = NULL;
		if (keys)
			key = next_key();
		else {
			if (len)
				say(":%s", number);
			draw();
			if (end_visible && opt.quit_at_eof == 2 && !*message &&
			    name_now + 1 == name_count)
				break;
			key = term_key(-1, waiting ? text.fd : -1);
		}
		if (key == KEY_INPUT) {
			(void)text_more();
			continue;
		}
		if ((key >= '0' && key <= '9') || (key == '.' && len)) {
			if (len + 1 < sizeof(number) - 1) {
				number[len++] = (char)key;
				number[len] = '\0';
			}
			continue;
		}
		if (len && (key == 0x7f || key == CTRL_KEY('h'))) {
			number[--len] = '\0';
			*message = '\0';
			continue;
		}
		*message = '\0';
		if (key != KEY_NONE && key != KEY_RESIZE)
			new_file = false;
		if (command(key, (size_t)strtoull(number, NULL, 10),
		    strtod(number, NULL))) {
			len = 0;
			*number = '\0';
		}
		if (new_file && opt.command && *opt.command == '+')
			keys = opt.command + 1;
	}
	return 0;
}

/* ---- The start ---- */

/* Whether everything fits on the screen, with room for the next prompt. */
static bool
is_short(void)
{
	const char *s = getenv("LESS_SHELL_LINES");
	size_t used = 0, rows = (size_t)term_rows, spare = s ? (size_t)atoi(s) : 1;

	for (size_t i = 0; i < text.count && used <= rows; i++) {
		look_line(&shape, i);
		used += shape.rows;
	}
	return text.at_end && used + spare <= rows;
}

/* When the output isn't a terminal, the text just goes through. */
static int
copy_all(void)
{
	int status = 0;

	for (int i = 0; i < name_count; i++) {
		uint64_t done = 0;
		size_t line = 0;

		if (!open_file(i)) {
			warnx("%s", message);
			status = 1;
			continue;
		}
		do {
			size_t n;

			(void)text_more();
			for (; opt.squeeze && line < text.count; line++) {
				struct line l = text_line(line);
				const char *p = text_bytes(l.at, l.len + 1, &n);

				(void)fwrite(p, 1, l.len < n ? l.len + 1 : n, stdout);
			}
			while (!opt.squeeze && done < text.size) {
				const char *p = text_bytes(done, 1, &n);

				if (!n)
					break;
				(void)fwrite(p, 1, n, stdout);
				done += n;
			}
			if (ferror(stdout))
				err(1, "the output");
		} while (!text.at_end);
		if (text.error) {
			warnx("%s: %s", name, strerror(text.error));
			status = 1;
		}
	}
	if (fflush(stdout))
		err(1, "the output");
	return status;
}

static _Noreturn void
usage(void)
{
	(void)fprintf(stderr, "usage: %s [-FiNRSsX] [+command] [file ...]\n"
	    "All of them: %s --help, or man less.\n", getprogname(), getprogname());
	exit(1);
}

int
main(int argc, char **argv)
{
	static char dash[] = "-", *input[] = { dash, NULL };
	const char *s = getenv("LESSSECURE");
	int i, start;

	secure = s && !strcmp(s, "1");
	options_start(getprogname());
	name_count = options_read(argc, argv);
	names = argv;
	if (opt.version) {
		(void)printf("less, bryairBSD (does what less 685 does, mostly)\n");
		return 0;
	}
	if (opt.help) {
		for (i = 0; i < (int)KNOWN(help_text); i++)
			(void)printf("%s\n", help_text[i]);
		return 0;
	}
	/* zless, xzless, and so on: whatever it's packed with, it's unpacked. */
	if (getprogname()[0] != 'l' && strlen(getprogname()) > 4 &&
	    !strcmp(getprogname() + strlen(getprogname()) - 4, "less"))
		(void)setenv("LESSOPEN", "||-bsdcat %s", 1);
	if (opt.tag) {
		if (!tag_find(opt.tag))
			errx(1, "%s", message);
		name_count = 0;
		(void)add_file(tags[0].file);
	} else if (!name_count) {
		if (isatty(STDIN_FILENO))
			usage();
		names = input;
		name_count = 1;
	}
	if (!isatty(STDOUT_FILENO))
		return copy_all();

	if (opt.log && allowed("logfile") && !isatty(STDIN_FILENO)) {
		text.log = open(opt.log, O_WRONLY | O_CREAT | O_CLOEXEC |
		    (opt.log_over ? O_TRUNC : O_EXCL), 0666);
		if (text.log < 0)
			err(1, "%s", opt.log);
	}
	for (start = 0; !open_file(start); start++) {
		warnx("%s", message);
		if (start + 1 >= name_count)
			return 1;
	}
	if (!start)
		*message = '\0';

	if (opt.quit_if_short && name_count == 1) {
		/* On the ordinary screen, until it's known to be too long. */
		term_open(0);
		if (want_lines((size_t)term_rows) && is_short()) {
			print_rows(0, 0, SIZE_MAX);
			return 0;
		}
		term_close();
	}
	screen(true);
	if (opt.tag)
		(void)tag_show(0);
	if (opt.pattern && !opt.more)
		search_for(opt.pattern, false, false, 1);
	else if (opt.pattern)
		keys = opt.pattern;
	if (opt.command && *opt.command) {
		keys = opt.command + (*opt.command == '+');
		/* A number by itself is a line. */
		if (strspn(keys, "0123456789") == strlen(keys)) {
			go_to_line(strtoull(keys, NULL, 10));
			keys = NULL;
		}
	}
	i = view();
	screen(false);
	if (opt.redraw && !opt.same_screen)
		print_rows(top, top_row, (size_t)text_rows());
	name_now = 0;
	close_file();
	return i;
}
