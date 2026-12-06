#!/bin/sh
rm -rf fs
mkdir -p fs
mkdir -p fs/dev
mkdir -p fs/tmp
mkdir -p fs/etc
printf '%s\n' 'root:*:0:0:Root:/:/bin/sh' 'nobody:*:65534:65534:Nobody:/:/bin/sh' > fs/etc/passwd
printf '%s\n' 'wheel:*:0:root' 'nogroup:*:65534:' > fs/etc/group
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
