/* SPDX-License-Identifier: 0BSD */
/*
 * Reads files from UFS2, the system's file system. Where everything is on the
 * disk is in fs(5). Files are in blocks, and an inode has the numbers of the
 * first 12 of a file's, and of blocks with the numbers of more.
 */
#include "boot.h"

enum {
	SUPERBLOCK = 65536, SUPERBLOCK_SIZE = 8192, MAGIC = 0x19540119,
	INODE = 256, ROOT = 2,
	IS_KIND = 0170000, IS_FOLDER = 0040000, IS_FILE = 0100000,
	IS_LINK = 0120000,
	BIGGEST_BLOCK = 65536,
};

static struct {
	int part;
	uint32_t inodes_at, block, fragment, per_block;	/* sizes in bytes */
	uint32_t inodes, fragments;	/* in each group */
	uint32_t groups;
	int block_shift, fragment_shift;
} fs;

/* The last block of block numbers of each level */
static struct {
	uint64_t at;
	uint64_t numbers[BIGGEST_BLOCK / 8];
} known[3];
static uint8_t names[BIGGEST_BLOCK] __attribute__((aligned(4096)));

static int
power(uint32_t n)
{
	int i = 0;

	while (i < 31 && 1u << i < n)
		i++;
	return 1u << i == n ? i : -1;
}

bool
fs_mount(int part)
{
	static uint8_t sb[SUPERBLOCK_SIZE] __attribute__((aligned(4096)));
	const uint32_t *w = (const uint32_t *)(void *)sb;
	int i;

	if (!fw_read(part, SUPERBLOCK, sb, sizeof(sb)) || w[1372 / 4] != MAGIC)
		return false;
	fs.part = part;
	fs.inodes_at = w[16 / 4];
	fs.groups = w[44 / 4];
	fs.block = w[48 / 4];
	fs.fragment = w[52 / 4];
	fs.inodes = w[184 / 4];
	fs.fragments = w[188 / 4];
	fs.block_shift = power(fs.block);
	fs.fragment_shift = power(fs.fragment);
	fs.per_block = fs.block / 8;
	for (i = 0; i < 3; i++)
		known[i].at = 0;
	return fs.block >= 4096 && fs.block <= BIGGEST_BLOCK && fs.inodes > 0 &&
	    fs.fragment >= 512 && fs.fragment <= fs.block && fs.groups > 0 &&
	    fs.block_shift > 0 && fs.fragment_shift > 0;
}

/* "number" counts fragments from the start of the partition. */
static bool
read_at(uint64_t number, uint32_t offset, void *to, size_t n)
{
	return fw_read(fs.part, (number << fs.fragment_shift) + offset, to, n);
}

static bool
inode(uint32_t number, struct file *f)
{
	uint8_t raw[INODE];
	uint32_t group = number / fs.inodes, n = number % fs.inodes;

	if (group >= fs.groups || !read_at((uint64_t)group * fs.fragments +
	    fs.inodes_at, n * INODE, raw, INODE))
		return false;
	memcpy(&f->mode, raw, 2);
	memcpy(&f->size, raw + 16, 8);
	memcpy(f->blocks, raw + 112, sizeof(f->blocks));
	memcpy(f->link, raw + 112, sizeof(f->link));
	return true;
}

/* The number of a file's block on the disk. 0 is a hole. */
static bool
find_block(const struct file *f, uint64_t block, uint64_t *number)
{
	int bits = fs.block_shift - 3, level, i;

	if (block < 12) {
		*number = f->blocks[block];
		return true;
	}
	block -= 12;
	for (level = 0; block >> (bits * (level + 1)) != 0; level++) {
		if (level == 2)
			return false;
		block -= (uint64_t)1 << (bits * (level + 1));
	}
	*number = f->blocks[12 + level];
	for (i = level; i >= 0; i--) {
		if (*number == 0)
			return true;
		if (known[i].at != *number) {
			known[i].at = 0;
			if (!read_at(*number, 0, known[i].numbers, fs.block))
				return false;
			known[i].at = *number;
		}
		*number = known[i].numbers[(block >> (bits * i)) &
		    (fs.per_block - 1)];
	}
	return true;
}

