/* SPDX-License-Identifier: 0BSD */
/*
 * The beginning of boot.bin on BIOS, at 0x10000. The C code runs in protected
 * mode with 32 bits, where it sees the first 4 GB of memory as they are. The
 * BIOS only works in real mode with 16 bits, so bios() goes back there for each
 * of its functions. The stack is under 0x7c00 in both.
 */
	.set	CODE32, 0x08
	.set	DATA32, 0x10
	.set	CODE16, 0x18
	.set	DATA16, 0x20
	.set	CODE64, 0x28
	.set	SEGMENT, 0x1000

	.section .start, "ax"
	.globl	start, bios, enter
	.code16
start:
	cli
	cld
	movw	%cs, %ax
	movw	%ax, %ds
	xorw	%ax, %ax
	movw	%ax, %ss
	movl	$0x7c00, %esp
	movzbl	%dl, %edx
	movl	%edx, disk - start

	/* Without this, every other MB of memory isn't there on old ones. */
	movw	$0x2401, %ax
	int	$0x15
	inb	$0x92, %al
	orb	$2, %al
	andb	$0xfe, %al
	outb	%al, $0x92
	cli

	lgdtl	gdt_at - start
	movl	%cr0, %eax
	orb	$1, %al
	movl	%eax, %cr0
	ljmpl	$CODE32, $1f
	.code32
1:	call	data32
	movl	$bss_begin, %edi
	movl	$bss_end, %ecx
	subl	%edi, %ecx
	xorl	%eax, %eax
	rep	stosb
	pushl	disk
	call	bios_main

data32:
	movw	$DATA32, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %fs
	movw	%ax, %gs
	movw	%ax, %ss
	ret

/* void bios(int number, struct regs *): call one of its functions. */
bios:
	pushal
	pushfl
	movl	40(%esp), %eax
	movb	%al, number
	movl	44(%esp), %esi
	movl	$regs, %edi
	movl	$REGS / 4, %ecx
	rep	movsl
	movl	%esp, stack
	ljmpl	$CODE16, $(1f - start)
	.code16
1:	movw	$DATA16, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %fs
	movw	%ax, %gs
	movw	%ax, %ss
	movl	%cr0, %eax
	andb	$0xfe, %al
	movl	%eax, %cr0
	ljmpw	$SEGMENT, $(1f - start)
1:	xorw	%ax, %ax
	movw	%ax, %ss
	movw	%cs, %ax
	movw	%ax, %ds
	lidtl	idt_at - start
	movl	regs - start, %eax
	movl	regs - start + 4, %ebx
	movl	regs - start + 8, %ecx
	movl	regs - start + 12, %edx
	movl	regs - start + 16, %esi
	movl	regs - start + 20, %edi
	movw	regs - start + 26, %es
	movw	regs - start + 24, %ds
	sti
	.byte	0xcd			/* int */
number:	.byte	0
	cli
	pushw	%ds
	pushw	%cs
	popw	%ds
	movl	%eax, regs - start
	movl	%ebx, regs - start + 4
	movl	%ecx, regs - start + 8
	movl	%edx, regs - start + 12
	movl	%esi, regs - start + 16
	movl	%edi, regs - start + 20
	popw	regs - start + 24
	movw	%es, regs - start + 26
	pushfl
	popl	regs - start + 28
	lgdtl	gdt_at - start
	movl	%cr0, %eax
	orb	$1, %al
	movl	%eax, %cr0
	ljmpl	$CODE32, $1f
	.code32
1:	call	reload
	cld
	movl	$regs, %esi
	movl	44(%esp), %edi
	movl	$REGS / 4, %ecx
	rep	movsl
	popfl
	popal
	ret

/* As data32, and the stack is where it was: the BIOS may only have kept its
 * lower half. */
reload:
	popl	%ebx
	call	data32_again
	movl	stack, %esp
	jmpl	*%ebx
data32_again:
	popl	%ecx
	movw	$DATA32, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %fs
	movw	%ax, %gs
	movw	%ax, %ss
	jmpl	*%ecx

/* void enter(uint32_t tables, uint32_t entry, uint32_t entry_high,
 *     uint32_t list, uint32_t end): 64 bits, and the kernel. */
enter:
	cli
	movl	4(%esp), %eax
	movl	8(%esp), %esi
	movl	12(%esp), %edi
	movl	16(%esp), %ebx
	movl	20(%esp), %ebp
	movl	%eax, %cr3
	movl	%cr4, %eax
	orl	$0x20, %eax		/* PAE */
	movl	%eax, %cr4
	movl	$0xc0000080, %ecx	/* EFER: allow 64 bits */
	rdmsr
	orl	$0x100, %eax
	wrmsr
	movl	%cr0, %eax
	orl	$0x80000001, %eax	/* paging */
	movl	%eax, %cr0
	ljmpl	$CODE64, $1f
	.code64
1:	movl	$0x7c00 - 64, %esp
	shlq	$32, %rdi
	movl	%esi, %esi
	orq	%rsi, %rdi
	movl	$0, (%rsp)
	movl	%ebx, 4(%rsp)
	movl	%ebp, 8(%rsp)
	jmpq	*%rdi

	.p2align 3
gdt:	.quad	0
	.quad	0x00cf9a000000ffff	/* 32-bit code */
	.quad	0x00cf92000000ffff	/* data */
	.quad	0x00009a010000ffff	/* 16-bit code at 0x10000 */
	.quad	0x000092000000ffff	/* data for that */
	.quad	0x00209a0000000000	/* 64-bit code */
gdt_at:	.word	. - gdt - 1
	.long	gdt
idt_at:	.word	0x3ff
	.long	0
	.p2align 2
disk:	.long	0
stack:	.long	0
	.set	REGS, 32
regs:	.space	REGS
