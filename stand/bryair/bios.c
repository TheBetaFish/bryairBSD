/* SPDX-License-Identifier: 0BSD */
/* The loader on computers with BIOS. start.S calls its functions. */
#include "boot.h"
#include "disk.h"

struct regs {
	uint32_t ax, bx, cx, dx, si, di;
	uint16_t ds, es;
	uint32_t flags;
};

void bios(int number, struct regs *r);
_Noreturn void enter(uint32_t tables, uint32_t entry, uint32_t entry_high,
    uint32_t list, uint32_t end);
_Noreturn void bios_main(uint32_t disk);

enum {
	CARRY = 1, MOST = 128, BIG_PAGE = 0x200000, PAGE = 4096,
	TELL_MEMORY = 0x9001, TELL_SCREEN = 0x9007, FREE = 1,
};

struct memory {
	uint64_t at, size;
	uint32_t type;
} __attribute__((packed));

struct screen screen;
/* Memory that the BIOS can use too: what is read from the disk, which is above
 * the loader, and small things, which are below the stack. */
uint8_t *disk_room = (uint8_t *)0x80000;
static uint8_t *const low = (uint8_t *)0x600;

static uint32_t disk;
static struct memory memory[MOST];
static uint64_t room = 0xfffff000;	/* what is from here on is used */
static uint32_t nmemory;
static struct {
	uint64_t first, last;
} parts[16];
static uint8_t ids[16][16];	/* their numbers */
static int nparts;
static uint8_t tables[PAGES * PAGE] __attribute__((aligned(4096)));

static void
out(uint16_t port, uint8_t byte)
{
	__asm__ volatile("outb %0, %1" : : "a"(byte), "Nd"(port));
}

static bool
call(int number, struct regs *r)
{
	bios(number, r);
	return (r->flags & CARRY) == 0;
}

static void
to_low(struct regs *r)
{
	r->es = 0;
	r->di = (uintptr_t)low;
}

void
fw_print(const char *s)
{
	for (; *s != '\0'; s++) {
		struct regs r = { .ax = 0x0e00 | (uint8_t)*s, .bx = 7 };

		call(0x10, &r);
	}
}

int
fw_key(void)
{
	struct regs r = { .ax = 0x0100 };

	call(0x16, &r);
	if ((r.flags & 0x40) != 0)	/* zero: there is none */
		return KEY_NONE;
	r.ax = 0;
	call(0x16, &r);
	switch (r.ax >> 8 & 255) {
	case 0x48: return KEY_UP;
	case 0x50: return KEY_DOWN;
	}
	return (r.ax & 255) != 0 ? r.ax & 255 : ' ';
}

uint32_t
fw_ms(void)
{
	return *(volatile uint32_t *)0x46c * 55;
}

/* Sectors are always 512 bytes here. */
uint32_t
disk_shift(int part)
{
	(void)part;
	return 9;
}

static bool
sectors(uint64_t first, uint32_t count, bool write)
{
	struct packet {
		uint16_t size, count, offset, segment;
		uint64_t first;
	} *p = (void *)low;
	int tries;

	for (tries = 0; tries < 3; tries++) {
		struct regs r = { .ax = write ? 0x4300 : 0x4200, .dx = disk,
		    .si = (uintptr_t)low };

		*p = (struct packet){ 16, count, 0, (uintptr_t)disk_room >> 4,
		    first };
		if (call(0x13, &r))
			return true;
		r = (struct regs){ .dx = disk };
		call(0x13, &r);		/* start the disk over */
	}
	return false;
}

bool
disk_sectors(int part, uint64_t first, uint32_t count)
{
	uint32_t now;
	uint8_t *all = disk_room;
	bool good = true;

	if (first + count - 1 > parts[part].last - parts[part].first)
		return false;
	/* Many can't read more than 127 at once. */
	for (; good && count > 0; count -= now, first += now) {
		now = count > 64 ? 64 : count;
		good = sectors(parts[part].first + first, now, false);
		disk_room += now * 512;
	}
	disk_room = all;
	return good;
}

bool
disk_write(int part, uint64_t sector)
{
	return sector <= parts[part].last - parts[part].first &&
	    sectors(parts[part].first + sector, 1, true);
}

