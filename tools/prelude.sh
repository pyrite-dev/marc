#!/bin/sh
echo "include \$(OBJ)/Makefile.config"
echo ""
if [ -f "$1/Makefile.prelude" ]; then
	cat $1/Makefile.prelude
fi
if [ -f "$3/Makefile.prelude" ]; then
	cat $3/Makefile.prelude
fi
echo 'CPPFLAGS += -I$(ROOT)/usr/include'
echo 'CFLAGS += -O2'
echo 'CLINK = $(LD) -r -T $(TOP)/lib/linker.ld -o $@ $(OBJS) \$(ROOT)/lib/libcurses.a \$(ROOT)/lib/libterm.a \$(ROOT)/lib/libutil.a $(ROOT)/lib/libm.a $(ROOT)/lib/crt0.o $(ROOT)/lib/libc.a $(shell $(CC) -print-libgcc-file-name) && chmod +x $@ $(CLINK_ADD)'
echo ".PHONY: all clean"
echo ""
echo "TARGETS += $2"
echo "all: \$(TARGETS)"
echo ""
echo "clean:"
echo "	rm -f $2 \$(OBJS)"
echo ""
