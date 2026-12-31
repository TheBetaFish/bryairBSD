/* SPDX-License-Identifier: 0BSD */
/*
 * Makes the loader's pictures with the desktop's own drawing, so that they look
 * like the login screen that comes after them. It's for the computer that builds,
 * and uses the desktop's source. "make art" runs it, and that is only needed when
 * the desktop's look changes.
 *
 * art.bin is part of the loader: the logo, and the letters. bryair.art is a file in
 * /boot: the background, and what the menu is made of.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "color.h"
#include "desk.h"
#include "look.h"
#include "settings.h"
#include "wall.h"

enum {
	WIDE = 1920, HIGH = 1200, LOGO_WIDTH = 320, SIZE = 16, HEIGHT = 24,
	BASELINE = 17, PLATE_W = 400, PLATE_H = 720, ROW_W = 344, ROW_H = 38,
	BAR_W = 260, BAR_H = 14, ICON = 24, EDGE = 14,
};

static void
word(FILE *f, uint32_t n)
{
	fwrite(&n, 4, 1, f);
}

/* Red, green, blue, and how solid it is, with the colors already dimmed by that */
static void
picture(FILE *f, const struct surface *s)
{
	int x, y;

	word(f, s->w);
	word(f, s->h);
	for (y = 0; y < s->h; y++)
		for (x = 0; x < s->w; x++) {
			uint32_t c = s->px[y * s->stride + x];

			putc(c >> 16 & 255, f);
			putc(c >> 8 & 255, f);
			putc(c & 255, f);
			putc(c >> 24, f);
		}
}

static uint8_t
byte(float v)
{
	return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)(v + 0.5f);
}

/* How bright each pixel is, and then the two parts of its color, which are half as
 * wide and high: that's half the size, and nobody sees it. */
static void
space(FILE *f, const struct surface *s)
{
	int x, y, i, part;

	word(f, s->w);
	word(f, s->h);
	for (y = 0; y < s->h; y++)
		for (x = 0; x < s->w; x++) {
			uint32_t c = s->px[y * s->stride + x];

			putc(byte(0.299f * (c >> 16 & 255) + 0.587f * (c >> 8 &
			    255) + 0.114f * (c & 255)), f);
		}
	for (part = 0; part < 2; part++)
		for (y = 0; y < s->h; y += 2)
			for (x = 0; x < s->w; x += 2) {
				float r = 0, g = 0, b = 0;

				for (i = 0; i < 4; i++) {
					uint32_t c = s->px[(y + i / 2) *
					    s->stride + x + i % 2];

					r += (c >> 16 & 255) / 4.0f;
					g += (c >> 8 & 255) / 4.0f;
					b += (c & 255) / 4.0f;
				}
				putc(byte(128 + (part == 0 ? 0.5f * b -
				    0.1687f * r - 0.3313f * g : 0.5f * r -
				    0.4187f * g - 0.0813f * b)), f);
			}
}

static void
letters(FILE *f)
{
	int c, x, y;

	for (c = ' '; c <= '~'; c++)
		putc(text_width((char[]){ c, 0 }, SIZE, 0), f);
	for (c = ' '; c <= '~'; c++) {
		char s[] = { c, 0 };
		struct surface *cell = surface_new(text_width(s, SIZE, 0),
		    HEIGHT);

		fill(cell, (struct rect){ 0, 0, cell->w, HEIGHT }, 0xff000000);
		text(cell, 0, BASELINE, s, SIZE, 0, 0xffffffff);
		for (y = 0; y < HEIGHT; y++)
			for (x = 0; x < cell->w; x++)
				putc(cell->px[y * cell->stride + x] & 255, f);
		surface_free(cell);
	}
}

/* The steel plate of the login screen, with its shadow around it */
static struct surface *
plate(struct surface *logo)
{
	const char *title = "bryairBSD";
	struct surface *s = surface_new(PLATE_W + 2 * EDGE, PLATE_H + 2 * EDGE);
	struct surface *small = surface_scaled(logo, 118, logo->h * 118 /
	    logo->w);
	struct rect all = { EDGE, EDGE, PLATE_W, PLATE_H };
	int i;

	for (i = EDGE; i > 0; i--)
		round_fill(s, (struct rect){ EDGE - i, EDGE - i, PLATE_W + 2 * i,
		    PLATE_H + 2 * i }, i, i, 0x0a000000, 0x0a000000);
	plate_draw(s, all);
	round_line(s, all, corner(), corner(), 1, theme.frame);
	blit(s, small, (struct rect){ 0, 0, small->w, small->h }, EDGE +
	    (PLATE_W - small->w) / 2, EDGE + 18);
	steel_text(s, EDGE + (PLATE_W - text_width(title, 20, TEXT_BOLD)) / 2,
	    EDGE + 18 + small->h + 30, title, 20, TEXT_BOLD, theme.ink);
	return s;
}

int
main(int argc, char **argv)
{
	/* In the order of main.c's enum what. ICON_NONE is the logo. */
	static const enum icon icons[] = { ICON_NONE, ICON_TERMINAL, ICON_MONITOR,
	    ICON_NONE, ICON_SETTINGS, ICON_RESTART, ICON_POWER, ICON_COMPUTER };
	static uint8_t png[4 << 20];
	struct rect bar = { 0, 0, BAR_W, BAR_H };
	struct surface *logo, *s;
	char path[4096];
	FILE *f;
	size_t i;

	if (argc != 2) {
		fprintf(stderr, "usage: mkart desktop-source\n");
		return 1;
	}
	snprintf(path, sizeof(path), "%s/data/logo.png", argv[1]);
	logo = png_load(path);
	snprintf(path, sizeof(path), "%s/data/icons.png", argv[1]);
	f = fopen(path, "rb");
	if (logo == NULL || f == NULL || !icons_start(png, fread(png, 1,
	    sizeof(png), f)))
		die("the desktop's pictures can't be read");
	fclose(f);
	settings_reset();
	theme_update();

	if ((f = fopen("art.bin", "wb")) == NULL)
		die("art.bin can't be written");
	word(f, HEIGHT);
	picture(f, surface_scaled(logo, LOGO_WIDTH, logo->h * LOGO_WIDTH /
	    logo->w));
	letters(f);
	fclose(f);

	if ((f = fopen("bryair.art", "wb")) == NULL)
		die("bryair.art can't be written");
	fwrite("bryair 1", 8, 1, f);
	space(f, wall_draw(&settings, WIDE, HIGH));
	picture(f, plate(logo));
	s = surface_new(ROW_W, ROW_H);
	accent_fill(s, (struct rect){ 0, 0, ROW_W, ROW_H }, false);
	picture(f, s);
	s = surface_new(BAR_W, BAR_H);
	fill(s, bar, 0x90000000);
	well_draw(s, bar);
	picture(f, s);
	s = surface_new(BAR_W, BAR_H);
	accent_fill(s, bar, false);
	picture(f, s);
	for (i = 0; i < sizeof(icons) / sizeof(*icons); i++) {
		s = icons[i] == ICON_NONE ? surface_scaled(logo, ICON, logo->h *
		    ICON / logo->w) : surface_new(ICON, ICON);
		if (icons[i] != ICON_NONE)
			icon_draw(s, icons[i], 0, 0, ICON);
		picture(f, s);
	}
	if (fclose(f) != 0)
		die("bryair.art can't be written");
	return 0;
}
