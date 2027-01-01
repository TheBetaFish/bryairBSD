/* SPDX-License-Identifier: 0BSD */
/* What the loader uses of UEFI, by its specification (uefi.org). What it doesn't
 * use is only there to take up its room. */
#ifndef EFI_H
#define EFI_H

#include <stdint.h>

#define API __attribute__((ms_abi))

typedef uint64_t status;		/* 0 is good */
typedef void *handle;
typedef uint16_t wide;

struct guid {
	uint32_t a;
	uint16_t b, c;
	uint8_t d[8];
};

struct table_head {
	uint64_t signature;
	uint32_t revision, size, crc, reserved;
};

struct key {
	uint16_t scan;
	wide c;
};

struct text_in {
	void *reset;
	status (API *read)(struct text_in *, struct key *);
	void *wait;
};

struct text_out {
	void *reset;
	status (API *print)(struct text_out *, const wide *);
	void *test, *query, *set_mode, *color;
	status (API *clear)(struct text_out *);
	void *move;
	status (API *cursor)(struct text_out *, uint8_t);
	void *mode;
};

struct memory {
	uint32_t type, unused;
	uint64_t at, seen_at, pages, flags;
};

enum { ANY_PAGES, MAX_ADDRESS, LOADER_CODE = 1, LOADER_DATA = 2 };
#define MEMORY_RUNTIME ((uint64_t)1 << 63)	/* the firmware goes on using it */

struct boot_services {
	struct table_head head;
	void *raise, *restore;
	status (API *pages)(int how, int type, uint64_t n, uint64_t *at);
	status (API *free_pages)(uint64_t at, uint64_t n);
	status (API *map)(uint64_t *size, void *map, uint64_t *key,
	    uint64_t *each, uint32_t *version);
	void *pool, *free_pool, *events[6], *install, *reinstall, *uninstall;
	status (API *protocol)(handle, const struct guid *, void **);
	void *reserved, *notify, *locate, *locate_path, *configure, *load,
	    *start, *exit, *unload;
	status (API *leave)(handle, uint64_t key);
	void *monotonic;
	status (API *stall)(uint64_t us);
	status (API *watchdog)(uint64_t seconds, uint64_t code, uint64_t size,
	    const wide *);
	void *connect, *disconnect, *open, *close, *information, *per_handle;
	status (API *handles)(int how, const struct guid *, void *key,
	    uint64_t *n, handle **);
	status (API *find)(const struct guid *, void *registration, void **);
};

enum { RESET_COLD, RESET_WARM, RESET_OFF };

struct runtime_services {
	struct table_head head;
	void *time[4];
	status (API *moved)(uint64_t size, uint64_t each, uint32_t version,
	    void *map);
	void *convert;
	status (API *get)(const wide *name, const struct guid *,
	    uint32_t *flags, uint64_t *size, void *);
	void *next;
	status (API *set)(const wide *name, const struct guid *, uint32_t flags,
	    uint64_t size, const void *);
	void *count;
	void (API *reset)(int how, status, uint64_t size, const void *);
};

struct system_table {
	struct table_head head;
	const wide *vendor;
	uint32_t revision;
	handle in_handle;
	struct text_in *in;
	handle out_handle;
	struct text_out *out;
	handle error_handle;
	struct text_out *error;
	struct runtime_services *runtime;
	struct boot_services *boot;
	uint64_t ntables;
	struct {
		struct guid id;
		void *at;
	} *tables;
};

struct loaded_image {
	uint32_t revision;
	handle parent;
	struct system_table *system;
	handle device;
};

struct device_path {
	uint8_t type, subtype, size[2];
};

struct media {
	uint32_t id;
	uint8_t removable, present, partition, read_only, caching;
	uint32_t sector, align;
	uint64_t last;
};

struct block_io {
	uint64_t revision;
	struct media *media;
	void *reset;
	status (API *read)(struct block_io *, uint32_t media, uint64_t first,
	    uint64_t size, void *);
	status (API *write)(struct block_io *, uint32_t media, uint64_t first,
	    uint64_t size, const void *);
	status (API *flush)(struct block_io *);
};

struct graphics_mode {
	uint32_t version, w, h;
	uint32_t format;		/* 0: red is first, 1: blue is, 2: masks */
	uint32_t red, green, blue, reserved, stride;
};

struct graphics {
	status (API *query)(struct graphics *, uint32_t mode, uint64_t *size,
	    struct graphics_mode **);
	status (API *set)(struct graphics *, uint32_t mode);
	void *copy;
	struct {
		uint32_t count, now;
		struct graphics_mode *info;
		uint64_t size, at, bytes;
	} *mode;
};

#endif
