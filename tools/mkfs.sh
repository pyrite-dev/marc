#!/bin/sh
rm -rf fs
mkdir -p fs
mkdir -p fs/dev
rm -rf $TOP/obj
mv $ROOT/usr/obj $TOP/
for i in $ROOT/*; do
	case "$i" in
	*.img)
		;;
	*)
		cp -rf $i fs/
		;;
	esac
done
mv $TOP/obj $ROOT/usr/
