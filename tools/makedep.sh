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
	/*)
		INPUT="$i"
		OUTPUT="\$(OBJ)/$1/`echo "$i" | sed 's/\//_/g' | sed 's/\./_/g'`.o"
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
	case "$INPUT" in
	*.c)
		echo "	\$(CC) \$(CPPFLAGS) \$(CFLAGS) $EXTRA -c -o \$@ \$<"
		;;
	*.s)
		echo "	\$(AS) \$(ASFLAGS) -o \$@ $INPUT"
		;;
	*.S)
		echo "	\$(CPP) \$(CPPFLAGS) \$< | \$(AS) \$(ASFLAGS) -o \$@"
		;;
	*.y)
		echo "	cd \$(OBJ)/$1 && \$(YACC) -d \$<"
		;;
	*.l)
		echo "	cd \$(OBJ)/$1 && \$(LEX) \$<"
		;;
	esac
	echo ""

	case "$OUTPUT" in
	*.c)
		echo "$OUTPUT" | ./tools/makedep.sh "$1" "$2" "$3"
		;;
	esac
done < $TMP

rm -f $TMP
