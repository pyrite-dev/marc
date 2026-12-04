.PHONY: all depend format clean floppy hdd

MACH = micro960
ARCH = i960
ifeq ($(MACH), mac68k)
CONFIG = MACPLUS
else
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
	cd $(OBJ) && $(INHERIT) $(MAKE)

compile:
	$(INHERIT) $(MAKE) depend

depend:
	mkdir -p compile/lib
	mkdir -p compile/bin
	./tools/config.pl sys/mach/$(MACH)/conf/$(CONFIG)
	$(INHERIT) ./tools/mkmake.sh all > compile/usr/obj/Makefile
	$(INHERIT) ./tools/mkmake.sh kernel > compile/usr/obj/Makefile.kernel
	$(INHERIT) ./tools/mkmake.sh libc > compile/usr/obj/Makefile.libc
	$(INHERIT) ./tools/mkmake.sh csu > compile/usr/obj/Makefile.csu
	$(INHERIT) ./tools/mkmake.sh floppy > compile/usr/obj/Makefile.floppy
	$(INHERIT) ./tools/mkmake.sh hdd > compile/usr/obj/Makefile.hdd
	$(INHERIT) ./tools/mkmake.sh include > compile/usr/obj/Makefile.include
	cd compile/usr/obj && $(INHERIT) $(MAKE) include
	$(INHERIT) ./tools/mkmake.sh bin

format:
	clang-format --verbose -i `find sys lib include bin -name "*.c" -or -name "*.h"`

floppy: world
	cd $(OBJ) && $(INHERIT) $(MAKE) -f Makefile.floppy

hdd: world
	cd $(OBJ) && $(INHERIT) $(MAKE) -f Makefile.hdd

clean:
	rm -rf compile
