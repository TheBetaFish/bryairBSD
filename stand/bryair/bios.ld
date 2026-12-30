/* SPDX-License-Identifier: 0BSD */
/* boot.bin is read to 0x10000, and there is room until 0x80000. What begins as
 * zeros is above 1 MB. */
ENTRY(start)
SECTIONS
{
	. = 0x10000;
	.text : { *(.start) *(.text*) }
	.rodata : { *(.rodata*) }
	.data : { *(.data*) }
	ASSERT(. <= 0x80000, "The loader is too big")
	/DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) }
	.bss 0x100000 (NOLOAD) : {
		bss_begin = .;
		*(.bss*) *(COMMON)
		bss_end = .;
	}
	ASSERT(bss_end <= 0x200000, "It needs too much memory")
}
