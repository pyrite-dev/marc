#!/bin/sh
MATCH='-name "*.c" -or -name "*.s" -or -name "*.S" -or -name "*.y" -or -name "*.l"'

if grep -q "^PCCSTAGE *= *1" compile/usr/obj/Makefile.config 2>/dev/null; then
	PCCSTAGE=1
	export PCCSTAGE
fi

SHARED=1
if grep -q "^NOSHARED" compile/usr/obj/Makefile.config 2>/dev/null; then
	SHARED=0
fi
export SHARED

LIBS="`cat Makefile | grep ^LIBS_TARGETS | cut -d= -f2`"
X11LIBS="`cat Makefile | grep ^X11LIBS_TARGETS | cut -d= -f2`"

is_x11lib=false
case "$1" in
x11.*)
	is_x11lib=true
	;;
esac

if [ "$1" = "all" ]; then
	PROGS="bin sbin usr.bin usr.sbin usr.games usr.libexec usr.X11.bin usr.X11.libexec"

	echo ".PHONY: world clean"
	echo ".PHONY: kernel"
	echo ".PHONY: $LIBS $X11LIBS"
	echo ".PHONY: floppy hdd cdrom"
	echo ".PHONY: $PROGS include clean"
	echo ""
	if [ "$PCCSTAGE" = "1" ]; then
		echo ".PHONY: pccstage"
		echo ""
		echo "world: pccstage kernel $LIBS $PROGS $X11LIBS"
		echo "kernel $LIBS $PROGS $X11LIBS: pccstage"
		echo ""
		echo "pccstage:"
		echo "	\$(MAKE) -f Makefile.pcc"
		echo ""
	else
		echo "world: kernel $LIBS $PROGS $X11LIBS"
		echo ""
	fi
	echo "kernel: libc csu include"
	echo "	\$(MAKE) -f Makefile.kernel"
	echo ""
	echo "$LIBS: include"
	echo "	\$(MAKE) -f Makefile.\$@"
	echo ""
	echo "libm libterm libutil libtelnet libz: libc"
	echo "libcurses: libterm libc"
	echo "libarchive: libz libc"
	echo ""
	echo "$X11LIBS: libc include"
	echo "	\$(MAKE) -f Makefile.\$@"
	echo ""
	for dep in \
		"x11.libX11 x11.libXau" \
		"x11.libXt x11.libX11" \
		"x11.libXext x11.libX11" \
		"x11.libXi x11.libXext x11.libX11" \
		"x11.libXtst x11.libXext x11.libX11" \
		"x11.libXmu x11.libXt x11.libXext x11.libX11" \
		"x11.libXaw x11.libXmu x11.libXt x11.libXext x11.libX11" \
		"x11.liboldX x11.libX11" \
		"x11.libXpm x11.libX11" \
		"x11.libPEX5 x11.libX11"; do
		set -- $dep
		target=$1
		shift
		case " $X11LIBS " in
		*" $target "*)
			deps=""
			for d in "$@"; do
				case " $X11LIBS " in
				*" $d "*) deps="$deps $d" ;;
				esac
			done
			if [ -n "$deps" ]; then
				echo "$target:$deps"
			fi
			;;
		esac
	done
	echo ""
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
	echo "		[ -f \$\$i ] || continue ; \\"
	echo "		\$(MAKE) -f \$\$i || exit 1 ; \\"
	echo "	done"
	echo ""
	echo "usr.X11.bin: $X11LIBS"
	echo "usr.X11.libexec: $X11LIBS"
	echo ""
	echo "include:"
	echo "	\$(MAKE) -f Makefile.include"
	echo ""
	echo "clean:"
	echo "	\$(MAKE) -f Makefile.kernel clean"
	for i in $LIBS $X11LIBS; do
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
	echo "		[ -f \$\$i ] || continue ; \\"
	echo "		\$(MAKE) -f \$\$i clean || exit 1 ; \\"
	echo "	done"
	done
	echo "	\$(MAKE) -f Makefile.include clean"
