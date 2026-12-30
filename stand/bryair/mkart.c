/* SPDX-License-Identifier: 0BSD */
/*
 * Makes art.bin, which draw.c shows, from the desktop's logo and typeface. It's
 * for the computer that builds, and uses the desktop's source. "make art" runs
 * it, and that is only needed when one of these changes.
 */
#include <stdio.h>

#include "gfx.h"

enum { LOGO_WIDTH = 320, SIZE = 17, HEIGHT = 24, BASELINE = 18 };

int
main(int argc, char **argv)
{
	struct surface *logo, *cell;
	uint32_t head[3] = { LOGO_WIDTH, 0, HEIGHT };
	int c, i, x, y;

	if (argc != 2 || (logo = png_load(argv[1])) == NULL) {
		fprintf(stderr, "usage: mkart logo.png >art.bin\n");
		return 1;
	}
	head[1] = logo->h * LOGO_WIDTH / logo->w;
	logo = surface_scaled(logo, head[0], head[1]);
	fwrite(head, sizeof(head), 1, stdout);
	/* Colors are already multiplied by how solid a pixel is, which is what
	 * they look like on black. */
	for (y = 0; y < logo->h; y++)
		for (x = 0; x < logo->w; x++)
			for (i = 16; i >= 0; i -= 8)
				putchar(logo->px[y * logo->stride + x] >> i &
				    255);
	for (c = ' '; c <= '~'; c++)
		putchar(text_width((char[]){ c, 0 }, SIZE, 0));
	for (c = ' '; c <= '~'; c++) {
		char s[] = { c, 0 };

		cell = surface_new(text_width(s, SIZE, 0), HEIGHT);
		fill(cell, (struct rect){ 0, 0, cell->w, HEIGHT }, 0xff000000);
		text(cell, 0, BASELINE, s, SIZE, 0, 0xffffffff);
		for (y = 0; y < HEIGHT; y++)
			for (x = 0; x < cell->w; x++)
				putchar(cell->px[y * cell->stride + x] & 255);
		surface_free(cell);
	}
	return 0;
}
