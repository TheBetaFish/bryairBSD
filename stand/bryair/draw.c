/* SPDX-License-Identifier: 0BSD */
/*
 * What is on the screen: the desktop's planet, with the logo in the middle and a
 * bar under it, or the menu on a steel plate like the login screen's. The kernel
 * keeps the picture there, and then the desktop comes. Without a screen for
 * pictures, for example over a cable, it's all text.
 *
 * Everything is drawn in memory, and then what changed is copied to the screen.
 */
#include "boot.h"

/* mkart.c makes these. In the loader are how high letters are, the logo, how wide
 * each letter from ' ' to '~' is, and how much of each pixel they cover. Every
 * picture begins with its width and height, and its pixels are red, green, blue,
 * and how solid it is, with the colors already dimmed by that. */
extern const uint8_t art[];
#define ART "/boot/bryair.art"

enum {
	LETTERS = '~' - ' ' + 1,
	INK = 0x1b2025, LIP = 0xeceef1, SOFT = 0x56606b, BLUE = 0x2f6fc4,
	STEEL = 0xc9ced4, WELL = 0x0b1226, TOP = 0x0a1230, BOTTOM = 0x2f7fd6,
	EDGE = 14,		/* the plate's shadow */
	PLATE_W = 400, ROWS = 146, ROW_W = 344, ROW_H = 38, BAR_W = 260,
	BAR_H = 14, ICON = 24, FOOT = 46, GAP = 34, MOST_ART = 16 << 20,
	SPLASH_MAGIC = 0x62727900, SPLASH_THERE = 1, SPLASH_BAR = 2,
};

struct picture {
	const uint8_t *px;	/* NULL without the file: it's all plain then */
	int w, h;
};

struct part { int x, y, w, h; };

/* In the file after the background */
enum { PLATE, CHOSEN, WELL_, FULL, ICONS, PICTURES = ICONS + 8 };
static struct picture pictures[PICTURES], logo;
static const uint8_t *widths, *letters;
static uint32_t *back, *work;	/* the background, and with all that's on it */
static int w, h, letter_h, big;	/* big: pixels for each one */
static bool started;

static uint32_t
word(const uint8_t *p)
{
	uint32_t n;

	memcpy(&n, p, 4);
	return n;
}

static uint32_t
mix(uint32_t a, uint32_t b, uint32_t part)	/* of 256 */
{
	uint32_t rb = (a & 0xff00ff) * (256 - part) + (b & 0xff00ff) * part;
	uint32_t g = (a & 0xff00) * (256 - part) + (b & 0xff00) * part;

	return (rb >> 8 & 0xff00ff) | (g >> 8 & 0xff00);
}

/* ---- The background ---- */

/* Its pictures: how bright, then blue and red, which are half as wide and high */
static uint32_t
sample(const uint8_t *p, int stride, uint32_t x, uint32_t y)
{
	uint32_t fx = x >> 8 & 255, fy = y >> 8 & 255;

	p += (y >> 16) * stride + (x >> 16);
	return ((p[0] * (256 - fx) + p[1] * fx) * (256 - fy) + (p[stride] *
	    (256 - fx) + p[stride + 1] * fx) * fy) >> 16;
}

static uint32_t
byte(int v)
{
	return v < 0 ? 0 : v > 255 ? 255 : v;
}

/* It fills the screen, and what is too much on two sides is cut off. */
static void
background(const uint8_t *p, int pw, int ph)
{
	const uint8_t *blue = p + pw * ph, *red = blue + pw * ph / 4;
	uint32_t step = ((uint32_t)(pw - 2) << 16) / w, left, top;
	uint32_t other = ((uint32_t)(ph - 2) << 16) / h;
	int x, y;

	step = step < other ? step : other;
	left = (((uint32_t)(pw - 2) << 16) - w * step) / 2;
	top = (((uint32_t)(ph - 2) << 16) - h * step) / 2;
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++) {
			uint32_t px = left + x * step, py = top + y * step;
			int l = sample(p, pw, px, py);
			int b = sample(blue, pw / 2, px / 2, py / 2) - 128;
			int r = sample(red, pw / 2, px / 2, py / 2) - 128;

			back[y * w + x] = byte(l + (r * 359 >> 8)) << 16 |
			    byte(l - ((b * 88 + r * 183) >> 8)) << 8 |
			    byte(l + (b * 454 >> 8));
		}
}

