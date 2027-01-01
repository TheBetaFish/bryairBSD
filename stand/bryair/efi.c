/* SPDX-License-Identifier: 0BSD */
/* The loader on computers with UEFI. It's a program that UEFI starts. */
#include "boot.h"
#include "disk.h"
#include "efi.h"

enum {
	PARTS = 128, PAGE = 4096, BIG_PAGE = 0x200000,
	TELL_FIRMWARE = 0x800c, TELL_MAP = 0x9004, TELL_SCREEN = 0x9005,
	MAP_HEAD = 32,
};

static const struct guid
    GRAPHICS = { 0x9042a9de, 0x23dc, 0x4a38,
	{ 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a } },
    BLOCK_IO = { 0x964e5b21, 0x6459, 0x11d2,
	{ 0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } },
    LOADED_IMAGE = { 0x5b1b31a1, 0x9562, 0x11d2,
	{ 0x8e, 0x3f, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } },
    DEVICE_PATH = { 0x09576e91, 0x6d3f, 0x11d2,
	{ 0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } },
    VARIABLES = { 0x8be4df61, 0x93ca, 0x11d2,
	{ 0xaa, 0x0d, 0x00, 0xe0, 0x98, 0x03, 0x2b, 0x8c } },
    ACPI_1 = { 0xeb9d2d30, 0x2d88, 0x11d3,
	{ 0x9a, 0x16, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d } },
    ACPI_2 = { 0x8868e871, 0xe4f1, 0x11d3,
	{ 0xbc, 0x22, 0x00, 0x80, 0xc7, 0x3c, 0x88, 0x81 } },
    SMBIOS = { 0xeb9d2d31, 0x2d88, 0x11d3,
	{ 0x9a, 0x16, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d } },
    SMBIOS_3 = { 0xf2fd1544, 0x9794, 0x4a2c,
	{ 0x99, 0x2e, 0xe5, 0xbb, 0xcf, 0x20, 0xe3, 0x94 } };

struct screen screen;
uint8_t *disk_room;

static handle me;
static struct system_table *sys;
static struct boot_services *bs;
static struct block_io *parts[PARTS];
static const uint8_t *ids[PARTS];
static int nparts;
static uint32_t ms;
static struct graphics *graphics;
static uint8_t *jump;		/* the pages for jump.S and the page tables */

/* jump.S */
extern const uint8_t jump_code[], jump_end[];

void
fw_print(const char *s)
{
	wide w[2] = { 0, 0 };

	for (; *s != '\0'; s++) {
		w[0] = *s;
		sys->out->print(sys->out, w);
	}
}

int
fw_key(void)
{
	struct key key;

	if (sys->in->read(sys->in, &key) != 0) {
		bs->stall(10000);
		ms += 10;
		return KEY_NONE;
	}
	if (key.scan == 1)
		return KEY_UP;
	if (key.scan == 2)
		return KEY_DOWN;
	if (key.scan == 0x17)
		return KEY_ESC;
	return key.c != 0 ? key.c : ' ';
}

/* fw_key() waits a little when there is no key, and that is what counts. */
uint32_t
fw_ms(void)
{
	return ms;
}

static int
path_size(const struct device_path *p)
{
	const uint8_t *at = (const void *)p;
	int n = 0, size;

	/* Without the last piece, which is the partition */
	for (;; n += size) {
		size = at[n + 2] | at[n + 3] << 8;
		if (at[n] == 0x7f || size < 4 || at[n + size] == 0x7f)
			return n;
	}
}

/* The number of a partition, which is in the last piece of its path */
static const uint8_t *
path_id(handle from)
{
	struct device_path *path;
	const uint8_t *p;

	if (bs->protocol(from, &DEVICE_PATH, (void **)&path) != 0)
		return NULL;
	p = (const uint8_t *)path + path_size(path);
	/* On a disk (4), a partition (1), with a GUID (2) */
	return p[0] == 4 && p[1] == 1 && p[2] == 42 && p[41] == 2 ? p + 24 : NULL;
}

