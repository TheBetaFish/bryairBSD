/* SPDX-License-Identifier: 0BSD */
/*
 * The kernel is an ELF file. Its parts go to one block of memory, followed by
 * its symbols, other files it wants, and a list that tells it about all that
 * and the computer. The numbers in that list are from sys/linker.h and
 * machine/metadata.h.
 */
#include "boot.h"

/* It's linked to run at BASE + 2 MB, which is the start of the block. */
#define BASE		0xffffffff80000000u
#define BIG_PAGE	0x200000u
#define ROUND(n, to)	(((n) + (to) - 1) & ~((uint64_t)(to) - 1))

enum {
	/* Free memory that the kernel needs after itself while it starts */
	SLACK = 64 << 20,
	LIST_ROOM = 384 * 1024,		/* for settings and the list */
	TELL_NAME = 1, TELL_TYPE = 2, TELL_WHERE = 3, TELL_SIZE = 4,
	TELL_ELF = 0x8002, TELL_SYMBOLS = 0x8003, TELL_SYMBOLS_END = 0x8004,
	TELL_SETTINGS = 0x8006, TELL_HOW = 0x8007, TELL_END = 0x8008,
	TELL_SPLASH = 0x800f, TELL_LAST_SPLASH = 0x8010,
	HOW_SINGLE = 0x2, HOW_VERBOSE = 0x800, HOW_SERIAL = 0x1000,
	HOW_MUTE = 0x10000, HOW_MULTIPLE = 0x20000000,
	EXTRAS = 8,
};

struct elf {
	uint8_t magic[16];
	uint16_t type, machine;
	uint32_t version;
	uint64_t entry, parts_at, sections_at;
	uint32_t flags;
	uint16_t size, part_size, parts, section_size, sections, names;
};

struct part {
	uint32_t type, flags;
	uint64_t at, address, physical, in_file, in_memory, align;
};

struct section {
	uint32_t name, type;
	uint64_t flags, address, at, size;
	uint32_t link, info;
	uint64_t align, each;
};

/* Files that the kernel gets as they are */
static struct extra {
	const char *type, *path;
	struct file f;
	uint8_t *at;
} extras[EXTRAS];
static int nextras;

static struct elf elf;
static uint8_t *block, *end;
static uint64_t size;			/* of the kernel itself */
static uint8_t *symbols, *symbols_end;
static uint8_t *list, *last, *limit;

uint64_t
seen(const void *p)
{
	return (uint64_t)((const uint8_t *)p - block) + BIG_PAGE;
}

void *
tell(uint32_t what, const void *data, uint32_t n)
{
	uint32_t head[2] = { what, n };
	uint8_t *at = last + 8;

	if (n > (size_t)(limit - last) || ROUND(n, 8) + 64 >
	    (size_t)(limit - last))
		return NULL;
	memcpy(last, head, 8);
	if (data != NULL)
		memcpy(at, data, n);
	last = at + ROUND(n, 8);
	return at;
}

void
tell_string(uint32_t what, const char *s)
{
	tell(what, s, strlen(s) + 1);
}

void
tell_number(uint32_t what, uint64_t n)
{
	tell(what, &n, sizeof(n));
}

void *
tell_place(uint32_t *room)
{
	*room = limit - last - 64;
	return last + 8;
}

void
tell_end(uint32_t *at, uint32_t *over)
{
	memset(last, 0, 16);
	last += 16;
	*at = (uint32_t)seen(list);
	/* This one is counted from the start of the block. */
	*over = (uint32_t)ROUND(last - block, 4096);
}

/* Settings like x_load="YES" with x_type and x_name name a file. */
static void
add_extra(const char *name, const char *value)
{
	static char what[64];
	size_t n = strlen(name);
	const char *type, *path;

	(void)value;
	if (!ends(name, "_load") || !is_on(name) || n >= sizeof(what) - 5 ||
	    nextras == EXTRAS)
		return;
	copy_text(what, n - 5 + 1, name);
	add_text(what, sizeof(what), "_type");
	type = get(what);
	copy_text(what, n - 5 + 1, name);
	add_text(what, sizeof(what), "_name");
	path = get(what);
	if (type == NULL || path == NULL || !fs_open(path, &extras[nextras].f) ||
	    extras[nextras].f.size == 0 || extras[nextras].f.size > 64 << 20)
		return;
	extras[nextras].type = type;
	extras[nextras++].path = path;
}

