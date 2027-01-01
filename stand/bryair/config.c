/* SPDX-License-Identifier: 0BSD */
/*
 * The settings in /boot: device.hints, loader.conf, the .conf files in
 * loader.conf.d, and loader.conf.local. Each line is name="value", and "#"
 * begins a comment. The kernel gets them all.
 */
#include "boot.h"

enum { MOST = 512, POOL = 48 * 1024, FILES = 16 };

static struct {
	const char *name, *value;
} settings[MOST];
static int count;
static char pool[POOL];
static size_t used;

static const char *
keep(const char *s, size_t n)
{
	char *p = pool + used;

	if (n >= POOL - used)
		return NULL;
	memcpy(p, s, n);
	p[n] = '\0';
	used += n + 1;
	return p;
}

static void
set_part(const char *name, size_t n, const char *value, size_t size)
{
	const char *kept = keep(value, size);
	int i;

	if (kept == NULL)
		return;
	for (i = 0; i < count; i++)
		if (strlen(settings[i].name) == n && memcmp(settings[i].name,
		    name, n) == 0) {
			settings[i].value = kept;
			return;
		}
	if (count == MOST || (name = keep(name, n)) == NULL)
		return;
	settings[count].name = name;
	settings[count++].value = kept;
}

void
set(const char *name, const char *value)
{
	set_part(name, strlen(name), value, strlen(value));
}

void
unset(const char *name)
{
	int i;

	for (i = 0; i < count; i++)
		if (strcmp(settings[i].name, name) == 0) {
			settings[i] = settings[--count];
			return;
		}
}

const char *
get(const char *name)
{
	int i;

	for (i = 0; i < count; i++)
		if (strcmp(settings[i].name, name) == 0)
			return settings[i].value;
	return NULL;
}

bool
is_on(const char *name)
{
	const char *v = get(name);

	return v != NULL && (v[0] == 'Y' || v[0] == 'y' || v[0] == '1');
}

bool
size_wanted(uint32_t *w, uint32_t *h)
{
	const char *s = get("screen_size");

	if (s == NULL)
		return false;
	*w = number(s);
	while (*s != '\0' && *s != 'x')
		s++;
	*h = *s == 'x' ? number(s + 1) : 0;
	return *w > 0 && *h > 0;
}

void
size_add(uint32_t w, uint32_t h)
{
	static struct { uint32_t w, h; } had[64];
	static char name[] = "screen_sizes.0", line[120];
	static int n;
	int i;

	if (w < 640 || h < 480 || w > 16384 || h > 16384 || n == 64)
		return;
	for (i = 0; i < n; i++)
		if (had[i].w == w && had[i].h == h)
			return;
	had[n].w = w;
	had[n++].h = h;
	/* The kernel doesn't take settings that are longer than 128. */
	if (strlen(line) + 13 > sizeof(line)) {
		name[sizeof(name) - 2]++;
		line[0] = '\0';
	}
	if (line[0] != '\0')
		add_text(line, sizeof(line), " ");
	add_number(line, sizeof(line), w, 10);
	add_text(line, sizeof(line), "x");
	add_number(line, sizeof(line), h, 10);
	set(name, line);
}

static bool
in_name(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' &&
	    c <= '9') || c == '_' || c == '.' || c == '-' || c == '%';
}

static void
read_file(const char *path)
{
	static char text[32 * 1024];
	const char *p = text, *name, *value;
	size_t n;

	if (!fs_text(path, text, sizeof(text)))
		return;
	while (*p != '\0') {
		while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
			p++;
		for (name = p; in_name(*p); p++)
			;
		n = p - name;
		if (n > 0 && *p == '=') {
			char end = p[1] == '"' || p[1] == '\'' ? p[1] : '\0';

			value = p += end != '\0' ? 2 : 1;
			while (*p != '\0' && *p != '\n' && (end != '\0' ? *p !=
			    end : *p != ' ' && *p != '\t' && *p != '#' && *p !=
			    '\r'))
				p++;
			/* Without its other quote, a line has no value. */
			if (end == '\0' || *p == end)
				set_part(name, n, value, p - value);
		}
		while (*p != '\0' && *p != '\n')
			p++;
	}
}

static char files[FILES][64];
static int nfiles;

/* Files in the order of their names */
static void
add_file(const char *name)
{
	int i;

	if (!ends(name, ".conf") || name[0] == '.' || nfiles == FILES ||
	    strlen(name) >= sizeof(files[0]))
		return;
	for (i = nfiles++; i > 0 && strcmp(files[i - 1], name) > 0; i--)
		memcpy(files[i], files[i - 1], sizeof(files[0]));
	copy_text(files[i], sizeof(files[0]), name);
}

void
config_read(void)
{
	char path[100];
	int i;

	read_file("/boot/device.hints");
	read_file("/boot/loader.conf");
	fs_list("/boot/loader.conf.d", add_file);
	for (i = 0; i < nfiles; i++) {
		copy_text(path, sizeof(path), "/boot/loader.conf.d/");
		add_text(path, sizeof(path), files[i]);
		read_file(path);
	}
	read_file("/boot/loader.conf.local");
}

void
config_each(void (*each)(const char *name, const char *value))
{
	int i;

	for (i = 0; i < count; i++)
		each(settings[i].name, settings[i].value);
}

/* As the kernel wants them: name=value, each with a 0 at its end, and another 0
 * at the end of them all */
size_t
config_store(char *to, size_t room)
{
	size_t n = 0;
	int i;

	for (i = 0; i < count; i++) {
		size_t a = strlen(settings[i].name);
		size_t b = strlen(settings[i].value);

		if (n + a + b + 3 > room)
			break;
		memcpy(to + n, settings[i].name, a);
		to[n + a] = '=';
		memcpy(to + n + a + 1, settings[i].value, b + 1);
		n += a + b + 2;
	}
	to[n++] = '\0';
	return n;
}
