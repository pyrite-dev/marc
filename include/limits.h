#ifndef __LIMITS_H__
#define __LIMITS_H__

#define CHAR_BIT   8
#define MB_LEN_MAX 6 /* Allow 31 bit UTF2 */

#define SCHAR_MIN (-128)
#define SCHAR_MAX 127
#define UCHAR_MAX 255

#define CHAR_MIN SCHAR_MIN
#define CHAR_MAX SCHAR_MAX

#define SHRT_MIN  (-32768)
#define SHRT_MAX  32767
#define USHRT_MAX 65535

#define INT_MIN	 (-2147483647 - 1)
#define INT_MAX	 2147483647
#define UINT_MAX 4294967295U

#define LONG_MIN  (-2147483647L - 1)
#define LONG_MAX  2147483647L
#define ULONG_MAX 4294967295UL

#define SSIZE_MAX LONG_MAX
#define SSIZE_MIN LONG_MIN

#define LLONG_MAX  9223372036854775807LL
#define LLONG_MIN  (-LLONG_MAX - 1LL)
#define ULLONG_MAX 18446744073709551615ULL

/* d_name holds at most DIRENT_NAME_MAX - 1 characters. */
#define NAME_MAX 255
#define PATH_MAX 1024

#define ARG_MAX 128 * sizeof(char*)

#define PIPE_BUF 512

#define OPEN_MAX 128

#define _POSIX2_LINE_MAX 2048
#define LINE_MAX	 _POSIX2_LINE_MAX

#define NGROUPS	    16
#define NGROUPS_MAX 16

#endif
