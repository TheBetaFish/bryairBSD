/* SPDX-License-Identifier: 0BSD */
/* tar, cpio, unzip, and bsdcat are one program: its name says which. */
#include <locale.h>
#include <stdlib.h>

#include "archive.h"

int
main(int argc, char **argv)
{
	const char *name = strrchr(argv[0], '/');

	(void)setlocale(LC_ALL, "");
	name = name ? name + 1 : argv[0];
	if (!strncmp(name, "bsd", 3))
		name += 3;
	if (!strcmp(name, "cpio"))
		return cpio_main(argc, argv);
	if (!strcmp(name, "unzip"))
		return unzip_main(argc, argv);
	if (!strcmp(name, "cat"))
		return cat_main(argc, argv);
	return tar_main(argc, argv);
}
