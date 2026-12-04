#!/bin/sh
MATCH='-name "*.c" -or -name "*.s" -or -name "*.S"'

if [ "$1" = "all" ]; then
	echo ".PHONY: world kernel libc csu floppy hdd bin include clean"
	echo ""
	echo "world: kernel libc csu bin"
	echo ""
	echo "kernel: libc csu"
	echo "	\$(MAKE) -f Makefile.kernel"
	echo ""
	echo "libc:"
	echo "	\$(MAKE) -f Makefile.libc"
	echo ""
	echo "csu:"
	echo "	\$(MAKE) -f Makefile.csu"
	echo ""
	echo "floppy: world"
	echo "	\$(MAKE) -f Makefile.floppy"
	echo ""
	echo "hdd: world"
	echo "	\$(MAKE) -f Makefile.hdd"
	echo ""
	echo "bin:"
	echo "	for i in Makefile.bin.*; do \\"
	echo "		\$(MAKE) -f \$\$i ; \\"
	echo "	done"
	echo ""
	echo "include:"
	echo "	\$(MAKE) -f Makefile.include"
	echo ""
	echo "clean:"
	echo "	\$(MAKE) -f Makefile.kernel clean"
	echo "	\$(MAKE) -f Makefile.libc clean"
	echo "	\$(MAKE) -f Makefile.csu clean"
	echo "	\$(MAKE) -f Makefile.floppy clean"
	echo "	\$(MAKE) -f Makefile.hdd clean"
	echo "	\$(MAKE) -f Makefile.bin clean"
	echo "	\$(MAKE) -f Makefile.include clean"
