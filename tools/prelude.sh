#!/bin/sh
echo "include \$(TOP)/compile/Makefile.config"
echo ""
if [ -f "$1/Makefile.prelude" ]; then
	cat $1/Makefile.prelude
fi
echo 'CPPFLAGS += -I$(TOP)/compile/include'
echo ".PHONY: all clean"
echo ""
echo "all: $2"
echo ""
echo "clean:"
echo "	rm -f $2 \$(OBJS)"
echo ""
