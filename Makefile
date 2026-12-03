.PHONY: all depend format clean floppy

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
TOP = .

INHERIT = MACH=$(MACH) ARCH=$(ARCH) CONFIG=$(CONFIG) FLOPPY_IMAGE_SIZE=$(FLOPPY_IMAGE_SIZE) TOP=../.. ROOT=../../compile

all: world

world: compile
	cd compile/obj && $(INHERIT) $(MAKE)

compile:
	$(INHERIT) $(MAKE) depend

depend:
	mkdir -p compile/usr
	mkdir -p compile/obj/sys
	mkdir -p compile/obj/lib/libc
	mkdir -p compile/obj/lib/csu
	mkdir -p compile/obj/floppy
	mkdir -p compile/lib
	./tools/config.pl sys/mach/$(MACH)/conf/$(CONFIG)
	$(INHERIT) ./tools/mkmake.sh all > compile/obj/Makefile
	$(INHERIT) ./tools/mkmake.sh kernel > compile/obj/Makefile.kernel
	$(INHERIT) ./tools/mkmake.sh libc > compile/obj/Makefile.libc
	$(INHERIT) ./tools/mkmake.sh csu > compile/obj/Makefile.csu
	$(INHERIT) ./tools/mkmake.sh floppy > compile/obj/Makefile.floppy
	$(INHERIT) ./tools/mkmake.sh include > compile/obj/Makefile.include
	cd compile/obj && $(INHERIT) $(MAKE) include

format:
	clang-format --verbose -i `find sys lib include -name "*.c" -or -name "*.h"`

floppy: world
	cd compile && $(INHERIT) $(MAKE) -f Makefile.floppy

clean:
	rm -rf compile