const char *
kernel_load(const char *path, void (*part_done)(int))
{
	static struct part parts[24];
	static struct section sections[96], text;
	uint64_t low = ~(uint64_t)0, high = 0, total, done = 0, all = 0;
	struct section *table = NULL;
	struct file f;
	int i;

	if (!fs_open(path, &f))
		return "There is no kernel there.";
	if (!fs_read(&f, 0, &elf, sizeof(elf)) || memcmp(elf.magic,
	    "\177ELF\2\1", 6) != 0 || elf.machine != 62 || elf.part_size !=
	    sizeof(*parts) || elf.parts > sizeof(parts) / sizeof(*parts) ||
	    !fs_read(&f, elf.parts_at, parts, elf.parts * sizeof(*parts)))
		return "The kernel isn't a program for this kind of computer.";
	for (i = 0; i < elf.parts; i++) {
		if (parts[i].type != 1)
			continue;
		if (parts[i].address < low)
			low = parts[i].address;
		if (parts[i].address + parts[i].in_memory > high)
			high = parts[i].address + parts[i].in_memory;
		if (parts[i].in_file > parts[i].in_memory)
			return "The kernel is damaged.";
		all += parts[i].in_file;
	}
	if (low < BASE + (uint64_t)BIG_PAGE || low >= BASE + 2 *
	    (uint64_t)BIG_PAGE || high <= low || high - low > 512 << 20 ||
	    elf.entry < low || elf.entry >= high)
		return "The kernel is made for another place in memory.";
	size = high - (BASE + (uint64_t)BIG_PAGE);

	/* The symbols are for its debugger, and for finding faults. */
	if (elf.section_size == sizeof(*sections) && elf.sections <=
	    sizeof(sections) / sizeof(*sections) && fs_read(&f, elf.sections_at,
	    sections, elf.sections * sizeof(*sections)))
		for (i = 0; i < elf.sections; i++)
			if (sections[i].type == 2 && sections[i].link <
			    elf.sections && sections[i].size < 64 << 20 &&
			    sections[sections[i].link].size < 64 << 20) {
				table = &sections[i];
				text = sections[table->link];
				all += table->size + text.size;
			}
	config_each(add_extra);
	total = ROUND(size, 4096);
	if (table != NULL)
		total += ROUND(table->size, 8) + ROUND(text.size, 8) + 16;
	for (i = 0; i < nextras; i++)
		total = ROUND(total, 4096) + extras[i].f.size;
	total = ROUND(total, 4096) + draw_splash(NULL) + LIST_ROOM + 4096;

	block = fw_memory((size_t)total, SLACK);
	if (block == NULL)
		return "There isn't enough memory in one piece.";
	memset(block, 0, (size_t)size);
	for (i = 0; i < elf.parts; i++) {
		uint8_t *to = block + (parts[i].address - BASE - BIG_PAGE);
		uint64_t at = 0, n;

		/* In pieces, to show how far it is */
		for (; parts[i].type == 1 && at < parts[i].in_file; at += n) {
			n = parts[i].in_file - at;
			if (n > 1 << 20)
				n = 1 << 20;
			if (!fs_read(&f, parts[i].at + at, to + at, (size_t)n))
				return "The kernel can't be read from the "
				    "disk.";
			done += n;
			part_done((int)((uint32_t)(done >> 10) * 1000 /
			    ((uint32_t)(all >> 10) + 1)));
		}
	}
	end = block + ROUND(size, 4096);
	if (table != NULL) {
		uint8_t *p = end;

		memcpy(p, &table->size, 8);
		memcpy(p + 8 + ROUND(table->size, 8), &text.size, 8);
		if (fs_read(&f, table->at, p + 8, (size_t)table->size) &&
		    fs_read(&f, text.at, p + 16 + ROUND(table->size, 8),
		    (size_t)text.size)) {
			symbols = p;
			end = symbols_end = p + 16 + ROUND(table->size, 8) +
			    ROUND(text.size, 8);
		}
	}
	for (i = 0; i < nextras; i++) {
		end = block + ROUND(end - block, 4096);
		if (!fs_read(&extras[i].f, 0, end, (size_t)extras[i].f.size))
			continue;
		extras[i].at = end;
		end += extras[i].f.size;
	}
	end = block + ROUND(end - block, 4096);
	part_done(1000);
	return NULL;
}

/* Where the root is, as /etc/fstab says */
static void
set_root(void)
{
	static char text[4096];
	char where[128];
	const char *p, *word[4];
	size_t n[4];
	int i;

	if (get("vfs.root.mountfrom") != NULL || !fs_text("/etc/fstab", text,
	    sizeof(text)))
		return;
	for (p = text; *p != '\0'; p += *p != '\0') {
		for (i = 0; i < 4; i++) {
			while (*p == ' ' || *p == '\t')
				p++;
			word[i] = p;
			while (*p != '\0' && *p != ' ' && *p != '\t' && *p !=
			    '\n')
				p++;
			n[i] = p - word[i];
		}
		while (*p != '\0' && *p != '\n')
			p++;
		if (word[0][0] == '#' || n[1] != 1 || word[1][0] != '/' ||
		    n[0] + n[2] + 2 > sizeof(where))
			continue;
		copy_text(where, n[2] + 1, word[2]);
		add_text(where, sizeof(where), ":");
		add_text(where, strlen(where) + n[0] + 1, word[0]);
		set("vfs.root.mountfrom", where);
		copy_text(where, (n[3] < sizeof(where) ? n[3] : sizeof(where) -
		    1) + 1, word[3]);
		set("vfs.root.mountfrom.options", where);
		return;
	}
}