/* The partitions of the disk that this comes from are first. */
static void
find_parts(void)
{
	struct loaded_image *image;
	struct device_path *mine = NULL, *path;
	struct block_io *io;
	handle *all;
	uint64_t n, i;
	int turn;

	if (bs->handles(2, &BLOCK_IO, NULL, &n, &all) != 0)
		return;
	if (bs->protocol(me, &LOADED_IMAGE, (void **)&image) == 0)
		bs->protocol(image->device, &DEVICE_PATH, (void **)&mine);
	for (turn = 0; turn < 2; turn++)
		for (i = 0; i < n && nparts < PARTS; i++) {
			bool same = false;

			if (bs->protocol(all[i], &BLOCK_IO, (void **)&io) != 0 ||
			    !io->media->partition || !io->media->present ||
			    io->media->sector < 512 || io->media->sector >
			    DISK_ROOM / 2)
				continue;
			if (mine != NULL && bs->protocol(all[i], &DEVICE_PATH,
			    (void **)&path) == 0) {
				int size = path_size(mine);

				same = size == path_size(path) &&
				    memcmp(mine, path, size) == 0;
			}
			if (same == (turn == 0)) {
				ids[nparts] = path_id(all[i]);
				parts[nparts++] = io;
			}
		}
}

int
fw_parts(void)
{
	return nparts;
}

const uint8_t *
fw_part_id(int part)
{
	return ids[part];
}

uint32_t
disk_shift(int part)
{
	return __builtin_ctz(parts[part]->media->sector);
}

bool
disk_sectors(int part, uint64_t first, uint32_t count)
{
	struct block_io *io = parts[part];

	return first + count - 1 <= io->media->last && io->read(io,
	    io->media->id, first, (uint64_t)count * io->media->sector,
	    disk_room) == 0;
}

bool
disk_write(int part, uint64_t sector)
{
	struct block_io *io = parts[part];

	return !io->media->read_only && io->write(io, io->media->id, sector,
	    io->media->sector, disk_room) == 0 && io->flush(io) == 0;
}

static void *
pages(int type, uint64_t n)
{
	uint64_t at = 0xffffffff;

	if (bs->pages(MAX_ADDRESS, type, n, &at) != 0)
		return NULL;
	return (void *)at;
}

void *
fw_memory(size_t n, size_t more)
{
	uint64_t at = (uint64_t)pages(LOADER_DATA, (n + more + BIG_PAGE) /
	    PAGE);

	if (at == 0)
		return NULL;
	return (void *)((at + BIG_PAGE - 1) & ~(uint64_t)(BIG_PAGE - 1));
}

void *
fw_room(size_t n)
{
	return pages(LOADER_DATA, (n + PAGE - 1) / PAGE);
}

/* ---- Other systems ---- */

/* The firmware has a list of what it can start: BootOrder has the numbers, and
 * Boot0000 and so on say what they are. */
static struct {
	uint16_t number;
	char name[40];
} others[6];
static int nothers = -1;

static uint64_t
variable(const wide *name, void *to, uint64_t size)
{
	return sys->runtime->get(name, &VARIABLES, NULL, &size, to) == 0 ?
	    size : 0;
}

static void
find_others(void)
{
	static uint8_t about[2048];
	static uint16_t order[64];
	uint64_t n = variable(u"BootOrder", order, sizeof(order)) / 2, i, size;
	uint16_t mine = 0xffff;

	nothers = 0;
	variable(u"BootCurrent", &mine, sizeof(mine));
	for (i = 0; i < n && nothers < 6; i++) {
		wide name[] = u"Boot0000";
		char *to = others[nothers].name;
		uint64_t at = 6, end;
		bool program = false;
		int j;

		for (j = 0; j < 4; j++)
			name[4 + j] = "0123456789ABCDEF"[order[i] >> (12 - 4 *
			    j) & 15];
		size = variable(name, about, sizeof(about));
		/* It has flags (1: in use, 8: hidden), the size of the path,
		 * a name, and the path. */
		if (order[i] == mine || size < 8 || (about[0] & 9) != 1)
			continue;
		for (j = 0; at + 1 < size && (about[at] | about[at + 1]) != 0;
		    at += 2)
			if (j < (int)sizeof(others[0].name) - 1)
				to[j++] = about[at + 1] == 0 && about[at] >=
				    ' ' && about[at] < 127 ? (char)about[at] :
				    '?';
		to[j] = '\0';
		at += 2;
		end = at + (about[4] | about[5] << 8);
		end = end < size ? end : size;
		/* Systems are files. The others are disks and the network. */
		while (at + 4 <= end && about[at] != 0x7f) {
			uint64_t step = about[at + 2] | about[at + 3] << 8;

			program |= about[at] == 4 && about[at + 1] == 4;
			if (step < 4)
				break;
			at += step;
		}
		if (program && j > 0)
			others[nothers++].number = order[i];
	}
}

