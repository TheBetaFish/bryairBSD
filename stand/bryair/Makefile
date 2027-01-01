# SPDX-License-Identifier: 0BSD
#
# bryairBSD's boot loader. It's for GNU and BSD make, with clang and lld:
#   make			boot.efi, boot.mbr and boot.bin
#   make art BDE=folder		art.bin and bryair.art again, with the desktop's source
#
# boot.efi is a program for UEFI. With older firmware (BIOS), boot.mbr is the
# start of the disk, and it reads boot.bin from the freebsd-boot partition.

BIN	?= /usr/bin/
O	?= .
BDE	?= ../../../BDE
HOSTCC	?= cc

CLANG	= $(BIN)clang
FLAGS	= -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-stack-protector \
	  -fshort-wchar -mno-mmx -mno-sse -fno-builtin-memcpy \
	  -fno-builtin-memset -fno-builtin-memmove
EFI	= --target=x86_64-unknown-windows -mno-red-zone
BIOS	= --target=i686-unknown-none-elf -march=i686 -fno-pic \
	  -fno-asynchronous-unwind-tables

# The desktop's source, which draws the art
DESKTOP	= desk shell ui look wall space settings gfx font letters png jpeg keys \
	  layouts terminal files editor paint small config calculator monitor \
	  mines link clients serve surfaces keymap accounts place disks screens \
	  pick session gate install programs net key sound status driver gpu kms \
	  console wayland script

HDRS	= boot.h disk.h efi.h
SRCS	= lib.c ufs.c disk.c config.c kernel.c draw.c main.c

all: $(O)/boot.efi $(O)/boot.mbr $(O)/boot.bin

$(O)/boot.efi: $(SRCS) efi.c jump.S art.S art.bin $(HDRS) Makefile
	mkdir -p $(O)/efi.o
	for f in $(SRCS) efi.c jump.S art.S; do \
	    $(CLANG) $(EFI) $(FLAGS) -c -o $(O)/efi.o/$$f.o $$f || exit 1; done
	$(BIN)lld-link /subsystem:efi_application /entry:efi_main /nodefaultlib \
	    /Brepro /out:$@ $(O)/efi.o/*.o

$(O)/boot.bin: $(SRCS) bios.c start.S art.S art.bin bios.ld $(HDRS) Makefile
	mkdir -p $(O)/bios.o
	for f in $(SRCS) bios.c start.S art.S; do \
	    $(CLANG) $(BIOS) $(FLAGS) -c -o $(O)/bios.o/$$f.o $$f || exit 1; done
	$(BIN)ld.lld -m elf_i386 -T bios.ld --oformat binary -o $@ \
	    $(O)/bios.o/*.o

$(O)/boot.mbr: mbr.S Makefile
	mkdir -p $(O)
	$(CLANG) $(BIOS) -c -o $(O)/mbr.o mbr.S
	$(BIN)ld.lld -m elf_i386 --image-base=0 -Ttext 0x7c00 -e start \
	    --oformat binary -o $@ $(O)/mbr.o

art:
	mkdir -p $(O)
	$(HOSTCC) -std=c11 -O2 -D_GNU_SOURCE -Dmain=desktop_main \
	    -DLOGO='"$(BDE)/data/logo.png"' -DICONS='"$(BDE)/data/icons.png"' \
	    -DPREFIX='"/usr"' -c -o $(O)/desktop.o $(BDE)/src/main.c
	$(HOSTCC) -std=c11 -O2 -D_GNU_SOURCE -DPREFIX='"/usr"' -I$(BDE)/src \
	    -o $(O)/mkart mkart.c $(O)/desktop.o $(DESKTOP:%=$(BDE)/src/%.c) \
	    -lm -lpthread
	$(O)/mkart $(BDE)

clean:
	rm -rf $(O)/efi.o $(O)/bios.o $(O)/mbr.o $(O)/boot.efi $(O)/boot.mbr \
	    $(O)/boot.bin $(O)/mkart

.PHONY: all art clean
