#ifndef _PKG_COMPAT_ARCHIVE_ENTRY_H_
#define _PKG_COMPAT_ARCHIVE_ENTRY_H_

#include <sys/types.h>
#include <sys/stat.h>
#include <stdint.h>

#define AE_IFMT	 0170000
#define AE_IFREG 0100000
#define AE_IFLNK 0120000
#define AE_IFDIR 0040000
#define AE_IFCHR 0020000
#define AE_IFBLK 0060000
#define AE_IFIFO 0010000
#define AE_IFSOCK 0140000

#endif