const char *
fw_other(int i)
{
	if (nothers < 0)
		find_others();
	return i < nothers ? others[i].name : NULL;
}

void
fw_start_other(int i)
{
	/* The firmware starts this one next, and only this time. */
	sys->runtime->set(u"BootNext", &VARIABLES, 7, 2, &others[i].number);
	fw_restart();
}

/* ---- */

static const wide SUPPORTED[] = u"OsIndicationsSupported";
static const wide WANTED[] = u"OsIndications";

bool
fw_has_setup(void)
{
	uint64_t can = 0, size = sizeof(can);

	return sys->runtime->get(SUPPORTED, &VARIABLES, NULL, &size, &can) ==
	    0 && (can & 1) != 0;
}

void
fw_setup(void)
{
	uint64_t want = 0, size = sizeof(want);

	if (sys->runtime->get(WANTED, &VARIABLES, NULL, &size, &want) != 0)
		want = 0;
	want |= 1;
	/* 7: it stays after a restart, and systems can use it too. */
	sys->runtime->set(WANTED, &VARIABLES, 7, sizeof(want), &want);
	fw_restart();
}

void
fw_restart(void)
{
	for (;;)
		sys->runtime->reset(RESET_WARM, 0, 0, NULL);
}

void
fw_off(void)
{
	for (;;)
		sys->runtime->reset(RESET_OFF, 0, 0, NULL);
}

/* Look which sizes there are, and take the one that the settings ask for. */
static void
sizes(void)
{
	uint32_t i, w = 0, h = 0, mode = graphics->mode->now, now = mode;
	bool wanted = size_wanted(&w, &h);
	struct graphics_mode *m = graphics->mode->info;
	uint64_t size;

	/* It may have that size already. */
	wanted = wanted && (m->w != w || m->h != h);
	for (i = 0; i < graphics->mode->count; i++) {
		if (graphics->query(graphics, i, &size, &m) != 0 ||
		    m->format > 1)
			continue;
		size_add(m->w, m->h);
		if (wanted && m->w == w && m->h == h && mode == now)
			mode = i;
	}
	if (mode != now && graphics->set(graphics, mode) != 0)
		graphics->set(graphics, now);
}

void
fw_screen(void)
{
	struct graphics_mode *m;

	if (bs->find(&GRAPHICS, NULL, (void **)
	    &graphics) != 0 || graphics->mode == NULL) {
		graphics = NULL;
		return;
	}
	sizes();
	m = graphics->mode->info;
	if (m->format > 1 || graphics->mode->at == 0) {
		graphics = NULL;
		return;
	}
	screen.px = (uint32_t *)graphics->mode->at;
	screen.bytes = graphics->mode->bytes;
	screen.w = m->w;
	screen.h = m->h;
	screen.stride = m->stride;
	screen.red = m->format == 0 ? 0 : 16;
	screen.green = 8;
	screen.blue = m->format == 0 ? 16 : 0;
	sys->out->cursor(sys->out, 0);
	sys->out->clear(sys->out);
}

