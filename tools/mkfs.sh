#!/bin/sh
# Creates filesystem root
rm -rf fs
mkdir -p fs
mkdir -p fs/dev
mkdir -p fs/tmp
rm -rf $TOP/obj
mv $ROOT/usr/obj $TOP/
for i in $ROOT/*; do
	case "$i" in
	*.img)
		;;
	*.iso)
		;;
	*)
		cp -rf $i fs/
		;;
	esac
done
mv $TOP/obj $ROOT/usr/
cp fs/usr/share/misc/termcap fs/etc/termcap
