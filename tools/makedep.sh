#!/bin/sh
OBJVAR=${2:-OBJS}
EXTRA_CFLAGS="$3"

while read i; do
	EXTRA="$EXTRA_CFLAGS"
	INPUT="\$(TOP)/$i"
	OUTPUT="\$(OBJ)/$1/`echo "$i" | sed 's/\//_/g' | sed 's/\./_/g'`.o"

	echo "$OBJVAR += $OUTPUT"
	echo "$OUTPUT: $INPUT \$(PREREQS)"
	case "$INPUT" in
	*.c)
		echo "	\$(CC) \$(CPPFLAGS) \$(CFLAGS) $EXTRA -c -o \$@ \$<"
		;;
	*.s)
		echo "	\$(AS) \$(ASFLAGS) -o \$@ \$<"
		;;
	*.S)
		echo "	\$(CPP) \$(CPPFLAGS) \$< | \$(AS) \$(ASFLAGS) -o \$@"
		;;
	esac
	echo ""
done
