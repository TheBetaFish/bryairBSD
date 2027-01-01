/* SPDX-License-Identifier: 0BSD */
/*
 * bryairBSD's boot loader. It finds the system's disk, reads the kernel from
 * it, and starts that. efi.c and bios.c are for the two kinds of firmware, and
 * the rest is the same for both.
 */
#ifndef BOOT_H
#define BOOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* lib.c */
void *memcpy(void *to, const void *from, size_t n);
void *memmove(void *to, const void *from, size_t n);
void *memset(void *to, int byte, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
bool begins(const char *s, const char *with);
bool ends(const char *s, const char *with);
/* These cut off what doesn't fit. */
void copy_text(char *to, size_t room, const char *from);
void add_text(char *to, size_t room, const char *more);
void add_number(char *to, size_t room, uint64_t n, int base);
int number(const char *s);

/* The firmware: efi.c or bios.c */
struct screen {
	uint32_t *px;		/* NULL when there is only text */
	uint64_t bytes;
	uint32_t w, h, stride;	/* in pixels */
	uint8_t red, green, blue;	/* how far they're shifted */
};
extern struct screen screen;

/* Called when the settings are there, as they can say how big it is */
void fw_screen(void);

/* The size that's asked for with screen_size="1280x800": false if none is */
bool size_wanted(uint32_t *w, uint32_t *h);
/* One that the screen can have. The desktop offers them, and finds them in
 * screen_sizes.0, screen_sizes.1, and so on. */
void size_add(uint32_t w, uint32_t h);

enum { KEY_NONE, KEY_ENTER = '\r', KEY_ESC = 27, KEY_UP = 256, KEY_DOWN };

void fw_print(const char *s);
int fw_key(void);		/* KEY_NONE if none was pressed */
uint32_t fw_ms(void);		/* a clock that starts anywhere */
int fw_parts(void);		/* how many partitions could be the system's */
/* A partition's own number (its GUID, 16 bytes), or NULL */
const uint8_t *fw_part_id(int part);
bool fw_read(int part, uint64_t at, void *to, size_t n);
/* This only changes a few bytes, all in one sector. */
bool fw_write(int part, uint64_t at, const void *from, size_t n);
/* A block that begins at a multiple of 2 MB, under 4 GB, with "more" bytes
 * after it that nothing else is in. It's asked for once. */
void *fw_memory(size_t n, size_t more);
/* Some memory for the loader itself. All of it is asked for before that block. */
void *fw_room(size_t n);
/* Other systems that the firmware can start, by number: their names, or NULL */
const char *fw_other(int i);
_Noreturn void fw_start_other(int i);
bool fw_has_setup(void);
_Noreturn void fw_setup(void);	/* go to the firmware's own settings */
_Noreturn void fw_restart(void);
_Noreturn void fw_off(void);
/* Add what the kernel has to know from the firmware. */
void fw_describe(void);
/* Add the list of what memory there is, which has to be the last thing, and
 * start the kernel. */
_Noreturn void fw_start(uint64_t entry);

/* ufs.c: reading files */
struct file {
	uint64_t size, blocks[15];
	uint16_t mode;
	char link[120];
};
bool fs_mount(int part);
bool fs_open(const char *path, struct file *f);
bool fs_read(const struct file *f, uint64_t at, void *to, size_t n);
/* A small text file, ended by a 0. It's cut off if it's too long. */
bool fs_text(const char *path, char *to, size_t room);
/* Other bytes at the start of a file, which stays as long as it is. */
bool fs_overwrite(const char *path, const char *text, size_t n);
/* Calls each() for every name in a folder. */
bool fs_list(const char *path, void (*each)(const char *name));

/* config.c: the settings in /boot */
const char *get(const char *name);	/* NULL if it isn't set */
bool is_on(const char *name);
void set(const char *name, const char *value);
void unset(const char *name);
void config_read(void);
size_t config_store(char *to, size_t room);
void config_each(void (*each)(const char *name, const char *value));

/* kernel.c */
/* Read it into memory. "part_done" is called with 0 to 1000 as it goes on. */
const char *kernel_load(const char *path, void (*part_done)(int));
_Noreturn void kernel_start(const char *path);
/* One thing that the kernel is told */
void *tell(uint32_t what, const void *data, uint32_t n);
void tell_string(uint32_t what, const char *s);
void tell_number(uint32_t what, uint64_t n);
/* Where something in the kernel's block will be for the kernel */
uint64_t seen(const void *p);
void tell_extras(void);
/* Called last: where the list begins, and where the block ends */
void tell_end(uint32_t *list, uint32_t *end);
void *tell_place(uint32_t *room);	/* for the memory list */
/* A table of the kernel's first view of the memory. It needs PAGES pages. */
enum { PAGES = 8 };
void page_tables(void *pages);
/* What the makers of the computer say about it: a table that firmware has */
void smbios(const void *at, uint32_t n);

/* draw.c */
void draw_start(void);
void draw_progress(int thousandths);
void draw_hint(const char *s);
void draw_note(const char *s);	/* below the bar */
/* The icons are main.c's enum what. */
void draw_menu(const char *const *items, const int *icons, int n, int chosen);
void draw_plain(void);		/* away with the menu */
void draw_problem(const char *what, const char *more);
/* The picture as the kernel can show it, or how much room that needs */
size_t draw_splash(void *to);

/* main.c */
_Noreturn void boot(void);

#endif
