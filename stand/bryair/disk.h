/* SPDX-License-Identifier: 0BSD */
/* What disk.c needs from efi.c or bios.c */
#ifndef DISK_H
#define DISK_H

#include <stdbool.h>
#include <stdint.h>

enum { DISK_ROOM = 64 * 1024 };
extern uint8_t *disk_room;		/* where sectors go */

uint32_t disk_shift(int part);		/* 9 for sectors of 512 bytes */
/* Read them to disk_room. */
bool disk_sectors(int part, uint64_t first, uint32_t count);
/* Write the first one that's in disk_room. */
bool disk_write(int part, uint64_t sector);

#endif