/* The partitions with UFS, from the disk's table (GPT) */
static void
find_parts(void)
{
	static const uint8_t ufs[16] = { 0xb6, 0x7c, 0x6e, 0x51, 0xcf, 0x6e,
	    0xd6, 0x11, 0x8f, 0xf8, 0x00, 0x02, 0x2d, 0x09, 0x71, 0x2b };
	uint64_t at;
	uint32_t count, size, i;

	if (!sectors(1, 1, false) || memcmp(disk_room, "EFI PART", 8) != 0)
		return;
	memcpy(&at, disk_room + 72, 8);
	memcpy(&count, disk_room + 80, 4);
	memcpy(&size, disk_room + 84, 4);
	if (size < 128 || size > 512 || (size & (size - 1)) != 0)
		return;
	for (i = 0; i < count && nparts < 16; i++) {
		uint32_t per = 512 / size;
		const uint8_t *e = disk_room + i % per * size;

		if (i % per == 0 && !sectors(at + i / per, 1, false))
			return;
		if (memcmp(e, ufs, 16) == 0) {
			memcpy(ids[nparts], e + 16, 16);
			memcpy(&parts[nparts++], e + 32, 16);
		}
	}
}

const uint8_t *
fw_part_id(int part)
{
	return ids[part];
}

int
fw_parts(void)
{
	return nparts;
}

static void
find_memory(void)
{
	struct regs r = { .bx = 0 };

	do {
		uint32_t next = r.bx;

		r = (struct regs){ .ax = 0xe820, .bx = next, .cx = 20,
		    .dx = 0x534d4150 };
		to_low(&r);
		if (!call(0x15, &r) || r.ax != 0x534d4150)
			break;
		memcpy(&memory[nmemory++], low, sizeof(*memory));
	} while (r.bx != 0 && nmemory < MOST);
}

/* From the end of what is under 4 GB, so that the kernel's block fits before it */
void *
fw_room(size_t n)
{
	uint64_t at = 0, end;
	uint32_t i;

	n = (n + PAGE - 1) & ~(size_t)(PAGE - 1);
	for (i = 0; i < nmemory; i++) {
		end = memory[i].at + memory[i].size;
		end = end < room ? end & ~(uint64_t)(PAGE - 1) : room;
		if (memory[i].type == FREE && memory[i].at >= 1 << 20 &&
		    memory[i].at + n + BIG_PAGE <= end && end - n > at)
			at = end - n;
	}
	if (at != 0)
		room = at;
	return (void *)(uint32_t)at;
}

void *
fw_memory(size_t n, size_t more)
{
	uint64_t at, end;
	uint32_t i;

	for (i = 0; i < nmemory; i++) {
		if (memory[i].type != FREE)
			continue;
		at = memory[i].at < BIG_PAGE ? BIG_PAGE : (memory[i].at +
		    BIG_PAGE - 1) & ~(uint64_t)(BIG_PAGE - 1);
		end = memory[i].at + memory[i].size;
		if (at + n + more <= end && at + n + more <= room)
			return (void *)(uint32_t)at;
	}
	return NULL;
}

const char *
fw_other(int i)
{
	(void)i;
	return NULL;
}

void
fw_start_other(int i)
{
	(void)i;
	fw_restart();
}

bool
fw_has_setup(void)
{
	return false;
}

void
fw_setup(void)
{
	fw_restart();
}

void
fw_restart(void)
{
	*(volatile uint16_t *)0x472 = 0x1234;	/* no memory test */
	for (;;) {
		out(0xcf9, 6);			/* the chipset's way */
		out(0x64, 0xfe);		/* and the keyboard's */
	}
}

void
fw_off(void)
{
	struct regs r = { .ax = 0x5301 };	/* APM: connect, */

	call(0x15, &r);
	r = (struct regs){ .ax = 0x530e, .cx = 0x0102 };	/* version, */
	call(0x15, &r);
	r = (struct regs){ .ax = 0x5307, .bx = 1, .cx = 3 };	/* and off */
	call(0x15, &r);
	draw_problem("You can turn the computer off now.", "");
	for (;;)
		fw_key();
}

static uint16_t
at16(int offset)
{
	uint16_t v;

	memcpy(&v, low + offset, 2);
	return v;
}

/* The mode that the screen likes best, if it says so, or else a common one. A
 * setting, vbe_max_resolution="1280x800", gives the biggest that is allowed. */
