/* SPDX-License-Identifier: 0BSD */
/* Reading from any place of a partition, though disks only read whole sectors */
#include "boot.h"
#include "disk.h"

bool
fw_read(int part, uint64_t at, void *to, size_t n)
{
	uint32_t shift = disk_shift(part), offset, sectors;
	uint8_t *p = to;
	size_t now;

	while (n > 0) {
		offset = at & ((1u << shift) - 1);
		now = DISK_ROOM - offset;
		if (now > n)
			now = n;
		sectors = (offset + now + (1u << shift) - 1) >> shift;
		if (!disk_sectors(part, at >> shift, sectors))
			return false;
		memcpy(p, disk_room + offset, now);
		p += now;
		at += now;
		n -= now;
	}
	return true;
}

bool
fw_write(int part, uint64_t at, const void *from, size_t n)
{
	uint32_t shift = disk_shift(part), offset = at & ((1u << shift) - 1);

	if (offset + n > 1u << shift || !disk_sectors(part, at >> shift, 1))
		return false;
	memcpy(disk_room + offset, from, n);
	return disk_write(part, at >> shift);
}
