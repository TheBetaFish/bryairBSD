/*-
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Beckhoff Automation GmbH & Co. KG
 *
 */

#ifndef _SYS_SPLASH_H_
#define	_SYS_SPLASH_H_

#include <sys/types.h>

struct splash_info {
	uint32_t si_width;
	uint32_t si_height;
	uint32_t si_depth;
	/*
	 * bryairBSD's loader has these too. With other ones, it's a gap that
	 * isn't filled in.
	 */
	uint32_t si_flags;
};

#define	SPLASH_MAGIC	0x62727900	/* or'ed with these: */
#define	SPLASH_THERE	0x01	/* The loader left it on the screen. */
#define	SPLASH_BAR	0x02	/* It fills the screen, and has a bar. */
#define	SPLASH_FLAG(si, f) \
	(((si)->si_flags & ~0xffu) == SPLASH_MAGIC && ((si)->si_flags & (f)) != 0)

/*
 * A bar in the image, for something that moves along it. This comes after the
 * image's pixels, and after it are the bar's pixels when it's full.
 */
struct splash_bar {
	uint32_t sb_x;
	uint32_t sb_y;
	uint32_t sb_width;
	uint32_t sb_height;
};

#endif	/* _SYS_SPLASH_H_ */
