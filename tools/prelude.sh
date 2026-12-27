#!/bin/sh
echo "include \$(OBJ)/Makefile.config"
echo ""
if [ -z "$SHARED" ]; then
	SHARED=1
fi
echo "SHARED = $SHARED"
if [ -f "$1/Makefile.prelude" ]; then
	cat $1/Makefile.prelude
fi
if [ -f "$3/Makefile.prelude" ]; then
	cat $3/Makefile.prelude
fi
echo "OBJPROJ = \$(OBJ)/$1"
echo "SRCPROJ = \$(TOP)/$1"
echo 'CPPFLAGS += -I$(ROOT)/usr/include -I$(ROOT)/usr/X11/include'
if [ "$ARCH" = "i960" -o "$PCCSTAGE" = "1" ]; then
	echo 'CFLAGS += -O2 -std=gnu9x'
else
	echo 'CFLAGS += -O2 -std=gnu90'
fi
if [ "$PCCSTAGE" = "1" ]; then
	LIBGCC=""
else
	LIBGCC='$(shell $(CC) -print-libgcc-file-name)'
fi
echo "LIBGCC = $LIBGCC"
if [ "$SHARED" != "1" ]; then
	echo 'CLINK = $(LD) $(RELOC) -T $(ROOT)/lib/linker.ld -o $@ $(OBJS) $(ROOT)/lib/crt0.o --start-group $(LIBS) $(ROOT)/lib/libutil.a $(ROOT)/lib/libm.a $(ROOT)/lib/libc.a $(LIBGCC) --end-group && chmod +x $@ $(CLINK_ADD)'
else
	echo 'CLINK = $(LD) -rpath-link $(ROOT)/lib -rpath-link $(ROOT)/usr/X11/lib -pie --dynamic-linker /usr/libexec/ld.so --export-dynamic --hash-style=sysv -o $@ $(OBJS) $(ROOT)/lib/crt0.o --as-needed $(LIBS) $(ROOT)/lib/libutil.so $(ROOT)/lib/libm.so $(ROOT)/lib/libc.so $(LIBGCC) $(CLINK_LIBS) && chmod +x $@ $(CLINK_ADD)'
fi
echo ".PHONY: all clean"
echo ""
echo "TARGETS += $2"
find $1 -name "*.1" -or -name "*.2" -or -name "*.3" -or -name "*.4" -or -name "*.5" -or -name "*.6" -or -name "*.7" -or -name "*.8" | while read a; do
	num="`echo $a | rev | cut -d. -f1 | rev`"
	doc="`echo $a | rev | cut -d/ -f1 | rev`"
	echo "TARGETS += \$(ROOT)/usr/share/man/man$num/$doc"
done
echo "all: \$(TARGETS)"
echo ""
find $1 -name "*.1" -or -name "*.2" -or -name "*.3" -or -name "*.4" -or -name "*.5" -or -name "*.6" -or -name "*.7" -or -name "*.8" | while read a; do
	num="`echo $a | rev | cut -d. -f1 | rev`"
	doc="`echo $a | rev | cut -d/ -f1 | rev`"
	echo "\$(ROOT)/usr/share/man/man$num/$doc: \$(TOP)/$a"
	echo "	cp \$(TOP)/$a \$@"
	echo ""
done
echo "clean:"
echo "	rm -f $2 \$(OBJS)"
echo ""