/* Read all of the pictures, if the file is there and good. */
static bool
art_read(void)
{
	struct file f;
	const uint8_t *p, *end;
	uint8_t *all;
	int i, pw, ph;

	if (!fs_open(ART, &f) || f.size < 32 || f.size > MOST_ART ||
	    (all = fw_room((size_t)f.size)) == NULL ||
	    !fs_read(&f, 0, all, (size_t)f.size) ||
	    memcmp(all, "bryair 1", 8) != 0)
		return false;
	end = all + f.size;
	pw = word(all + 8);
	ph = word(all + 12);
	if (pw < 4 || ph < 4 || pw > 8192 || ph > 8192 || (pw | ph) & 1 ||
	    pw * ph / 2 * 3 > end - all - 16)
		return false;
	p = all + 16 + pw * ph / 2 * 3;
	for (i = 0; i < PICTURES && end - p >= 8; i++) {
		struct picture *to = &pictures[i];

		to->w = word(p);
		to->h = word(p + 4);
		p += 8;
		if (to->w < 1 || to->h < 1 || to->w > 2048 || to->h > 2048 ||
		    to->w * to->h * 4 > end - p)
			break;
		to->px = p;
		p += to->w * to->h * 4;
	}
	background(all + 16, pw, ph);
	return true;
}

/* ---- Drawing in memory ---- */

static void
box(struct part r, uint32_t rgb)
{
	int i, j;

	for (j = r.y < 0 ? 0 : r.y; j < r.y + r.h && j < h; j++)
		for (i = r.x < 0 ? 0 : r.x; i < r.x + r.w && i < w; i++)
			work[j * w + i] = rgb;
}

static const uint8_t *
pixel(const struct picture *p, int x, int y)
{
	x = x < p->w - 1 ? x : p->w - 1;
	y = y < p->h - 1 ? y : p->h - 1;
	return p->px + (y * p->w + x) * 4;
}

/* Some lines of a picture, "wide" of its pixels: over what's there */
static void
put(const struct picture *p, int from, int wide, int high, int x, int y)
{
	int i, j, k;

	for (j = y < 0 ? -y : 0; j < high * big && y + j < h; j++)
		for (i = x < 0 ? -x : 0; i < wide * big && x + i < w; i++) {
			uint32_t *to = &work[(y + j) * w + x + i], c = 0, v[4];
			const uint8_t *a = pixel(p, i / big, from + j / big);

			/* What's between two pixels is a bit of both. */
			for (k = 0; k < 4 && big == 1; k++)
				v[k] = a[k];
			for (k = 0; k < 4 && big > 1; k++)
				v[k] = (a[k] + pixel(p, (i + 1) / 2, from + j /
				    2)[k] + pixel(p, i / 2, from + (j + 1) /
				    2)[k] + pixel(p, (i + 1) / 2, from + (j +
				    1) / 2)[k]) / 4;
			if (v[3] == 0)
				continue;
			for (k = 0; k < 3; k++)
				c |= byte(v[k] + (*to >> (16 - 8 * k) & 255) *
				    (255 - v[3]) / 255) << (16 - 8 * k);
			*to = c;
		}
}

static int
width(const char *s, int n)
{
	int all = 0;

	for (; *s != '\0' && n > 0; s++, n--)
		if (*s >= ' ' && *s <= '~')
			all += widths[*s - ' '];
	return all * big;
}

