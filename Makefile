.PHONY: all depend copy format clean floppy hdd

MACH = micro960
ifeq ($(MACH), mac68k)
ARCH = m68k
CONFIG = MACPLUS
else
ARCH = i960
CONFIG = GENERIC
endif
ifeq ($(CONFIG), MACPLUS)
FLOPPY_IMAGE_SIZE = 800K
else
FLOPPY_IMAGE_SIZE = 1440K
endif
HDD_IMAGE_SIZE ?= 64M
TOP = $(shell pwd)
ROOT = $(TOP)/compile
OBJ = $(ROOT)/usr/obj

INHERIT = MACH=$(MACH) ARCH=$(ARCH) CONFIG=$(CONFIG) FLOPPY_IMAGE_SIZE=$(FLOPPY_IMAGE_SIZE) HDD_IMAGE_SIZE=$(HDD_IMAGE_SIZE) TOP=$(TOP) ROOT=$(ROOT) OBJ=$(OBJ)

all: world

world: compile
	cd $(OBJ) && $(INHERIT) $(MAKE) world

compile:
	$(INHERIT) $(MAKE) depend

depend:
	mkdir -p compile/lib
	mkdir -p compile/bin
	mkdir -p compile/sbin
	mkdir -p compile/usr/bin
	mkdir -p compile/usr/sbin
	mkdir -p compile/usr/games
	mkdir -p compile/usr/libexec
	./tools/config.pl sys/mach/$(MACH)/conf/$(CONFIG)
	$(INHERIT) ./tools/mkmake.sh all > compile/usr/obj/Makefile
	for i in kernel libc libm libterm libcurses libutil csu floppy hdd include; do \
		$(INHERIT) ./tools/mkmake.sh $$i > compile/usr/obj/Makefile.$$i ; \
	done
	cd compile/usr/obj && $(INHERIT) $(MAKE) include
	$(INHERIT) ./tools/mkmake.sh bin
	$(INHERIT) ./tools/mkmake.sh sbin
	$(INHERIT) ./tools/mkmake.sh usr.bin
	$(INHERIT) ./tools/mkmake.sh usr.sbin
	$(INHERIT) ./tools/mkmake.sh usr.games
	$(INHERIT) ./tools/mkmake.sh usr.libexec
	$(INHERIT) $(MAKE) copy

copy:
	rm -rf compile/etc
	cp -rf etc compile/etc
	rm -rf compile/usr/share
	cp -rf usr.share compile/usr/share

format:
	clang-format --verbose -i `find sys lib include bin usr.bin sbin usr.sbin usr.libexec -name "*.c" -or -name "*.h"`

floppy: world
	cd $(OBJ) && $(INHERIT) $(MAKE) floppy

hdd: world
	cd $(OBJ) && $(INHERIT) $(MAKE) hdd

clean:
	rm -rf compile
