/* SPDX-License-Identifier: 0BSD */
/* What happens: the logo, the settings, a menu for who presses a key, and the
 * kernel. */
#include "boot.h"

enum { ITEMS = 16 };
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

static void
menu(void)
{
	static char start[4][64];
	const char *names[ITEMS], *other;
	int what[ITEMS];
	int n = 0, chosen = 0, key, i;
	struct file f;

	for (i = START; i <= OFF; i++) {
		if ((i == OLD && !fs_open("/boot/kernel.old/kernel", &f)) ||
		    (i == SETUP && !fw_has_setup()))
			continue;
		what[n] = i;
		names[n++] = labels[i];
		for (key = 0; i == OLD - 1 && key < 4 && (other = fw_other(
		    key)) != NULL; key++) {
			copy_text(start[key], sizeof(start[key]), "Start ");
			add_text(start[key], sizeof(start[key]), other);
			what[n] = OTHER + key;
			names[n++] = start[key];
		}
	}
	for (;;) {
		draw_menu(names, n, chosen);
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
				copy_text(kernel, sizeof(kernel),
				    "/boot/kernel.old/kernel");
				set("module_path",
				    "/boot/kernel.old;/boot/modules");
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

/* The partition that has a system on it */
static bool
find_system(void)
{
	struct file f;
	int i, n = fw_parts();

	for (i = 0; i < n; i++)
		if (fs_mount(i) && fs_open("/boot", &f) && fs_open("/sbin/init",
		    &f))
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
	if (wanted)
		menu();
	draw_hint("");
	draw_progress(0);
	problems = kernel_load(kernel, draw_progress);
	if (problems != NULL)
		problem(problems, kernel);
	kernel_start(kernel);
}
