/* SPDX-License-Identifier: 0BSD */
	.section .rodata
	.globl	art
	.p2align 4
art:
	.incbin	"art.bin"

/* The number of the partition with this loader's system, as text. The installer
 * writes it here, in the copy that it puts on a disk. */
	.globl	root_mark
root_mark:
	.asciz	"bryairBSD root=------------------------------------"
