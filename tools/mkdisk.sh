#!/bin/sh
set -e

EXT2=$1
IMAGE=$2
SWAP_SIZE=${3:-32M}

if [ -z "$EXT2" ] || [ -z "$IMAGE" ]; then
	echo "usage: $0 ext2image diskimage [swapsize]" >&2
	exit 1
fi

parse_size() {
	case "$1" in
	*K) echo $((${1%K} * 1024)) ;;
	*M) echo $((${1%M} * 1024 * 1024)) ;;
	*G) echo $((${1%G} * 1024 * 1024 * 1024)) ;;
	*) echo "$1" ;;
	esac
}

align_up() {
	echo $((($1 + 1048575) / 1048576 * 1048576))
}

EXT2_BYTES=$(wc -c < "$EXT2")
SWAP_BYTES=$(align_up "$(parse_size "$SWAP_SIZE")")

ROOT_START=1048576
ROOT_BYTES=$(align_up "$EXT2_BYTES")
SWAP_START=$((ROOT_START + ROOT_BYTES))
TOTAL_BYTES=$((SWAP_START + SWAP_BYTES))

write_le32() {
	le_value=$1
	le_offset=$2

	printf '%b' \
		"\\$(printf '%03o' $((le_value & 255)))" \
		"\\$(printf '%03o' $(((le_value >> 8) & 255)))" \
		"\\$(printf '%03o' $(((le_value >> 16) & 255)))" \
		"\\$(printf '%03o' $(((le_value >> 24) & 255)))" | \
	dd of="$IMAGE" bs=1 seek="$le_offset" conv=notrunc status=none
}

write_partition() {
	wp_entry=$1
	wp_flag=$2
	wp_type=$3
	wp_start=$4
	wp_bytes=$5
	wp_offset=$((446 + wp_entry * 16))

	printf '%b' \
		"\\$(printf '%03o' "$wp_flag")"'\376\377\377' \
		"\\$(printf '%03o' "$wp_type")"'\376\377\377' | \
	dd of="$IMAGE" bs=1 seek="$wp_offset" conv=notrunc status=none
	write_le32 $((wp_start / 512)) $((wp_offset + 8))
	write_le32 $((wp_bytes / 512)) $((wp_offset + 12))
}

truncate -s "$TOTAL_BYTES" "$IMAGE"
dd if="$EXT2" of="$IMAGE" bs=1048576 seek=1 conv=notrunc status=none

write_partition 0 128 99 "$ROOT_START" "$ROOT_BYTES"
if [ "$SWAP_BYTES" -gt 0 ]; then
	write_partition 1 0 130 "$SWAP_START" "$SWAP_BYTES"
fi
printf '\125\252' | dd of="$IMAGE" bs=1 seek=510 conv=notrunc status=none
