#!/bin/sh
MATCH='-name "*.c" -or -name "*.s" -or -name "*.S" -or -name "*.y" -or -name "*.l"'
OBJDIR="${OBJ:-compile/usr/obj}"
ROOTDIR="${ROOT:-compile}"

if grep -q "^PCCSTAGE" "$OBJDIR/Makefile.config" 2>/dev/null; then
	PCCSTAGE=1
	export PCCSTAGE
fi

SHARED=1
if grep -q "^NOSHARED" "$OBJDIR/Makefile.config" 2>/dev/null; then
	SHARED=0
fi
export SHARED

if [ "$1" = "all" ]; then
	PROGS="bin sbin usr.bin usr.sbin usr.games usr.libexec"
	LIBS="libc libm libterm libutil libtelnet libz libzstd libarchive libcrypto libssl libxbps csu"

	echo ".PHONY: world clean"
	echo ".PHONY: kernel"
	echo ".PHONY: $LIBS"
	echo ".PHONY: floppy hdd cdrom"
	echo ".PHONY: $PROGS include clean"
	echo ""
	if [ "$PCCSTAGE" = "1" ]; then
		echo ".PHONY: pccstage"
		echo ""
		echo "world: pccstage kernel $LIBS $PROGS"
		echo "kernel $LIBS $PROGS: pccstage"
		echo ""
		echo "pccstage:"
		echo "	\$(MAKE) -f Makefile.pcc"
		echo ""
	else
		echo "world: kernel $LIBS $PROGS"
		echo ""
	fi
	echo "kernel: libc csu include"
	echo "	\$(MAKE) -f Makefile.kernel"
	echo ""
	echo "$LIBS: include"
	echo "	\$(MAKE) -f Makefile.\$@"
	echo ""
	if [ "$SHARED" = "1" ]; then
		echo "libm libterm libutil libtelnet libz libzstd: libc"
		echo "libcurses: libterm libc"
		echo "libarchive: libz libzstd libc"
		echo "libcrypto: libc"
		echo "libssl: libcrypto libc"
		echo "libxbps: libarchive libz libssl libcrypto libc"
		echo ""
	else
		echo "libarchive: libz libzstd"
		echo "libcrypto:"
		echo "libssl: libcrypto"
		echo "libxbps: libarchive libz libssl libcrypto"
		echo ""
	fi
	echo "floppy: world"
	echo "	\$(MAKE) -f Makefile.floppy"
	echo ""
	echo "hdd: world"
	echo "	\$(MAKE) -f Makefile.hdd"
	echo ""
	echo "cdrom: world"
	echo "	\$(MAKE) -f Makefile.cdrom"
	echo ""
	echo "$PROGS: $LIBS include"
	echo "	for i in Makefile.\$@.*; do \\"
	echo "		\$(MAKE) -f \$\$i || exit 1 ; \\"
	echo "	done"
	echo ""
	echo "include:"
	echo "	\$(MAKE) -f Makefile.include"
	echo ""
	echo "clean:"
	echo "	\$(MAKE) -f Makefile.kernel clean"
	for i in $LIBS; do
	echo "	\$(MAKE) -f Makefile.$i clean"
	done
	echo "	\$(MAKE) -f Makefile.floppy clean"
	echo "	\$(MAKE) -f Makefile.hdd clean"
	echo "	\$(MAKE) -f Makefile.cdrom clean"
	if [ "$PCCSTAGE" = "1" ]; then
		echo "	\$(MAKE) -f Makefile.pcc clean"
	fi
	for i in $PROGS; do
	echo "	for i in Makefile.$i.*; do \\"
	echo "		\$(MAKE) -f \$\$i clean || exit 1 ; \\"
	echo "	done"
	done
	echo "	\$(MAKE) -f Makefile.include clean"