bool
fs_read(const struct file *f, uint64_t at, void *to, size_t n)
{
	uint8_t *p = to;

	if (at > f->size || n > f->size - at)
		return false;
	while (n > 0) {
		uint32_t offset = at & (fs.block - 1);
		uint64_t block = at >> fs.block_shift, first, next;
		size_t part = fs.block - offset;

		if (!find_block(f, block, &first))
			return false;
		/* Blocks that are next to each other are read at once. */
		while (first != 0 && part < n && part < 1 << 20) {
			if (!find_block(f, block + 1, &next))
				return false;
			if (next != first + ((++block - (at >>
			    fs.block_shift)) << (fs.block_shift -
			    fs.fragment_shift)))
				break;
			part += fs.block;
		}
		if (part > n)
			part = n;
		if (first == 0)
			memset(p, 0, part);
		else if (!read_at(first, offset, p, part))
			return false;
		p += part;
		at += part;
		n -= part;
	}
	return true;
}

/* Calls each() for every name in a folder, or looks for one of them. */
static uint32_t
folder(const struct file *f, const char *wanted, void (*each)(const char *))
{
	uint64_t at;
	uint32_t i, n, number;
	uint16_t length;

	for (at = 0; at < f->size; at += n) {
		n = f->size - at < fs.block ? (uint32_t)(f->size - at) :
		    fs.block;
		if (!fs_read(f, at, names, n))
			return 0;
		for (i = 0; i + 8 < n; i += length) {
			char name[256];
			uint8_t size = names[i + 7];

			memcpy(&number, names + i, 4);
			memcpy(&length, names + i + 4, 2);
			if (length < 8 || i + length > n || size + 8 > length)
				return 0;
			memcpy(name, names + i + 8, size);
			name[size] = '\0';
			if (number == 0)
				continue;
			if (each != NULL)
				each(name);
			else if (strcmp(name, wanted) == 0)
				return number;
		}
	}
	return 0;
}

bool
fs_open(const char *path, struct file *f)
{
	static char left[1024], more[1024];
	struct file up;
	int links = 0;

	copy_text(left, sizeof(left), path);
	if (!inode(ROOT, f))
		return false;
	for (;;) {
		char name[256];
		size_t i = 0, n = 0;
		uint32_t number;

		while (left[i] == '/')
			i++;
		if (left[i] == '\0')
			return true;
		while (left[i] != '\0' && left[i] != '/' && n < 255)
			name[n++] = left[i++];
		name[n] = '\0';
		memmove(left, left + i, strlen(left + i) + 1);
		if ((f->mode & IS_KIND) != IS_FOLDER)
			return false;
		up = *f;
		number = folder(f, name, NULL);
		if (number == 0 || !inode(number, f))
			return false;
		if ((f->mode & IS_KIND) != IS_LINK)
			continue;
		/* Go on where it points to. */
		if (f->size >= sizeof(more) || ++links > 16)
			return false;
		if (f->size < sizeof(f->link))
			memcpy(more, f->link, (size_t)f->size);
		else if (!fs_read(f, 0, more, (size_t)f->size))
			return false;
		more[f->size] = '\0';
		add_text(more, sizeof(more), left);
		copy_text(left, sizeof(left), more);
		*f = up;
		if (left[0] == '/' && !inode(ROOT, f))
			return false;
	}
}

bool
fs_text(const char *path, char *to, size_t room)
{
	struct file f;
	size_t n;

	to[0] = '\0';
	if (!fs_open(path, &f) || (f.mode & IS_KIND) != IS_FILE)
		return false;
	n = f.size < room ? (size_t)f.size : room - 1;
	if (!fs_read(&f, 0, to, n))
		return false;
	to[n] = '\0';
	return true;
}

bool
fs_overwrite(const char *path, const char *text, size_t n)
{
	struct file f;

	return fs_open(path, &f) && (f.mode & IS_KIND) == IS_FILE && n <=
	    f.size && f.blocks[0] != 0 && fw_write(fs.part, f.blocks[0] <<
	    fs.fragment_shift, text, n);
}

bool
fs_list(const char *path, void (*each)(const char *name))
{
	struct file f;

	if (!fs_open(path, &f) || (f.mode & IS_KIND) != IS_FOLDER)
		return false;
	folder(&f, NULL, each);
	return true;
}