static void
text(int x, int y, const char *s, int most, uint32_t rgb, uint32_t strength)
{
	for (; *s != '\0' && most > 0; s++, most--) {
		const uint8_t *p = letters;
		int i, j, n;

		if (*s < ' ' || *s > '~')
			continue;
		n = *s - ' ';
		for (i = 0; i < n; i++)
			p += widths[i] * letter_h;
		for (j = y < 0 ? -y : 0; j < letter_h * big && y + j < h; j++)
			for (i = x < 0 ? -x : 0; i < widths[n] * big && x + i <
			    w; i++) {
				uint32_t *to = &work[(y + j) * w + x + i];
				uint32_t c = p[j / big * widths[n] + i / big];

				*to = mix(*to, rgb, (c + (c >> 7)) * strength >>
				    8);
			}
		x += widths[n] * big;
	}
}

/* On steel, letters are pressed in: there's light on their lower edge. */
static void
steel_text(int x, int y, const char *s, int most, uint32_t rgb)
{
	text(x, y + big, s, most, LIP, 256);
	text(x, y, s, most, rgb, 256);
}

/* In the sky, they have a shadow. */
static void
sky_text(int y, const char *s)
{
	int x = (w - width(s, 999)) / 2;

	text(x, y + big, s, 999, 0x000000, 150);
	text(x, y, s, 999, 0xe6edf7, 256);
}

/* ---- The screen ---- */

static void
restore(struct part r)
{
	int j, x = r.x < 0 ? 0 : r.x;
	int n = (r.x + r.w < w ? r.x + r.w : w) - x;

	for (j = r.y < 0 ? 0 : r.y; n > 0 && j < r.y + r.h && j < h; j++)
		memcpy(work + j * w + x, back + j * w + x, (size_t)n * 4);
}

static void
show(struct part r)
{
	int i, j, x = r.x < 0 ? 0 : r.x;
	int n = (r.x + r.w < w ? r.x + r.w : w) - x;

	for (j = r.y < 0 ? 0 : r.y; n > 0 && j < r.y + r.h && j < h; j++) {
		const uint32_t *from = work + j * w + x;
		uint32_t *to = screen.px + j * screen.stride + x;

		if (screen.red == 16 && screen.green == 8 && screen.blue == 0) {
			memcpy(to, from, (size_t)n * 4);
			continue;
		}
		for (i = 0; i < n; i++)
			to[i] = (from[i] >> 16 & 255) << screen.red |
			    (from[i] >> 8 & 255) << screen.green |
			    (from[i] & 255) << screen.blue;
	}
}

static const struct part *
all(void)
{
	static struct part r;

	r = (struct part){ 0, 0, w, h };
	return &r;
}

/* The logo is a bit over the middle, so that the bar is in the sky as well. */
static int
logo_y(void)
{
	return h * 44 / 100 - logo.h * big / 2;
}

static struct part
bar(void)
{
	return (struct part){ (w - BAR_W * big) / 2, logo_y() + (logo.h + GAP) *
	    big, BAR_W * big, BAR_H * big };
}

/* Where the hint and the bar are, all of it */
static struct part
under(void)
{
	return (struct part){ 0, bar().y - 10 * big, w, 48 * big };
}

static void
well(void)
{
	struct part r = bar();

	if (pictures[WELL_].px != NULL)
		put(&pictures[WELL_], 0, BAR_W, BAR_H, r.x, r.y);
	else
		box(r, WELL);
}

void
draw_start(void)
{
	int y, i;

	if (started)
		return;
	started = true;
	fw_screen();
	if (screen.px == NULL) {
		fw_print("\r\nbryairBSD\r\n");
		return;
	}
	w = screen.w;
	h = screen.h;
	big = h >= 1700 ? 2 : 1;
	letter_h = word(art);
	logo = (struct picture){ art + 12, word(art + 4), word(art + 8) };
	widths = logo.px + logo.w * logo.h * 4;
	letters = widths + LETTERS;
	back = fw_room((size_t)w * h * 4);
	work = fw_room((size_t)w * h * 4);
	if (back == NULL || work == NULL) {
		screen.px = NULL;
		fw_print("\r\nbryairBSD\r\n");
		return;
	}
	if (!art_read())
		for (y = 0; y < h; y++)
			for (i = 0; i < w; i++)
				back[y * w + i] = mix(TOP, BOTTOM, y * 256 / h);
	draw_plain();
}