elif [ "$1" = "kernel" ]; then
	mkdir -p compile/usr/obj/sys
	./tools/prelude.sh sys "\$(KERNEL)" sys/mach/$MACH
	(
		eval find \
			sys/mach/$MACH/$MACH \
			sys/arch/$ARCH/$ARCH \
			sys/common \
			sys/net \
			sys/netinet \
			sys/fs \
			-maxdepth 1 $MATCH
		ls -d lib/csu/arch/$ARCH/crt0.*
		ls -d compile/usr/obj/sys/*.c
	) | ./tools/makedep.sh sys
	cat compile/usr/obj/files.kernel
	echo "REQS += \$(ROOT)/lib/libc.a"
	if [ "$PCCSTAGE" != "1" ]; then
		echo "REQS += \$(shell \$(CC) -print-libgcc-file-name)"
	fi
	echo ""
	if [ -f sys/mach/$MACH/Makefile.in ]; then
		cat sys/mach/$MACH/Makefile.in
	fi
	cat sys/Makefile.in
elif [ "$1" = "libc" -o "$1" = "libm" -o "$1" = "libterm" -o "$1" = "libcurses" -o "$1" = "libutil" -o "$1" = "libtelnet" -o "$1" = "libz" -o "$1" = "libarchive" ] || $is_x11lib; then
	# NOTE: Makefile.rules can be used instead of Makefile.in if you want to keep the default "ar" rule

	LIBNAME="$1"
	LIBSRC="lib/$1"
	LIBOUT="lib"

	case "$1" in
	x11.*)
		LIBNAME="`echo $1 | cut -d. -f2`"
		LIBSRC="usr.X11/lib/$LIBNAME"
		LIBOUT="usr/X11/lib"
		;;
	esac

	mkdir -p compile/usr/obj/lib/$1
	./tools/prelude.sh $LIBSRC "\$(ROOT)/$LIBOUT/$LIBNAME.a"
	SRCS="$(
		if [ -f $LIBSRC/files ]; then
			cat $LIBSRC/files
		else
			FILES="`ls -d $LIBSRC/* | grep -v Makefile | grep -v arch`"

			eval find \
				$FILES \
				$MATCH

			if [ -d $LIBSRC/arch/$ARCH ]; then
				eval find \
					$LIBSRC/arch/$ARCH \
					$MATCH
			fi
		fi
	)"
	printf '%s\n' "$SRCS" | ./tools/makedep.sh lib/$1
	if [ -f $LIBSRC/Makefile.rules ]; then
		cat $LIBSRC/Makefile.rules
	fi
	if [ -f $LIBSRC/Makefile.in ]; then
		cat $LIBSRC/Makefile.in
	else
		echo "\$(ROOT)/$LIBOUT/$LIBNAME.a: \$(OBJS)"
		echo "	\$(AR) \$(ARFLAGS) \$@ \$(OBJS)"
	fi

	case "$1" in
	libc)
		SHLIB_DEPS=""
		;;
	libm|libterm|libutil|libtelnet|libz)
		SHLIB_DEPS="\$(ROOT)/lib/libc.so"
		;;
	libcurses)
		SHLIB_DEPS="\$(ROOT)/lib/libterm.so \$(ROOT)/lib/libc.so"
		;;
	libarchive)
		SHLIB_DEPS="\$(ROOT)/lib/libz.so \$(ROOT)/lib/libc.so"
		;;
	x11.libXau|x11.libXdmcp)
		SHLIB_DEPS="\$(ROOT)/lib/libc.so"
		;;
	x11.libX11)
		SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXau.so \$(ROOT)/lib/libc.so"
		;;
	x11.libXt|x11.libXext|x11.liboldX|x11.libXpm)
		SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
		;;
	x11.libPEX5)
		SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libm.so \$(ROOT)/lib/libc.so"
		;;
	x11.libXi|x11.libXtst)
		SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXext.so \$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
		;;
	x11.libXmu)
		SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXext.so \$(ROOT)/usr/X11/lib/libXt.so \$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
		;;
	x11.libXaw)
		SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXext.so \$(ROOT)/usr/X11/lib/libXmu.so \$(ROOT)/usr/X11/lib/libXt.so \$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
		;;
	*)
		SHLIB_DEPS=""
		;;
	esac

	if [ "$SHARED" = "1" ]; then
		mkdir -p compile/usr/obj/lib/$1-pic
		PICFLAGS="-fPIC"
		if grep -q '^CC *=.*pcc' compile/usr/obj/Makefile.config 2>/dev/null; then
			# PIC in PCC i386 is currently broken and kernel
			# panics the system. Link with 32-bit text
			# relocations instead.
			PICFLAGS=""
		elif grep -q "m68000" compile/usr/obj/Makefile.config 2>/dev/null; then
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
		libm|libterm|libutil|libtelnet|libz)
			SHLIB_DEPS="\$(ROOT)/lib/libc.so"
			;;
		libcurses)
			SHLIB_DEPS="\$(ROOT)/lib/libterm.so \$(ROOT)/lib/libc.so"
			;;
		libarchive)
			SHLIB_DEPS="\$(ROOT)/lib/libz.so \$(ROOT)/lib/libc.so"
			;;
		x11.libXau|x11.libXdmcp)
			SHLIB_DEPS="\$(ROOT)/lib/libc.so"
			;;
		x11.libX11)
			SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXau.so \$(ROOT)/lib/libc.so"
			;;
		x11.libXt|x11.libXext|x11.liboldX|x11.libXpm)
			SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
			;;
		x11.libPEX5)
			SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libm.so \$(ROOT)/lib/libc.so"
			;;
		x11.libXi|x11.libXtst)
			SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXext.so \$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
			;;
		x11.libXmu)
			SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXext.so \$(ROOT)/usr/X11/lib/libXt.so \$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
			;;
		x11.libXaw)
			SHLIB_DEPS="\$(ROOT)/usr/X11/lib/libXext.so \$(ROOT)/usr/X11/lib/libXmu.so \$(ROOT)/usr/X11/lib/libXt.so \$(ROOT)/usr/X11/lib/libX11.so \$(ROOT)/lib/libc.so"
			;;
		*)
			SHLIB_DEPS=""
			;;
		esac

		echo ""
		echo "TARGETS += \$(ROOT)/$LIBOUT/$LIBNAME.so"
		echo "all: \$(ROOT)/$LIBOUT/$LIBNAME.so"
		echo "\$(ROOT)/$LIBOUT/$LIBNAME.so: \$(PICOBJS) $SHLIB_DEPS"
		echo "	\$(LD) -rpath-link \$(ROOT)/lib -rpath-link \$(ROOT)/usr/X11/lib -shared --hash-style=sysv -soname $LIBNAME.so -o \$@ \$(PICOBJS) --no-as-needed $SHLIB_DEPS \$(LIBGCC) && chmod 755 \$@"
		echo ""
		echo "clean: clean-$1-so"
		echo ".PHONY: clean-$1-so"
		echo "clean-$1-so:"
		echo "	rm -f \$(ROOT)/$LIBOUT/$LIBNAME.so \$(PICOBJS)"
		echo ""
	fi

	echo "LIBS += \$(ROOT)/$LIBOUT/$LIBNAME.a $SHLIB_DEPS" | sed 's/\.so/.a/g' > compile/usr/obj/Makefile.static.$1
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
elif [ "$1" = "cdrom" ]; then
	mkdir -p compile/usr/obj/cdrom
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
	echo "	rm -rf \$(ROOT)/usr/X11/include"
	echo "	mkdir -p \$(ROOT)/usr/X11/include/X11"
	echo "	mkdir -p \$(ROOT)/usr/X11/include/X11/Xaw"
	echo "	mkdir -p \$(ROOT)/usr/X11/include/X11/Xmu"
	echo "	mkdir -p \$(ROOT)/usr/X11/include/X11/extensions"
	echo "	mkdir -p \$(ROOT)/usr/X11/include/X11/PEX5"
	echo "	cp -rfp \$(TOP)/sys/arch/\$(ARCH)/include/* \$(ROOT)/usr/include/"
	echo "	cp -rfp \$(TOP)/sys/mach/\$(MACH)/include/* \$(ROOT)/usr/include/"
	echo "	cp -rfp \$(TOP)/sys/include/* \$(ROOT)/usr/include/"
	echo "	cp -rfp \$(TOP)/include/* \$(ROOT)/usr/include/"
	echo "	cp -rfp \$(TOP)/usr.X11/include/* \$(ROOT)/usr/X11/include/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libX11/*.h \$(ROOT)/usr/X11/include/X11/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXt/*.h \$(ROOT)/usr/X11/include/X11/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXau/*.h \$(ROOT)/usr/X11/include/X11/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXdmcp/*.h \$(ROOT)/usr/X11/include/X11/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/liboldX/*.h \$(ROOT)/usr/X11/include/X11/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXpm/*.h \$(ROOT)/usr/X11/include/X11/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXaw/*.h \$(ROOT)/usr/X11/include/X11/Xaw/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXmu/*.h \$(ROOT)/usr/X11/include/X11/Xmu/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXext/*.h \$(ROOT)/usr/X11/include/X11/extensions/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXi/*.h \$(ROOT)/usr/X11/include/X11/extensions/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libXtst/*.h \$(ROOT)/usr/X11/include/X11/extensions/"
	echo "	cp -rfp \$(TOP)/usr.X11/lib/libPEX5/PEX.h \$(TOP)/usr.X11/lib/libPEX5/PEXlib.h \$(TOP)/usr.X11/lib/libPEX5/PEXproto.h \$(TOP)/usr.X11/lib/libPEX5/PEXprotost.h \$(ROOT)/usr/X11/include/X11/PEX5/"
	if [ "$PCCSTAGE" != "1" -a "$ARCH" != "i960" -a "$ARCH" != "i386" ]; then
		echo "	cp -p \`\$(CC) -print-file-name=include/stdarg.h\` \$(ROOT)/usr/include/"
	fi
	echo "	find \$(ROOT)/usr/include -name dummy | xargs rm -f"
	echo ""
	echo "clean:"
	echo "	rm -rf \$(TOP)/compile/usr/include"
elif [ "$1" = "pcc" ]; then
	cat tools/Makefile.pcc
elif [ "$1" = "bin" -o "$1" = "sbin" -o "$1" = "usr.bin" -o "$1" = "usr.sbin" -o "$1" = "usr.games" -o "$1" = "usr.libexec" -o "$1" = "usr.X11.bin" -o "$1" = "usr.X11.libexec" ]; then
	PROGROOT=$1
	if [ "$1" = "usr.X11.bin" ]; then
		PROGROOT=usr.X11/bin
	elif [ "$1" = "usr.X11.libexec" ]; then
		PROGROOT=usr.X11/libexec
	fi
	if [ ! -d "$PROGROOT" ]; then
		rm -f compile/usr/obj/Makefile.$1.*
		exit 0
	fi
	rm -f compile/usr/obj/Makefile.$1.*
	PROGDIRS=""
	for i in $PROGROOT/*; do
		[ -e "$i" ] || continue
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
			rm -f compile/usr/obj/Makefile.`echo $i | tr / .`
			continue
		fi
		if [ "$i" = "usr.bin/dltest" ] && [ "$SHARED" != "1" ]; then
			rm -f compile/usr/obj/Makefile.`echo $i | tr / .`
			continue
		fi
		mkdir -p compile/usr/obj/$i
		output="`echo $i | sed 's/\./\//'`"
		mkdir -p compile/`dirname $output`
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
		) > compile/usr/obj/Makefile.`echo $i | tr / .`
	done
fi
