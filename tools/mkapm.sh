#!/bin/sh

set -e

IMAGE=$1
SIZE=$2
HEADER=$3
BOOT_BLOCK=$4
FSDIR=$5

BLOCK=512
HFS_ENTRY_BLOCK=1

if [ -z "$IMAGE" ] || [ -z "$SIZE" ] || [ -z "$HEADER" ] || \
   [ -z "$BOOT_BLOCK" ] || [ -z "$FSDIR" ]; then
	echo "usage: $0 <image> <size> <header> <boot-block> <fs-dir>" >&2
	exit 1
fi

HEADER_BYTES=$(wc -c < "$HEADER")
TOTAL_BYTES=$(truncate -s "$SIZE" "$IMAGE" 2>/dev/null; wc -c < "$IMAGE")

if [ $((HEADER_BYTES % BLOCK)) -ne 0 ] || [ $((TOTAL_BYTES % BLOCK)) -ne 0 ]; then
	echo "header and image sizes must be multiples of 512 bytes" >&2
	exit 1
fi

ROOT_BYTES=$((TOTAL_BYTES - HEADER_BYTES))
ROOT_BLOCKS=$((ROOT_BYTES / BLOCK))
TOTAL_BLOCKS=$((TOTAL_BYTES / BLOCK))

if [ "$ROOT_BLOCKS" -le 0 ]; then
	echo "image is too small for the device header" >&2
	exit 1
fi

write_be32() {
	value=$1
	offset=$2

	printf '%b' \
		"\\$(printf '%03o' $(((value >> 24) & 255)))"\
"\\$(printf '%03o' $(((value >> 16) & 255)))"\
"\\$(printf '%03o' $(((value >> 8) & 255)))"\
"\\$(printf '%03o' $((value & 255)))" |
		dd of="$IMAGE" bs=1 seek="$offset" conv=notrunc status=none
}

ROOT_IMAGE="$IMAGE.root"
HFS_ENTRY="$IMAGE.hfs-entry"
MAP_ENTRY="$IMAGE.map-entry"
trap 'rm -f "$ROOT_IMAGE" "$HFS_ENTRY" "$MAP_ENTRY"' EXIT

truncate -s "$ROOT_BYTES" "$ROOT_IMAGE"
mke2fs -F -t ext2 -b 4096 -O none -I 128 -F -d "$FSDIR" "$ROOT_IMAGE"
dd if="$BOOT_BLOCK" of="$ROOT_IMAGE" bs="$BLOCK" conv=notrunc status=none

cp "$HEADER" "$IMAGE"

# The Mac II ROM only considers early partition map entries for booting.
# Move the header's HFS entry (entry 9) to entry 1, and shift the partition
# map and driver entries down by one.
dd if="$IMAGE" of="$HFS_ENTRY" bs="$BLOCK" skip=9 count=1 status=none
dd if="$IMAGE" of="$MAP_ENTRY" bs="$BLOCK" skip=1 count=1 status=none

for index in 8 7 6 5 4 3 2; do
	dd if="$IMAGE" of="$IMAGE" bs="$BLOCK" skip="$index" \
		seek=$((index + 1)) count=1 conv=notrunc status=none
done

dd if="$HFS_ENTRY" of="$IMAGE" bs="$BLOCK" seek=1 conv=notrunc status=none
dd if="$MAP_ENTRY" of="$IMAGE" bs="$BLOCK" seek=2 conv=notrunc status=none

# Patch the device descriptor block count and the HFS partition size. The
# header's HFS entry starts exactly where the header ends.
write_be32 "$TOTAL_BLOCKS" 4
write_be32 "$ROOT_BLOCKS" $((HFS_ENTRY_BLOCK * BLOCK + 12))
write_be32 "$ROOT_BLOCKS" $((HFS_ENTRY_BLOCK * BLOCK + 84))

cat "$ROOT_IMAGE" >> "$IMAGE"
rm -f "$ROOT_IMAGE" "$HFS_ENTRY" "$MAP_ENTRY"
trap - EXIT

echo "created $IMAGE ($TOTAL_BYTES bytes, header $HEADER_BYTES bytes, root $ROOT_BLOCKS blocks)"