void
draw_plain(void)
{
	if (screen.px == NULL)
		return;
	restore(*all());
	put(&logo, 0, logo.w, logo.h, (w - logo.w * big) / 2, logo_y());
	show(*all());
}

void
draw_progress(int thousandths)
{
	struct part r = bar();
	int full = BAR_W * thousandths / 1000;

	if (screen.px == NULL)
		return;
	restore(r);
	well();
	if (pictures[FULL].px != NULL)
		put(&pictures[FULL], 0, full, BAR_H, r.x, r.y);
	else
		box((struct part){ r.x, r.y, full * big, r.h }, BLUE);
	show(r);
}

void
draw_hint(const char *s)
{
	if (screen.px != NULL) {
		restore(under());
		sky_text(bar().y - 4 * big, s);
		show(under());
	} else if (*s != '\0') {
		fw_print(s);
		fw_print("\r\n");
	}
}

/* The same, but there's a bar as well */
void
draw_note(const char *s)
{
	struct part r = { 0, bar().y + 16 * big, w, 40 * big };

	if (screen.px != NULL) {
		restore(r);
		sky_text(r.y + 4 * big, s);
		show(r);
	} else {
		fw_print(s);
		fw_print("\r\n");
	}
}

/* A plate with room for this under the logo that is on it. Returns where the room
 * begins. */
static int
plate(int high, int y)
{
	const struct picture *p = &pictures[PLATE];
	int x = (w - PLATE_W * big) / 2, tail = 60;

	restore(*all());
	if (p->px == NULL) {
		box((struct part){ x, y, PLATE_W * big, (ROWS + high) * big },
		    STEEL);
		steel_text((w - width("bryairBSD", 9)) / 2, y + 60 * big,
		    "bryairBSD", 9, INK);
		return y + ROWS * big;
	}
	/* The picture is long enough for the longest menu. For less, a piece
	 * before its end is left out, which can't be seen in brushed steel. */
	put(p, 0, p->w, EDGE + ROWS + high - tail, x - EDGE * big, y - EDGE *
	    big);
	put(p, p->h - EDGE - tail, p->w, tail + EDGE, x - EDGE * big, y +
	    (ROWS + high - tail) * big);
	return y + ROWS * big;
}

void
draw_menu(const char *const *items, const int *icons, int n, int chosen)
{
	static const char hint[] = "Up and down to choose, Enter to go on";
	int x = (w - ROW_W * big) / 2, high = n * ROW_H + FOOT, i, y, at;

	if (screen.px == NULL) {
		fw_print("\r\n");
		for (i = 0; i < n; i++) {
			fw_print(i == chosen ? " > " : "   ");
			fw_print(items[i]);
			fw_print("\r\n");
		}
		return;
	}
	y = (h - (ROWS + high) * big) * 45 / 100;
	/* On a very small screen, what is chosen has to be seen. */
	if (y < 0) {
		y = h - 8 * big - (ROWS + (chosen + 1) * ROW_H) * big;
		y = y > 8 * big ? 8 * big : y;
	}
	y = plate(high, y);
	for (i = 0; i < n; i++) {
		const struct picture *icon = &pictures[ICONS + icons[i]];

		at = y + i * ROW_H * big;
		if (i == chosen && pictures[CHOSEN].px != NULL)
			put(&pictures[CHOSEN], 0, ROW_W, ROW_H, x, at);
		else if (i == chosen)
			box((struct part){ x, at, ROW_W * big, ROW_H * big },
			    BLUE);
		if (icon->px != NULL)
			put(icon, 0, icon->w, icon->h, x + (10 + (ICON -
			    icon->w) / 2) * big, at + (ROW_H - icon->h) / 2 *
			    big);
		at += (ROW_H - letter_h) / 2 * big;
		if (i == chosen) {
			text(x + 46 * big, at - big, items[i], 999, 0, 90);
			text(x + 46 * big, at, items[i], 999, 0xffffff, 256);
		} else
			steel_text(x + 46 * big, at, items[i], 999, INK);
	}
	steel_text((w - width(hint, 999)) / 2, y + (n * ROW_H + 14) * big, hint,
	    999, SOFT);
	show(*all());
}

