.PHONY: all depend copy format clean mrproper floppy hdd cdrom

MACH = micro960
ifeq ($(MACH), mac68k)
ARCH = m68k
CONFIG = GENERIC
else ifeq ($(MACH), i386)
ARCH = i386
CONFIG = GENERIC
else
ARCH = i960
CONFIG = GENERIC
endif
ifeq ($(MACH), mac68k)
FLOPPY_IMAGE_SIZE = 800K
else
FLOPPY_IMAGE_SIZE = 1440K
endif
HDD_IMAGE_SIZE ?= 64M
TOP = $(shell pwd)
ROOT = $(TOP)/compile
OBJ = $(ROOT)/usr/obj

INHERIT = MACH=$(MACH) ARCH=$(ARCH) CONFIG=$(CONFIG) FLOPPY_IMAGE_SIZE=$(FLOPPY_IMAGE_SIZE) HDD_IMAGE_SIZE=$(HDD_IMAGE_SIZE) TOP=$(TOP) ROOT=$(ROOT) OBJ=$(OBJ)

-include $(OBJ)/Makefile.config

all: world

world: compile
	cd $(OBJ) && $(INHERIT) $(MAKE) world

compile:
	$(INHERIT) $(MAKE) depend

depend:
	mkdir -p $(ROOT)/etc
	mkdir -p $(ROOT)/lib
	mkdir -p $(ROOT)/bin
	mkdir -p $(ROOT)/sbin
	mkdir -p $(ROOT)/usr/bin
	mkdir -p $(ROOT)/usr/sbin
	mkdir -p $(ROOT)/usr/games
	mkdir -p $(ROOT)/usr/libexec
	for i in 1 2 3 4 5 6 7 8; do \
		mkdir -p $(ROOT)/usr/share/man/man$$i ; \
	done
	mkdir -p $(ROOT)/var/run
	mkdir -p $(ROOT)/var/log
	mkdir -p $(ROOT)/var/mail
	mkdir -p $(ROOT)/var/spool/dma
	mkdir -p $(ROOT)/var/www
	mkdir -p $(ROOT)/tmp
	chmod 1777 $(ROOT)/var/mail
	chmod 700 $(ROOT)/var/spool/dma
	chmod 1777 $(ROOT)/tmp
	./tools/config.pl sys/mach/$(MACH)/conf/$(CONFIG)
	$(INHERIT) ./tools/mkmake.sh all > $(OBJ)/Makefile
	for i in kernel libc libm libterm libcurses libutil libtelnet libz libzstd libarchive libcrypto libssl libxbps csu floppy hdd cdrom include pcc; do \
		$(INHERIT) ./tools/mkmake.sh $$i > $(OBJ)/Makefile.$$i ; \
	done
	$(INHERIT) ./tools/mkmake.sh bin
	$(INHERIT) ./tools/mkmake.sh sbin
	$(INHERIT) ./tools/mkmake.sh usr.bin
	$(INHERIT) ./tools/mkmake.sh usr.sbin
	$(INHERIT) ./tools/mkmake.sh usr.games
	$(INHERIT) ./tools/mkmake.sh usr.libexec
	$(INHERIT) $(MAKE) copy
	echo "# build-time config follows" >> $(OBJ)/Makefile.config
	echo $(INHERIT) | tr ' ' '\n' >> $(OBJ)/Makefile.config

copy:
	cp -rf etc/* $(ROOT)/etc/
	cp -rf usr.share/* $(ROOT)/usr/share/
	cp lib/linker.ld $(ROOT)/lib/
	if [ "x$(RELOC)" = "x-r" ]; then cp lib/linker.reloc.ld $(ROOT)/lib/linker.ld ; fi

format:
	clang-format --verbose -i `find sys lib include bin usr.bin sbin usr.sbin usr.libexec -name "*.c" -or -name "*.h"`

floppy hdd cdrom: world
	cd $(OBJ) && $(INHERIT) $(MAKE) $@

clean:
	cd $(OBJ) && $(INHERIT) $(MAKE) clean

mrproper:
	rm -rf compile
