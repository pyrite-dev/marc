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
	echo "bin: libc csu"
	echo "	for i in Makefile.bin.*; do \\"
	echo "		\$(MAKE) -f \$\$i || exit 1 ; \\"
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
	./tools/prelude.sh sys/mach/$MACH/floppy "\$(FLOPPY)"
	echo ".PHONY: \$(FLOPPY)"
	if [ -f sys/mach/$MACH/floppy/files ]; then
		cat sys/mach/$MACH/floppy/files | ./tools/makedep.sh floppy
	fi
	if [ -f sys/mach/$MACH/floppy/Makefile.in ]; then
		cat sys/mach/$MACH/floppy/Makefile.in
	fi
elif [ "$1" = "hdd" ]; then
	mkdir -p compile/usr/obj/hdd
	./tools/prelude.sh sys/mach/$MACH/hdd "\$(HDD)"
	echo ".PHONY: \$(HDD)"
	if [ -f sys/mach/$MACH/hdd/files ]; then
		cat sys/mach/$MACH/hdd/files | ./tools/makedep.sh hdd
	fi
	if [ -f sys/mach/$MACH/hdd/Makefile.in ]; then
		cat sys/mach/$MACH/hdd/Makefile.in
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
			(
				if [ -f $i/files ]; then
					cat $i/files
				else
					eval find \
						$i \
						$MATCH
				fi
			) | ./tools/makedep.sh $i
			echo "\$(ROOT)/$i: \$(OBJS) \$(ROOT)/lib/libc.a \$(ROOT)/lib/crt0.o"
			echo "	\$(CLINK)"
			if [ -f $i/Makefile.in ]; then
				cat $i/Makefile.in
			fi
		) > compile/usr/obj/Makefile.`echo $i | sed s%/%.%`
	done
fi