/* Lines that aren't wider than the menu's. Returns how many there are. */
static int
lines(int y, const char *s, uint32_t rgb, bool draw)
{
	int n = 0, count = 0, i;

	for (; *s != '\0'; s += n, count++) {
		while (*s == ' ')
			s++;
		n = strlen(s);
		while (n > 1 && width(s, n) > ROW_W * big) {
			for (i = n - 1; i > 0 && s[i] != ' '; i--)
				;
			n = i > 0 ? i : n - 1;
		}
		if (draw)
			steel_text((w - width(s, n)) / 2, y + count * letter_h *
			    big, s, n, rgb);
	}
	return count;
}

void
draw_problem(const char *what, const char *more)
{
	int n, y;

	draw_start();
	if (screen.px == NULL) {
		fw_print(what);
		fw_print(" ");
		fw_print(more);
		fw_print("\r\nPress a key to restart\r\n");
		return;
	}
	n = lines(0, what, INK, false) + lines(0, more, SOFT, false);
	y = plate(n * letter_h + 14 + FOOT, (h - (ROWS + n * letter_h + 14 +
	    FOOT) * big) * 45 / 100);
	n = lines(y, what, INK, true) * letter_h * big;
	n += lines(y + n, more, SOFT, true) * letter_h * big;
	lines(y + n + 22 * big, "Press a key to restart", SOFT, true);
	show(*all());
}

/* What is on the screen for the kernel, which keeps something moving along the bar.
 * It stretches the picture, so a very big screen's can be half as big. */
size_t
draw_splash(void *to)
{
	int half = (int64_t)w * h > 5000000 ? 2 : 1, x, y, i, k;
	uint32_t *out = to, sw = w / half, sh = h / half, *where;
	struct part r = bar();
	size_t size = 32 + ((size_t)sw * sh + (size_t)(r.w / half) * (r.h /
	    half)) * 4;

	if (screen.px == NULL)
		return 0;
	if (out == NULL)
		return size;
	where = out + 4 + sw * sh;
	*out++ = sw;
	*out++ = sh;
	*out++ = 4;
	*out++ = SPLASH_MAGIC | SPLASH_THERE | SPLASH_BAR;
	where[0] = r.x / half;
	where[1] = r.y / half;
	where[2] = r.w / half;
	where[3] = r.h / half;
	/* First all with an empty bar, and then the full bar */
	restore(under());
	well();
	for (k = 0; k < 2; k++) {
		for (y = 0; y < (int)(k == 0 ? sh : where[3]); y++)
			for (x = 0; x < (int)(k == 0 ? sw : where[2]); x++) {
				const uint32_t *p = work + ((k == 0 ? 0 : r.y) +
				    y * half) * w + (k == 0 ? 0 : r.x) + x *
				    half;
				uint32_t red = 0, green = 0, blue = 0, c;

				for (i = 0; i < half * half; i++) {
					c = p[i / 2 * w + i % 2];
					red += c >> 16 & 255;
					green += c >> 8 & 255;
					blue += c & 255;
				}
				/* Red is the first byte here. */
				*out++ = 0xff000000 | blue / i << 16 | green /
				    i << 8 | red / i;
			}
		out += 4;
		if (pictures[FULL].px != NULL)
			put(&pictures[FULL], 0, BAR_W, BAR_H, r.x, r.y);
		else
			box(r, BLUE);
	}
	return size;
}
