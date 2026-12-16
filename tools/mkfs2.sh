#!/bin/sh
# Creates filesystem image
mke2fs -F -t ext2 -d fs $1 $2
find fs/ | sed 's/^fs//' | while read a; do
	echo "set_inode_field $a uid 0"
	echo "set_inode_field $a gid 0"
done | debugfs -w $1 >/dev/null 2>&1
