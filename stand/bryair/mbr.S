/* SPDX-License-Identifier: 0BSD */
/*
 * The first 440 bytes of the disk, for BIOS. They find the freebsd-boot
 * partition in the disk's table (GPT), read it to 0x10000, and go there.
 * dl is the disk's number all the time.
 */
	.code16
	.globl	start

	.set	TABLE, 0x8000		/* for reading the partition table */
	.set	TO, 0x1000		/* a segment, so 0x10000 */
	.set	MOST, 0x380		/* sectors, which ends at 0x80000 */

start:
	xorw	%ax, %ax
	movw	%ax, %ds
	movw	%ax, %es
	movw	%ax, %ss
	movw	$0x7c00, %sp
	cld
	ljmp	$0, $1f
1:
	movb	$0x41, %ah		/* can the BIOS read big disks? */
	movw	$0x55aa, %bx
	int	$0x13
	movw	$no_big, %si
	jc	fail

	/* The table's first sector says where its entries are. */
	movl	$1, %eax
	movw	$TABLE >> 4, %bx
	call	read
	movw	$no_table, %si
	cmpl	$0x20494645, TABLE	/* "EFI " */
	jne	fail
	movl	TABLE + 72, %eax
	movl	TABLE + 84, %ebp	/* the size of an entry */
	movw	TABLE + 80, %cx		/* how many */

	/* si goes over the entries, and eax is the next sector to read. */
next_sector:
	movw	$TABLE >> 4, %bx
	call	read
	movw	$TABLE, %si
next_entry:
	pushw	%cx
	pushw	%si
	movw	$wanted, %di
	movw	$16, %cx
	repe	cmpsb
	popw	%si
	popw	%cx
	je	found
	addw	%bp, %si
	decw	%cx
	movw	$no_table, %di
	jz	fail_di
	cmpw	$TABLE + 512, %si
	jb	next_entry
	jmp	next_sector

found:
	movl	32(%si), %eax		/* the first sector, and the last */
	movl	40(%si), %ecx
	subl	%eax, %ecx
	incl	%ecx
	cmpl	$MOST, %ecx
	jbe	1f
	movw	$MOST, %cx
1:	movw	$TO, %bx
1:	call	read
	addw	$32, %bx
	loop	1b
	ljmp	$TO, $0

/* Read sector eax to bx:0, and add one to eax. */
read:
	pushal
	xorl	%ecx, %ecx
	pushl	%ecx			/* the packet: the sector's number, */
	pushl	%eax
	pushw	%bx			/* where to, */
	pushw	%cx
	pushw	$1			/* how many, and the packet's size */
	pushw	$16
	movw	%sp, %si
	movb	$0x42, %ah
	int	$0x13
	leaw	16(%si), %sp
	movw	$no_read, %si
	jc	fail
	popal
	incl	%eax
	ret

fail_di:
	movw	%di, %si
fail:
	lodsb
	testb	%al, %al
	jz	1f
	movb	$0x0e, %ah
	movw	$7, %bx
	int	$0x10
	jmp	fail
1:	hlt
	jmp	1b

no_big:		.asciz	"This disk can't be read by this BIOS"
no_table:	.asciz	"No bryairBSD on this disk"
no_read:	.asciz	"The disk can't be read"

/* 83bd6b9d-7f41-11dc-be0b-001560b84f0f */
wanted:	.byte	0x9d, 0x6b, 0xbd, 0x83, 0x41, 0x7f, 0xdc, 0x11
	.byte	0xbe, 0x0b, 0x00, 0x15, 0x60, 0xb8, 0x4f, 0x0f

	/* The rest of the sector has the old partition table in it. */
	.org	start + 440