elif [ "$1" = "kernel" ]; then
	mkdir -p compile/usr/obj/sys
	./tools/prelude.sh sys "\$(KERNEL)"
	(
		eval find \
			sys/mach/$MACH/$MACH \
			sys/arch/$ARCH/$ARCH \
			sys/common \
			-maxdepth 1 $MATCH
		ls -d lib/csu/arch/$ARCH/crt0.*
		ls -d compile/usr/obj/sys/*.c
	) | ./tools/makedep.sh sys
	cat compile/usr/obj/files.kernel
	echo "OBJS += \$(ROOT)/lib/libc.a"
	echo ""
	cat sys/mach/$MACH/Makefile.in
	cat sys/Makefile.in
elif [ "$1" = "libc" ]; then
	mkdir -p compile/usr/obj/lib/libc
	./tools/prelude.sh lib/libc "\$(ROOT)/lib/libc.a"
	(
		LIBC="`ls -d lib/libc/* | grep -v Makefile | grep -v arch`"

		eval find \
			$LIBC \
			lib/libc/arch/$ARCH \
			$MATCH
	) | ./tools/makedep.sh lib/libc
	cat lib/libc/Makefile.in
elif [ "$1" = "csu" ]; then
	mkdir -p compile/usr/obj/lib/csu
	./tools/prelude.sh lib/csu "\$(ROOT)/lib/crt0.o"
	(
		ls -d lib/csu/arch/$ARCH/crt0.*
	) | ./tools/makedep.sh lib/csu
	cat lib/csu/Makefile.in
elif [ "$1" = "floppy" ]; then
	mkdir -p compile/usr/obj/floppy
	if [ "$MACH" = "mac68k" ]; then
		./tools/prelude.sh external/macboot "\$(FLOPPY)"
		(
			eval find \
				external/macboot \
				-maxdepth 1 -name "*.s"
		) | ./tools/makedep.sh floppy
		echo "floppy/boot_block.bin: \$(OBJS)"
		echo "	\$(LD) -T \$(TOP)/external/macboot/boot_block.ld -o \$@ \$<"
		echo ""
		echo "\$(FLOPPY): floppy/boot_block.bin \$(KERNEL) \$(ROOT)/bin/sh"
		echo "	-rm floppy/fs.img"
		echo "	mkdir -p floppy/fs"
		echo "	mkdir -p floppy/fs/usr"
		echo "	mkdir -p floppy/fs/bin"
		echo "	cp \$(ROOT)/bin/sh floppy/fs/bin/sh"
		echo "	cp \$(KERNEL) floppy/fs/kernel"
		echo "	touch floppy/fs/cmdline"
		echo "	mke2fs -t ext2 -d floppy/fs floppy/fs.img \$(FLOPPY_IMAGE_SIZE)"
		echo "	head -c 1024 \$< > \$@"
		echo "	tail -c +1025 floppy/fs.img >> \$@"
	else
		echo "all:"
		echo "	:"
		echo ""
		echo "clean:"
		echo "	:"
	fi
elif [ "$1" = "hdd" ]; then
	mkdir -p compile/usr/obj/hdd
	if [ "$MACH" = "mac68k" ]; then
		./tools/prelude.sh external/macboot "\$(HDD)"
		(
			eval find \
				external/macboot \
				-maxdepth 1 -name "*.s"
		) | ./tools/makedep.sh hdd
		echo "hdd/boot_block.bin: \$(OBJS)"
		echo "	\$(LD) -T \$(TOP)/external/macboot/boot_block.ld -o \$@ \$<"
		echo ""
		echo "\$(HDD): hdd/boot_block.bin \$(KERNEL) \$(ROOT)/bin/sh"
		echo "	mkdir -p hdd/fs"
		echo "	mkdir -p hdd/fs/usr"
		echo "	mkdir -p hdd/fs/bin"
		echo "	cp \$(ROOT)/bin/sh hdd/fs/bin/sh"
		echo "	cp \$(KERNEL) hdd/fs/kernel"
		echo "	touch hdd/fs/cmdline"
		echo "	\$(TOP)/tools/mkhdd.sh \$(HDD) \$(HDD_IMAGE_SIZE) \\"
		echo "		\$(TOP)/tools/mac_disk_header.bin hdd/boot_block.bin hdd/fs"
	elif [ "$MACH" = "micro960" ]; then
		echo "include \$(OBJ)/Makefile.config"
		echo ""
		echo ".PHONY: all \$(HDD) clean"
		echo ""
		echo "all: \$(HDD)"
		echo ""
		echo "\$(HDD):"
		echo "	\$(TOP)/tools/mkfs.sh" 
		echo "	mke2fs -F -t ext2 -d fs \$(HDD) \$(HDD_IMAGE_SIZE)"
		echo "	rm -rf fs"
		echo ""
		echo "clean:"
		echo "	rm -f \$(HDD)"
	else
		echo "all:"
		echo "	:"
		echo ""
		echo "clean:"
		echo "	:"
	fi
elif [ "$1" = "include" ]; then
	echo ".PHONY: all include clean"
	echo ""
	echo "all: include"
	echo ""
	echo "include:"
	echo "	rm -rf \$(ROOT)/usr/include"
	echo "	mkdir -p \$(ROOT)/usr/include"
	echo "	cp -rf \$(TOP)/sys/arch/\$(ARCH)/include/* \$(ROOT)/usr/include/"
	echo "	cp -rf \$(TOP)/sys/mach/\$(MACH)/include/* \$(ROOT)/usr/include/"
	echo "	cp -rf \$(TOP)/sys/include/* \$(ROOT)/usr/include/"
	echo "	cp -rf \$(TOP)/include/* \$(ROOT)/usr/include/"
	echo "	find \$(ROOT)/usr/include -name dummy | xargs rm -f"
	echo ""
	echo "clean:"
	echo "	rm -rf \$(TOP)/compile/usr/include"
elif [ "$1" = "bin" ]; then
	for i in $1/*; do
		mkdir -p compile/usr/obj/$i
		(
			./tools/prelude.sh $i "\$(ROOT)/$i"
			cat $i/files | ./tools/makedep.sh $i
			if [ -f $i/Makefile.in ]; then
				cat $i/Makefile.in
			fi
		) > compile/usr/obj/Makefile.`echo $i | sed s%/%.%`
	done
fi
