/* SPDX-License-Identifier: 0BSD */
/*
 * What is on the screen. The logo is in its middle, where the kernel then puts
 * it too, so it stays there until the desktop comes. Without a screen for
 * pictures, for example over a cable, it's all text.
 */
#include "boot.h"

/* mkart.c makes this file: the logo's size and pixels (red, green and blue),
 * and the letters from ' ' to '~': the height that they all have, the width of
 * each, and how much of each pixel is covered. */
extern const uint8_t art[];

enum {
	LETTERS = '~' - ' ' + 1,
	BACK = 0x000000, TEXT = 0xe8eaee, QUIET = 0x7d838c, BAR = 0x24272c,
	BLUE = 0x2f7de0, ROW = 34, ROW_WIDTH = 320, BAR_WIDTH = 220,
};

static uint32_t logo_w, logo_h, letter_h, big;	/* big: pixels for each one */
static const uint8_t *logo, *widths, *letters;
static bool started;
static int logo_y;

static uint32_t
color(uint32_t rgb)
{
	return (rgb >> 16 & 255) << screen.red | (rgb >> 8 & 255) <<
	    screen.green | (rgb & 255) << screen.blue;
}

static uint32_t
mix(uint32_t back, uint32_t front, uint32_t cover)
{
	uint32_t c = 0;
	int i;

	for (i = 0; i < 24; i += 8)
		c |= (((back >> i & 255) * (255 - cover) + (front >> i & 255) *
		    cover) / 255) << i;
	return c;
}

static void
box(int x, int y, int w, int h, uint32_t rgb)
{
	uint32_t c = color(rgb);
	int i, j;

	for (j = y < 0 ? 0 : y; j < y + h && j < (int)screen.h; j++)
		for (i = x < 0 ? 0 : x; i < x + w && i < (int)screen.w; i++)
			screen.px[j * screen.stride + i] = c;
}

static int
width(const char *s)
{
	int w = 0;

	for (; *s != '\0'; s++)
		if (*s >= ' ' && *s <= '~')
			w += widths[*s - ' '];
	return w * big;
}

static void
text(int x, int y, const char *s, uint32_t front, uint32_t back)
{
	for (; *s != '\0'; s++) {
		const uint8_t *p = letters;
		uint32_t i, j, n;

		if (*s < ' ' || *s > '~')
			continue;
		n = *s - ' ';
		for (i = 0; i < n; i++)
			p += widths[i] * letter_h;
		for (j = 0; j < letter_h; j++)
			for (i = 0; i < widths[n]; i++)
				if (p[j * widths[n] + i] != 0)
					box(x + i * big, y + j * big, big, big,
					    mix(back, front,
					    p[j * widths[n] + i]));
		x += widths[n] * big;
	}
}

static void
middle(int y, const char *s, uint32_t front)
{
	box(0, y, screen.w, letter_h * big, BACK);
	text(((int)screen.w - width(s)) / 2, y, s, front, BACK);
}

static int
under_logo(void)
{
	return logo_y + (logo_h + 28) * big;
}

/* The kernel shows it in the middle too, so it doesn't move after that. */
static int
logo_middle(void)
{
	return ((int)screen.h - (int)(logo_h * big)) / 2;
}

static void
logo_draw(int y)
{
	uint32_t i, j;

	logo_y = y;
	box(0, 0, screen.w, screen.h, BACK);
	for (j = 0; j < logo_h; j++)
		for (i = 0; i < logo_w; i++) {
			const uint8_t *p = logo + (j * logo_w + i) * 3;

			box(((int)screen.w - (int)(logo_w * big)) / 2 +
			    (int)(i * big), y + (int)(j * big), big, big,
			    (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
		}
}

void
draw_start(void)
{
	const uint32_t *size = (const uint32_t *)(const void *)art;

	if (started)
		return;
	started = true;
	fw_screen();
	if (screen.px == NULL) {
		fw_print("\r\nbryairBSD\r\n");
		return;
	}
	logo_w = size[0];
	logo_h = size[1];
	letter_h = size[2];
	logo = art + 12;
	widths = logo + logo_w * logo_h * 3;
	letters = widths + LETTERS;
	big = screen.h >= 1900 ? 2 : 1;
	logo_draw(logo_middle());
}

void
draw_progress(int thousandths)
{
	int w = BAR_WIDTH * big, x = ((int)screen.w - w) / 2;
	int y = under_logo() + 8 * big;

	if (screen.px == NULL)
		return;
	box(x, y, w * thousandths / 1000, 4 * big, BLUE);
	box(x + w * thousandths / 1000, y, w - w * thousandths / 1000, 4 * big,
	    BAR);
}

void
draw_hint(const char *s)
{
	if (screen.px != NULL)
		middle(screen.h - 48 * big, s, QUIET);
	else if (*s != '\0') {
		fw_print(s);
		fw_print("\r\n");
	}
}

void
draw_menu(const char *const *items, int n, int chosen)
{
	int i, x = ((int)screen.w - (int)(ROW_WIDTH * big)) / 2;
	int y, end;

	if (screen.px == NULL) {
		fw_print("\r\n");
		for (i = 0; i < n; i++) {
			fw_print(i == chosen ? " > " : "   ");
			fw_print(items[i]);
			fw_print("\r\n");
		}
		return;
	}
	/* The logo moves up if the last ones don't fit under it. */
	end = logo_middle() + ((int)logo_h + 28 + n * ROW + 64) * big;
	y = logo_middle() - (end > (int)screen.h ? end - (int)screen.h : 0);
	y = y < 0 ? 0 : y;
	if (y != logo_y)
		logo_draw(y);
	y = under_logo();
	for (i = 0; i < n; i++) {
		uint32_t back = i == chosen ? BLUE : BACK;

		box(x, y + i * ROW * big, ROW_WIDTH * big, ROW * big, back);
		text(((int)screen.w - width(items[i])) / 2, y + (i * ROW + (ROW
		    - (int)letter_h) / 2) * big, items[i], i == chosen ?
		    0xffffff : TEXT, back);
	}
	draw_hint("Up and down to choose, Enter to go on");
}

void
draw_plain(void)
{
	int y = under_logo();

	if (screen.px != NULL && logo_y != logo_middle())
		logo_draw(logo_middle());
	else if (screen.px != NULL)
		box(0, y, screen.w, screen.h - y, BACK);
}

void
draw_problem(const char *what, const char *more)
{
	draw_start();
	if (screen.px == NULL) {
		fw_print(what);
		fw_print(" ");
		fw_print(more);
		fw_print("\r\nPress a key to restart\r\n");
		return;
	}
	draw_plain();
	middle(under_logo(), what, TEXT);
	middle(under_logo() + 30 * big, more, QUIET);
	draw_hint("Press a key to restart");
}

size_t
draw_splash(void *to)
{
	uint32_t w = logo_w * big, h = logo_h * big, x, y, *out = to;

	if (screen.px == NULL)
		return 0;
	if (out == NULL)
		return 16 + (size_t)w * h * 4;
	out[0] = w;
	out[1] = h;
	out[2] = 4;
	out[3] = 0;
	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++) {
			const uint8_t *p = logo + (y / big * logo_w + x / big) *
			    3;

			/* Red is the first byte here. */
			out[4 + y * w + x] = 0xff000000 | (uint32_t)p[2] << 16 |
			    (uint32_t)p[1] << 8 | p[0];
		}
	return 16 + (size_t)w * h * 4;
}