static void
start_screen(void)
{
	static uint16_t modes[256];
	struct regs r = { .ax = 0x4f00 };
	const char *most = get("vbe_max_resolution");
	uint32_t w = 1280, h = 1024, list, best = 0, most_w = 0, most_h = 0;
	int i, n, mode = -1;

	memcpy(low, "VBE2", 4);
	to_low(&r);
	call(0x10, &r);
	if ((r.ax & 0xffff) != 0x004f || memcmp(low, "VESA", 4) != 0)
		return;
	list = at16(16) * 16 + at16(14);
	for (n = 0; n < 256; n++) {
		modes[n] = ((const uint16_t *)list)[n];
		if (modes[n] == 0xffff)
			break;
	}
	r = (struct regs){ .ax = 0x4f15, .bx = 1 };
	to_low(&r);
	memset(low, 0, 128);
	call(0x10, &r);
	if ((r.ax & 0xffff) == 0x004f && low[1] == 0xff && low[54] + low[55] >
	    0) {
		w = low[56] | (low[58] & 0xf0) << 4;
		h = low[59] | (low[61] & 0xf0) << 4;
		most_w = w;
		most_h = h;
	}
	if (most != NULL) {
		w = number(most);
		while (*most != '\0' && *most != 'x')
			most++;
		h = *most == 'x' ? number(most + 1) : w;
	}
	size_wanted(&w, &h);
	for (i = 0; i < n; i++) {
		uint32_t mw, mh;

		r = (struct regs){ .ax = 0x4f01, .cx = modes[i] };
		to_low(&r);
		memset(low, 0, 256);
		call(0x10, &r);
		mw = at16(18);
		mh = at16(20);
		/* It has to be there, in color, and all in memory at once, with
		 * 32 bits for each pixel. */
		if ((r.ax & 0xffff) != 0x004f || (at16(0) & 0x99) != 0x99 ||
		    low[25] != 32)
			continue;
		if (most_w == 0 || (mw <= most_w && mh <= most_h))
			size_add(mw, mh);
		if (mw > w || mh > h || mw * mh <= best ||
		    mw < 640 || mh < 480)
			continue;
		best = mw * mh;
		mode = modes[i];
		memcpy(&screen.px, low + 40, 4);
		screen.w = mw;
		screen.h = mh;
		screen.stride = at16(16) / 4;
		screen.red = low[32];
		screen.green = low[34];
		screen.blue = low[36];
	}
	if (mode < 0)
		return;
	r = (struct regs){ .ax = 0x4f02, .bx = 0x4000 | mode };
	call(0x10, &r);
	if ((r.ax & 0xffff) != 0x004f)
		screen.px = NULL;
	screen.bytes = (uint64_t)screen.stride * 4 * screen.h;
}

static uint8_t
sum(const uint8_t *p, int n)
{
	uint8_t s = 0;

	while (n-- > 0)
		s += *p++;
	return s;
}

void
fw_describe(void)
{
	struct {
		uint64_t at, size;
		uint32_t h, w, stride, red, green, blue, reserved, bits;
	} s;
	const uint8_t *p;

	if (screen.px != NULL) {
		memset(&s, 0, sizeof(s));
		s.at = (uintptr_t)screen.px;
		s.size = screen.bytes;
		s.w = screen.w;
		s.h = screen.h;
		s.stride = screen.stride;
		s.red = 255u << screen.red;
		s.green = 255u << screen.green;
		s.blue = 255u << screen.blue;
		s.reserved = ~(s.red | s.green | s.blue);
		s.bits = 32;
		tell(TELL_SCREEN, &s, sizeof(s));
	}
	for (p = (uint8_t *)0xf0000; p < (uint8_t *)0xfffe0; p += 16) {
		uint64_t at = 0;
		uint32_t n = 0;

		if (memcmp(p, "_SM3_", 5) == 0 && sum(p, p[6]) == 0) {
			memcpy(&n, p + 12, 4);
			memcpy(&at, p + 16, 8);
		} else if (memcmp(p, "_SM_", 4) == 0 && sum(p, p[5]) == 0) {
			memcpy(&n, p + 22, 2);
			memcpy(&at, p + 24, 4);
		}
		if (at != 0 && at >> 32 == 0) {
			smbios((const void *)(uint32_t)at, n);
			break;
		}
	}
}

void
fw_start(uint64_t entry)
{
	uint32_t list, end;

	tell(TELL_MEMORY, memory, nmemory * sizeof(*memory));
	tell_extras();
	tell_end(&list, &end);
	page_tables(tables);
	enter((uintptr_t)tables, (uint32_t)entry, entry >> 32, list, end);
}

/* The kernel leaves the first serial port's speed as it is, and old computers
 * start with a slow one. This is 115200, and 8 bits without parity. */
static void
serial_speed(void)
{
	out(0x3fb, 0x80);
	out(0x3f8, 1);
	out(0x3f9, 0);
	out(0x3fb, 3);
}

/* Can the processor run programs with 64 bits? */
static bool
has_64_bits(void)
{
	uint32_t a = 0x80000000, b, c, d;

	__asm__ volatile("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
	if (a < 0x80000001)
		return false;
	a = 0x80000001;
	__asm__ volatile("cpuid" : "+a"(a), "=b"(b), "=c"(c), "=d"(d));
	return (d & 1 << 29) != 0;
}

void
fw_screen(void)
{
	start_screen();
}

void
bios_main(uint32_t from)
{
	disk = from;
	if (!has_64_bits()) {
		fw_print("bryairBSD needs a processor with 64 bits.\r\n");
		for (;;)
			fw_key();
	}
	serial_speed();
	find_memory();
	find_parts();
	boot();
}