void
kernel_start(const char *path)
{
	uint32_t how = 0;
	uint8_t *splash = NULL, *settings;

	set_root();
	set("kernelname", path);
	how |= is_on("boot_single") ? HOW_SINGLE : 0;
	how |= is_on("boot_verbose") ? HOW_VERBOSE : 0;
	how |= is_on("boot_serial") ? HOW_SERIAL : 0;
	how |= is_on("boot_multicons") ? HOW_MULTIPLE : 0;
	how |= is_on("boot_mute") ? HOW_MUTE : 0;
	if ((how & HOW_MUTE) != 0 && draw_splash(NULL) > 0) {
		splash = end;
		end += ROUND(draw_splash(splash), 4096);
	}

	/* What it is told from here on can change the settings. */
	settings = end;
	limit = settings + LIST_ROOM;
	list = last = settings + 64 * 1024;
	tell_string(TELL_NAME, path);
	tell_string(TELL_TYPE, "elf kernel");
	tell_number(TELL_WHERE, seen(block));
	tell_number(TELL_SIZE, size);
	tell(TELL_ELF, &elf, sizeof(elf));
	tell(TELL_HOW, &how, sizeof(how));
	if (symbols != NULL) {
		tell_number(TELL_SYMBOLS, seen(symbols));
		tell_number(TELL_SYMBOLS_END, seen(symbols_end));
	}
	if (splash != NULL) {
		tell_number(TELL_SPLASH, seen(splash));
		tell_number(TELL_LAST_SPLASH, seen(splash));
	}
	fw_describe();
	config_store((char *)settings, 64 * 1024);
	tell_number(TELL_SETTINGS, seen(settings));
	fw_start(elf.entry);
}

/* fw_start() calls this when all about the kernel is told. */
void
tell_extras(void)
{
	int i;

	for (i = 0; i < nextras; i++)
		if (extras[i].at != NULL) {
			tell_string(TELL_NAME, extras[i].path);
			tell_string(TELL_TYPE, extras[i].type);
			tell_number(TELL_WHERE, seen(extras[i].at));
			tell_number(TELL_SIZE, extras[i].f.size);
		}
}

/* The first 4 GB are seen as they are, and the block is where the kernel is
 * linked to be. All in pages of 2 MB. */
void
page_tables(void *pages)
{
	enum { THERE = 1, WRITE = 2, BIG = 0x80 };
	uint64_t *top = pages, *low = top + 512, *four = top + 1024;
	uint64_t *high = top + 6 * 512, *kernel = top + 7 * 512;
	uint64_t here = (uintptr_t)block;
	int i;

	memset(pages, 0, PAGES * 4096);
	top[0] = (uintptr_t)low | THERE | WRITE;
	for (i = 0; i < 4; i++)
		low[i] = (uintptr_t)(four + 512 * i) | THERE | WRITE;
	for (i = 0; i < 4 * 512; i++)
		four[i] = (uint64_t)i * BIG_PAGE | THERE | WRITE | BIG;
	top[511] = (uintptr_t)high | THERE | WRITE;
	high[510] = (uintptr_t)kernel | THERE | WRITE;
	kernel[0] = THERE | WRITE | BIG;
	for (i = 1; i < 512; i++)
		kernel[i] = (here + (uint64_t)(i - 1) * BIG_PAGE) | THERE |
		    WRITE | BIG;
}

/* The makers' names are in a list of tables, each followed by its strings. The
 * kernel knows a few computers that need special care by these. */
static void
smbios_string(const uint8_t *table, const uint8_t *over, int at,
    const char *name)
{
	const uint8_t *s = table + table[1];
	int n = at < table[1] ? table[at] : 0;
	char value[80];

	if (n == 0)
		return;
	for (; n > 1 && s < over; n--) {
		while (s < over && *s != '\0')
			s++;
		s++;
	}
	if (s < over) {
		copy_text(value, sizeof(value), (const char *)s);
		set(name, value);
	}
}

void
smbios(const void *at, uint32_t n)
{
	const uint8_t *t = at, *over = t + n;

	while (over - t > 4 && t[1] >= 4 && t + t[1] < over && t[0] != 127) {
		if (t[0] == 0) {
			smbios_string(t, over, 4, "smbios.bios.vendor");
			smbios_string(t, over, 5, "smbios.bios.version");
			smbios_string(t, over, 8, "smbios.bios.reldate");
		} else if (t[0] == 1) {
			smbios_string(t, over, 4, "smbios.system.maker");
			smbios_string(t, over, 5, "smbios.system.product");
			smbios_string(t, over, 6, "smbios.system.version");
		} else if (t[0] == 2) {
			smbios_string(t, over, 4, "smbios.planar.maker");
			smbios_string(t, over, 5, "smbios.planar.product");
		}
		t += t[1];
		while (over - t > 1 && (t[0] != 0 || t[1] != 0))
			t++;
		t += 2;
	}
}
