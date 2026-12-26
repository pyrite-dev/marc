#!/bin/sh
OBJVAR=${2:-OBJS}
EXTRA_CFLAGS="$3"
TMP=/tmp/makedep$$

while read i; do
	echo "$i"
done > $TMP

while read i; do
case "$i" in
*.y)	
	echo "PREREQS += \$(OBJ)/$1/y.tab.c"
	;;
*.l)
	echo "PREREQS += \$(OBJ)/$1/lex.yy.c"
	;;
esac
done < $TMP

while read i; do
	EXTRA="$EXTRA_CFLAGS"
	case "$i" in
	\$*)
		INPUT="$i"
		OUTPUT="\$(OBJ)/$1/`echo "$i" | cut -d/ -f2- | sed 's/\//_/g' | sed 's/\./_/g'`.o"
		;;
	*)
		INPUT="\$(TOP)/$i"
		OUTPUT="\$(OBJ)/$1/`echo "$i" | sed 's/\//_/g' | sed 's/\./_/g'`.o"
		;;
	esac

	PREREQS=""
	case "$INPUT" in
	*.y)
		OUTPUT="\$(OBJ)/$1/y.tab.c"
		;;
	*.l)
		OUTPUT="\$(OBJ)/$1/lex.yy.c"
		;;
	*)
 		PREREQS="\$(PREREQS)"
		;;
	esac

	case "$OUTPUT" in
	*.c)
		;;
	*)
		echo "$OBJVAR += $OUTPUT"
		;;
	esac
	echo "$OUTPUT: $INPUT $PREREQS"
	case "$ARCH" in
	i386|m68k) MMD=1 ;;
	*) MMD= ;;
	esac
	case "$INPUT" in
	*.c)
		if [ -n "$MMD" ]; then
			echo "	\$(CC) \$(CPPFLAGS) \$(CFLAGS) $EXTRA -MMD -MP -MF \$@.d.tmp -c -o \$@ \$< && sed 's|^[^:]*\\.o:|\$@:|' \$@.d.tmp > \$@.d && rm -f \$@.d.tmp"
		else
			echo "	\$(CC) \$(CPPFLAGS) \$(CFLAGS) $EXTRA -c -o \$@ \$<"
			echo "	\$(CC) \$(CPPFLAGS) \$(CFLAGS) $EXTRA -M \$< 2>/dev/null | sed 's|^[^:]*\\.o:|\$@:|' > \$@.d"
		fi
		;;
	*.s)
		echo "	\$(AS) \$(ASFLAGS) -o \$@ $INPUT"
		;;
	*.S)
		MMD="" # seems broken
		if [ -n "$MMD" ]; then
			echo "	\$(CPP) \$(CPPFLAGS) -MMD -MP -MF \$@.d.tmp \$< | \$(AS) \$(ASFLAGS) -o \$@ && sed 's|^[^:]*\\.o:|\$@:|' \$@.d.tmp > \$@.d && rm -f \$@.d.tmp"
		else
			echo "	\$(CPP) \$(CPPFLAGS) \$< | \$(AS) \$(ASFLAGS) -o \$@"
			echo "	\$(CPP) \$(CPPFLAGS) -M \$< 2>/dev/null | sed 's|^[^:]*\\.o:|\$@:|' > \$@.d"
		fi
		;;
	*.y)
		echo "	cd \$(OBJ)/$1 && \$(YACC) -d \$<"
		;;
	*.l)
		echo "	cd \$(OBJ)/$1 && \$(LEX) \$<"
		;;
	esac
	echo ""
	case "$INPUT" in
	*.c)
		echo "$OUTPUT.d: $INPUT"
		echo "	\$(CC) \$(CPPFLAGS) \$(CFLAGS) $EXTRA -M \$< 2>/dev/null | sed 's|^[^:]*\\.o:|$OUTPUT:|' > \$@"
		echo "-include $OUTPUT.d"
		echo ""
		;;
	*.S)
		echo "$OUTPUT.d: $INPUT"
		echo "	\$(CPP) \$(CPPFLAGS) -M \$< 2>/dev/null | sed 's|^[^:]*\\.o:|$OUTPUT:|' > \$@"
		echo "-include $OUTPUT.d"
		echo ""
		;;
	esac

	case "$OUTPUT" in
	*.c)
		echo "$OUTPUT" | ./tools/makedep.sh "$1" "$2" "$3"
		;;
	esac
done < $TMP

rm -f $TMP
