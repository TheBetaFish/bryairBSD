/* SPDX-License-Identifier: 0BSD */
/*
 * The last step on UEFI. It's copied to a page under 4 GB, as only that is seen
 * the same way with the new page tables.
 * rdi: where the kernel begins, rsi: the page tables, edx: the list for it,
 * ecx: where that ends, r8: a stack
 */
	.section .rodata
	.globl	jump_code, jump_end
	.p2align 4
jump_code:
	cli
	cld
	movq	%r8, %rsp
	/* Pages that all page tables share would stay. This forgets them. */
	movq	%cr4, %rax
	andq	$~0x80, %rax
	movq	%rax, %cr4
	movq	%rsi, %cr3
	/* The first of these would be where to return to. */
	movl	$0, (%rsp)
	movl	%edx, 4(%rsp)
	movl	%ecx, 8(%rsp)
	jmpq	*%rdi
jump_end:
