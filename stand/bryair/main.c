/* SPDX-License-Identifier: 0BSD */
/* What happens: the logo, the settings, a menu for who presses a key, and the
 * kernel. */
#include "boot.h"

enum { ITEMS = 16 };
/* In the order of mkart.c's icons */
enum what { START, MESSAGES, REPAIR, OLD, SETUP, RESTART, OFF, OTHER };

static const char *const labels[] = {
	[START] = "Start bryairBSD",
	[MESSAGES] = "Start and show messages",
	[REPAIR] = "Start for repairs",
	[OLD] = "Start the previous system",
	[SETUP] = "Firmware settings",
	[RESTART] = "Restart",
	[OFF] = "Turn off",
};

static char kernel[128];

static _Noreturn void
problem(const char *what, const char *more)
{
	draw_problem(what, more);
	while (fw_key() != KEY_NONE)
		;
	while (fw_key() == KEY_NONE)
		;
	fw_restart();
}

/* ---- Updates ---- */

/* update(8) leaves a word and a digit in this file: "ready" for an update that's to be put
 * in its place, "trying" for one that still has to show that it works, and "undo".
 * The digit counts how often that was tried. bryair-apply does the work, in place
 * of init. */
#define STEP "/var/db/update/step"
enum { TRIES = 3 };
static char step[16];

static bool
step_is(const char *word)
{
	return begins(step, word) && step[strlen(word)] == ' ';
}

static void
step_begin(const char *word)
{
	memset(step, ' ', 8);
	memcpy(step, word, strlen(word));
	step[8] = '0';
}

static void
step_read(void)
{
	if (!fs_text(STEP, step, sizeof(step)) || strlen(step) < 10)
		step[0] = '\0';
}

static void
old_kernel(void)
{
	struct file f;

	if (!fs_open("/boot/kernel.old/kernel", &f))
		return;
	copy_text(kernel, sizeof(kernel), "/boot/kernel.old/kernel");
	set("module_path", "/boot/kernel.old;/boot/modules");
}

/* Before the kernel starts */
static void
step_take(void)
{
	bool apply;

	/* It started three times, and nobody ever got to log in. */
	if (step_is("trying") && step[8] >= '0' + TRIES)
		step_begin("undo");
	apply = step_is("ready") || step_is("undo");
	if ((!apply && !step_is("trying")) || step[8] < '0' || step[8] >= '0' +
	    TRIES)
		return;
	step[8]++;
	/* When it can't be counted, it could go on like this forever. */
	if (!fs_overwrite(STEP, step, 9) || !apply)
		return;
	draw_note(step_is("undo") ? "Going back to the version before" :
	    "Finishing the update");
	if (step_is("undo"))
		old_kernel();
	set("init_path", "/sbin/bryair-apply:/sbin/init");
	unset("boot_single");
}

static void
menu(void)
{
	static char start[4][64];
	const char *names[ITEMS], *other;
	int what[ITEMS], icons[ITEMS];
	int n = 0, chosen = 0, key, i;
	struct file f;

	for (i = START; i <= OFF; i++) {
		if ((i == OLD && !fs_open("/boot/kernel.old/kernel", &f)) ||
		    (i == SETUP && !fw_has_setup()))
			continue;
		what[n] = icons[n] = i;
		names[n++] = labels[i];
		for (key = 0; i == OLD - 1 && key < 4 && (other = fw_other(
		    key)) != NULL; key++) {
			copy_text(start[key], sizeof(start[key]),
			    strcmp(other, "bryairBSD") == 0 ? "Start the other " :
			    "Start ");
			add_text(start[key], sizeof(start[key]), other);
			what[n] = OTHER + key;
			icons[n] = OTHER;
			names[n++] = start[key];
		}
	}
	for (;;) {
		draw_menu(names, icons, n, chosen);
		while ((key = fw_key()) == KEY_NONE)
			;
		if (key == KEY_UP)
			chosen = (chosen + n - 1) % n;
		else if (key == KEY_DOWN)
			chosen = (chosen + 1) % n;
		else if (key == KEY_ESC)
			break;
		else if (key == KEY_ENTER) {
			if (what[chosen] >= OTHER)
				fw_start_other(what[chosen] - OTHER);
			switch (what[chosen]) {
			case START:
				break;
			case MESSAGES:
				unset("boot_mute");
				break;
			case REPAIR:
				unset("boot_mute");
				set("boot_single", "YES");
				break;
			case OLD:
				old_kernel();
				if (step_is("trying") || step_is("good"))
					step_begin("undo");
				break;
			case SETUP:
				fw_setup();
			case RESTART:
				fw_restart();
			case OFF:
				fw_off();
			}
			break;
		}
	}
	draw_plain();
}

/* Is it the one that the installer made for this loader? It's in art.S, and as it's
 * written, the first three numbers in it have their last byte first. */
static bool
is_mine(int part)
{
	static const uint8_t order[16] = { 3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12,
	    13, 14, 15 };
	extern const char root_mark[];
	const char *p = root_mark + 15, *hex = "0123456789abcdef";
	const uint8_t *id = fw_part_id(part);
	int i;

	for (i = 0; i < 16 && id != NULL; i++) {
		p += i == 4 || i == 6 || i == 8 || i == 10;
		if (*p++ != hex[id[order[i]] >> 4] || *p++ != hex[id[order[i]] &
		    15])
			return false;
	}
	return id != NULL;
}

/* The partition that has a system on it: this loader's own, or else the first */
static bool
find_system(void)
{
	struct file f;
	int i, n = fw_parts(), turn;

	for (turn = 0; turn < 2; turn++)
		for (i = 0; i < n; i++)
			if ((turn == 1 || is_mine(i)) && fs_mount(i) &&
			    fs_open("/boot", &f) && fs_open("/sbin/init", &f))
				return true;
	return false;
}

void
boot(void)
{
	const char *problems, *name;
	bool wanted = false;	/* a key was pressed: show the menu */
	uint32_t began, wait;

	if (!find_system())
		problem("There is no bryairBSD on this disk.", "");
	/* Files that the kernel asks its loader for: some chance to begin
	 * with, and the computer's own number */
	set("entropy_cache_load", "YES");
	set("entropy_cache_name", "/boot/entropy");
	set("entropy_cache_type", "boot_entropy_cache");
	set("hostuuid_load", "YES");
	set("hostuuid_name", "/etc/hostid");
	set("hostuuid_type", "hostuuid");
	set("module_path", "/boot/kernel;/boot/modules");
	config_read();
	draw_start();

	name = get("kernel");
	copy_text(kernel, sizeof(kernel), "/boot/");
	add_text(kernel, sizeof(kernel), name != NULL ? name : "kernel");
	add_text(kernel, sizeof(kernel), "/kernel");

	name = get("autoboot_delay");
	wait = (name != NULL ? number(name) : 2) * 1000;
	draw_hint("Press a key for more choices");
	for (began = fw_ms(); fw_ms() - began < wait && !wanted;)
		if (fw_key() != KEY_NONE)
			wanted = true;
	step_read();
	if (wanted)
		menu();
	draw_hint("");
	step_take();
	draw_progress(0);
	problems = kernel_load(kernel, draw_progress);
	if (problems != NULL && step_is("trying")) {
		/* That's what the update did. */
		step_begin("undo");
		if (fs_overwrite(STEP, step, 9))
			fw_restart();
	}
	if (problems != NULL)
		problem(problems, kernel);
	kernel_start(kernel);
}