void
fw_describe(void)
{
	uint64_t i, acpi = 0;
	struct {
		uint64_t at, size;
		uint32_t h, w, stride, red, green, blue, reserved, unused;
	} s;

	tell_number(TELL_FIRMWARE, (uint64_t)sys);
	if (screen.px != NULL) {
		memset(&s, 0, sizeof(s));
		s.at = (uint64_t)screen.px;
		s.size = screen.bytes;
		s.w = screen.w;
		s.h = screen.h;
		s.stride = screen.stride;
		s.red = 255u << screen.red;
		s.green = 255u << screen.green;
		s.blue = 255u << screen.blue;
		s.reserved = 0xff000000;
		tell(TELL_SCREEN, &s, sizeof(s));
	}
	for (i = 0; i < sys->ntables; i++) {
		const struct guid *id = &sys->tables[i].id;
		const uint8_t *at = sys->tables[i].at;
		uint32_t n;
		uint64_t where;

		if (memcmp(id, &ACPI_2, sizeof(*id)) == 0 || (acpi == 0 &&
		    memcmp(id, &ACPI_1, sizeof(*id)) == 0))
			acpi = (uint64_t)at;
		else if (memcmp(id, &SMBIOS_3, sizeof(*id)) == 0) {
			memcpy(&n, at + 12, 4);
			memcpy(&where, at + 16, 8);
			smbios((const void *)where, n);
		} else if (memcmp(id, &SMBIOS, sizeof(*id)) == 0) {
			uint16_t n16;
			uint32_t where32;

			memcpy(&n16, at + 22, 2);
			memcpy(&where32, at + 24, 4);
			smbios((const void *)(uint64_t)where32, n16);
		}
	}
	if (acpi != 0) {
		char s16[24] = "0x";

		add_number(s16, sizeof(s16), acpi, 16);
		set("acpi.rsdp", s16);
	}
}

void
fw_start(uint64_t entry)
{
	void (*go)(uint64_t entry, uint64_t tables, uint32_t list, uint32_t end,
	    void *stack) __attribute__((sysv_abi));
	uint32_t room, version, list, end;
	uint64_t size, key, each, at, kept;
	uint8_t *map = tell_place(&room);
	int tries;

	/* The map can change between getting it and leaving. */
	for (tries = 0; tries < 8; tries++) {
		size = room - MAP_HEAD;
		if (bs->map(&size, map + MAP_HEAD, &key, &each, &version) != 0)
			continue;
		if (bs->leave(me, key) == 0)
			break;
	}
	if (tries == 8) {
		draw_problem("The firmware doesn't let go of the computer.", "");
		for (;;)
			bs->stall(1000000);
	}
	/* Most of the firmware is gone now. What stays wants to know where the
	 * system sees it: at the same addresses. Some of it only works after
	 * this. The list for it goes after the whole one. */
	for (at = 0, kept = 0; at + each <= size; at += each) {
		struct memory *m = (void *)(map + MAP_HEAD + at);

		if ((m->flags & MEMORY_RUNTIME) == 0 || MAP_HEAD + size + kept +
		    each > room)
			continue;
		m->seen_at = m->at;
		memcpy(map + MAP_HEAD + size + kept, m, each);
		kept += each;
	}
	sys->runtime->moved(kept, each, version, map + MAP_HEAD + size);
	memset(map, 0, MAP_HEAD);
	memcpy(map, &size, 8);
	memcpy(map + 8, &each, 8);
	memcpy(map + 16, &version, 4);
	tell(TELL_MAP, NULL, (uint32_t)size + MAP_HEAD);
	tell_extras();
	tell_end(&list, &end);
	page_tables(jump + PAGE);
	memcpy(jump, jump_code, jump_end - jump_code);
	go = (void *)jump;
	go(entry, (uint64_t)(jump + PAGE), list, end, jump + PAGE - 64);
	__builtin_unreachable();
}

status API efi_main(handle image, struct system_table *table);

status API
efi_main(handle image, struct system_table *table)
{
	uint64_t cr4;

	me = image;
	sys = table;
	bs = table->boot;
	bs->watchdog(0, 0, 0, NULL);
	disk_room = pages(LOADER_DATA, DISK_ROOM / PAGE);
	jump = pages(LOADER_CODE, 1 + PAGES);
	__asm__("mov %%cr4, %0" : "=r"(cr4));
	if (disk_room == NULL || jump == NULL || (cr4 & 1 << 12) != 0) {
		draw_problem("bryairBSD can't start on this computer.",
		    disk_room == NULL || jump == NULL ?
		    "There isn't enough memory." :
		    "Its memory tables have five levels.");
		for (;;)
			fw_key();
	}
	find_parts();
	boot();
}