elif [ "$1" = "kernel" ]; then
	mkdir -p "$OBJDIR/sys"
	./tools/prelude.sh sys "\$(KERNEL)" sys/mach/$MACH
	(
		eval find \
			sys/mach/$MACH/$MACH \
			sys/arch/$ARCH/$ARCH \
			sys/common \
			sys/net \
			sys/netinet \
			-maxdepth 1 $MATCH
		ls -d lib/csu/arch/$ARCH/crt0.*
		ls -d "$OBJDIR"/sys/*.c
	) | ./tools/makedep.sh sys
	cat "$OBJDIR/files.kernel"
	echo "REQS += \$(ROOT)/lib/libc.a"
	if [ "$PCCSTAGE" != "1" ]; then
		echo "REQS += \$(shell \$(CC) -print-libgcc-file-name)"
	fi
	echo ""
	if [ -f sys/mach/$MACH/Makefile.in ]; then
		cat sys/mach/$MACH/Makefile.in
	fi
	cat sys/Makefile.in
elif [ "$1" = "libc" -o "$1" = "libm" -o "$1" = "libterm" -o "$1" = "libcurses" -o "$1" = "libutil" -o "$1" = "libtelnet" -o "$1" = "libz" -o "$1" = "libzstd" -o "$1" = "libarchive" -o "$1" = "libcrypto" -o "$1" = "libssl" -o "$1" = "libxbps" ]; then
	mkdir -p "$OBJDIR/lib/$1"
	./tools/prelude.sh lib/$1 "\$(ROOT)/lib/$1.a"
	SRCS="$(
		if [ -f lib/$1/files ]; then
			cat lib/$1/files
		else
			FILES="`ls -d lib/$1/* | grep -v Makefile | grep -v arch`"

			eval find \
				$FILES \
				$MATCH

			if [ -d lib/$1/arch/$ARCH ]; then
				eval find \
					lib/$1/arch/$ARCH \
					$MATCH
			fi
		fi
	)"
	printf '%s\n' "$SRCS" | ./tools/makedep.sh lib/$1
	if [ -f lib/$1/Makefile.in ]; then
		cat lib/$1/Makefile.in
	else
		echo "\$(ROOT)/lib/$1.a: \$(OBJS)"
		echo "	\$(AR) \$(ARFLAGS) \$@ \$(OBJS)"
	fi

	if [ "$SHARED" = "1" ]; then
		mkdir -p "$OBJDIR/lib/$1-pic"
		PICFLAGS="-fPIC"
		if grep -q '^CC *=.*pcc' "$OBJDIR/Makefile.config" 2>/dev/null; then
			# PIC in PCC i386 is currently broken and kernel
			# panics the system. Link with 32-bit text
			# relocations instead.
			PICFLAGS=""
		elif grep -q "m68000" "$OBJDIR/Makefile.config" 2>/dev/null; then
			# 68000 PIC uses 16-bit GOT offsets. Large shared
			# objects such as libc.so cannot fit in one GOT, so
			# link them with 32-bit text relocations instead.
			PICFLAGS=""
		fi
		printf '%s\n' "$SRCS" | ./tools/makedep.sh lib/$1-pic PICOBJS "$PICFLAGS"

		case "$1" in
		libc)
			SHLIB_DEPS=""
			;;
		libm|libterm|libutil|libtelnet|libz|libzstd)
			SHLIB_DEPS="\$(ROOT)/lib/libc.so"
			;;
		libcurses)
			SHLIB_DEPS="\$(ROOT)/lib/libterm.so \$(ROOT)/lib/libc.so"
			;;
		libarchive)
			SHLIB_DEPS="\$(ROOT)/lib/libz.so \$(ROOT)/lib/libzstd.so \$(ROOT)/lib/libc.so"
			;;
		libcrypto)
			SHLIB_DEPS="\$(ROOT)/lib/libc.so"
			;;
		libssl)
			SHLIB_DEPS="\$(ROOT)/lib/libcrypto.so \$(ROOT)/lib/libc.so"
			;;
		libxbps)
			SHLIB_DEPS="\$(ROOT)/lib/libarchive.so \$(ROOT)/lib/libz.so \$(ROOT)/lib/libssl.so \$(ROOT)/lib/libcrypto.so \$(ROOT)/lib/libc.so"
			;;
		esac

		echo ""
		echo "TARGETS += \$(ROOT)/lib/$1.so"
		echo "all: \$(ROOT)/lib/$1.so"
		echo "\$(ROOT)/lib/$1.so: \$(PICOBJS) $SHLIB_DEPS"
		echo "	\$(LD) -rpath-link \$(ROOT)/lib -shared --hash-style=sysv -soname $1.so -o \$@ \$(PICOBJS) --no-as-needed $SHLIB_DEPS \$(LIBGCC) && chmod 755 \$@"
		echo ""
		echo "clean: clean-$1-so"
		echo ".PHONY: clean-$1-so"
		echo "clean-$1-so:"
		echo "	rm -f \$(ROOT)/lib/$1.so \$(PICOBJS)"
		echo ""
	fi
elif [ "$1" = "csu" ]; then
	mkdir -p "$OBJDIR/lib/csu"
	./tools/prelude.sh lib/csu "\$(ROOT)/lib/crt0.o"
	(
		ls -d lib/csu/arch/$ARCH/crt0.*
	) | ./tools/makedep.sh lib/csu
	cat lib/csu/Makefile.in
elif [ "$1" = "floppy" ]; then
	mkdir -p "$OBJDIR/floppy"
	./tools/prelude.sh sys/mach/$MACH/floppy "\$(FLOPPY)"
	echo ".PHONY: \$(FLOPPY)"
	if [ -f sys/mach/$MACH/floppy/files ]; then
		cat sys/mach/$MACH/floppy/files | ./tools/makedep.sh floppy
	fi
	if [ -f sys/mach/$MACH/floppy/Makefile.in ]; then
		cat sys/mach/$MACH/floppy/Makefile.in
	fi
elif [ "$1" = "hdd" ]; then
	mkdir -p "$OBJDIR/hdd"
	./tools/prelude.sh sys/mach/$MACH/hdd "\$(HDD)"
	echo ".PHONY: \$(HDD)"
	if [ -f sys/mach/$MACH/hdd/files ]; then
		cat sys/mach/$MACH/hdd/files | ./tools/makedep.sh hdd
	fi
	if [ -f sys/mach/$MACH/hdd/Makefile.in ]; then
		cat sys/mach/$MACH/hdd/Makefile.in
	fi
elif [ "$1" = "cdrom" ]; then
	mkdir -p "$OBJDIR/cdrom"
	./tools/prelude.sh sys/mach/$MACH/hdd "\$(CDROM)"
	echo ".PHONY: \$(CDROM)"
	if [ -f sys/mach/$MACH/cdrom/files ]; then
		cat sys/mach/$MACH/cdrom/files | ./tools/makedep.sh cdrom
	fi
	if [ -f sys/mach/$MACH/cdrom/Makefile.in ]; then
		cat sys/mach/$MACH/cdrom/Makefile.in
	fi
elif [ "$1" = "include" ]; then
	echo "include \$(OBJ)/Makefile.config"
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
	if [ "$PCCSTAGE" != "1" -a "$ARCH" != "i960" -a "$ARCH" != "i386" ]; then
		echo "	cp \`\$(CC) -print-file-name=include/stdarg.h\` \$(ROOT)/usr/include/"
	fi
	echo "	find \$(ROOT)/usr/include -name dummy | xargs rm -f"
	echo ""
	echo "clean:"
	echo "	rm -rf \$(ROOT)/usr/include"
elif [ "$1" = "pcc" ]; then
	cat tools/Makefile.pcc
elif [ "$1" = "bin" -o "$1" = "sbin" -o "$1" = "usr.bin" -o "$1" = "usr.sbin" -o "$1" = "usr.games" -o "$1" = "usr.libexec" ]; then
	PROGDIRS=""
	for i in $1/*; do
		if [ -d "$i" ] && [ ! -f "$i/files" ] && [ ! -f "$i/Makefile.prelude" ] && [ ! -f "$i/Makefile.in" ] && [ -z "`ls $i/*.c $i/*.s $i/*.S $i/*.y $i/*.l 2>/dev/null`" ]; then
			for j in $i/*; do
				if [ -d "$j" ]; then
					PROGDIRS="$PROGDIRS $j"
				fi
			done
		else
			PROGDIRS="$PROGDIRS $i"
		fi
	done
	for i in $PROGDIRS; do
		if [ "$PCCSTAGE" != "1" ] || [ "$ARCH" != "i386" ]; then
			if [ "$i" = "usr.bin/cc" -o "$i" = "usr.bin/cpp" -o "$i" = "usr.libexec/ccom" ]; then
				continue
			fi
		fi
		if [ "$i" = "usr.libexec/ld.so" ] && [ "$SHARED" != "1" ]; then
			rm -f "$OBJDIR/Makefile.`echo $i | tr / .`"
			continue
		fi
		if [ "$i" = "usr.bin/dltest" ] && [ "$SHARED" != "1" ]; then
			rm -f "$OBJDIR/Makefile.`echo $i | tr / .`"
			continue
		fi
		mkdir -p "$OBJDIR/$i"
		output="`echo $i | sed 's/\./\//'`"
		mkdir -p "$ROOTDIR/`dirname $output`"
		(
			./tools/prelude.sh $i "\$(ROOT)/$output"
			(
				if [ -f $i/files ]; then
					cat $i/files | while read a; do
						eval ls -d $a 2>/dev/null
						if [ ! "$?" = "0" ]; then
							echo $a
						fi
					done
				else
					eval find \
						$i \
						$MATCH
				fi
			) | ./tools/makedep.sh $i
			if [ "$SHARED" != "1" ]; then
				echo "\$(ROOT)/$output: \$(OBJS) \$(LIBS) \$(ROOT)/lib/libc.a \$(ROOT)/lib/libm.a \$(ROOT)/lib/libutil.a \$(ROOT)/lib/crt0.o"
			else
				echo "\$(ROOT)/$output: \$(OBJS) \$(LIBS) \$(ROOT)/lib/libc.a \$(ROOT)/lib/libm.a \$(ROOT)/lib/libutil.a \$(ROOT)/lib/libc.so \$(ROOT)/lib/libm.so \$(ROOT)/lib/libutil.so \$(ROOT)/lib/crt0.o"
			fi
			echo "	\$(CLINK)"
			if [ -f $i/Makefile.in ]; then
				cat $i/Makefile.in
			fi
		) > "$OBJDIR/Makefile.`echo $i | tr / .`"
	done
fi
