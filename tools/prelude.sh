#!/bin/sh
echo "include \$(OBJ)/Makefile.config"
echo ""
if [ -f "$1/Makefile.prelude" ]; then
	cat $1/Makefile.prelude
fi
echo 'CPPFLAGS += -I$(ROOT)/usr/include'
echo 'CLINK = $(LD) -r -T $(TOP)/lib/linker.ld -o $@ $(OBJS) $(ROOT)/lib/crt0.o $(ROOT)/lib/libc.a && chmod +x $@ $(CLINK_ADD)'
echo ".PHONY: all clean"
echo ""
echo "all: $2"
echo ""
echo "clean:"
echo "	rm -f $2 \$(OBJS)"
echo ""
