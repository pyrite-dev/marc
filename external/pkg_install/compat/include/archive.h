#ifndef _PKG_COMPAT_ARCHIVE_H_
#define _PKG_COMPAT_ARCHIVE_H_

#include <sys/types.h>
#include <sys/stat.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct archive;
struct archive_entry;
struct archive_entry_linkresolver;

#define ARCHIVE_OK    0
#define ARCHIVE_EOF   1
#define ARCHIVE_WARN  (-20)
#define ARCHIVE_FATAL (-30)

#define ARCHIVE_FORMAT_TAR_PAX_RESTRICTED 1
#define ARCHIVE_FORMAT_AR_BSD		   2

#define ARCHIVE_EXTRACT_OWNER  (1 << 0)
#define ARCHIVE_EXTRACT_PERM   (1 << 1)
#define ARCHIVE_EXTRACT_TIME   (1 << 2)
#define ARCHIVE_EXTRACT_UNLINK (1 << 3)
#define ARCHIVE_EXTRACT_ACL    (1 << 4)
#define ARCHIVE_EXTRACT_FFLAGS (1 << 5)
#define ARCHIVE_EXTRACT_XATTR  (1 << 6)

typedef int archive_open_callback(struct archive*, void*);
typedef ssize_t archive_read_callback(struct archive*, void*, const void**);
typedef int archive_close_callback(struct archive*, void*);

struct archive* archive_read_new(void);
int archive_read_support_filter_gzip(struct archive*);
int archive_read_support_filter_bzip2(struct archive*);
int archive_read_support_filter_xz(struct archive*);
int archive_read_support_format_tar(struct archive*);
int archive_read_support_format_ar(struct archive*);
int archive_read_support_format_raw(struct archive*);
int archive_read_set_options(struct archive*, const char*);
int archive_read_open_filename(struct archive*, const char*, size_t);
int archive_read_open_fd(struct archive*, int, size_t);
int archive_read_open_memory(struct archive*, const void*, size_t);
int archive_read_open(struct archive*, void*, archive_open_callback*,
    archive_read_callback*, archive_close_callback*);
int archive_read_next_header(struct archive*, struct archive_entry**);
ssize_t archive_read_data(struct archive*, void*, size_t);
int archive_read_data_block(struct archive*, const void**, size_t*, off_t*);
int archive_read_data_skip(struct archive*);
int archive_read_close(struct archive*);
int archive_read_free(struct archive*);
const char* archive_error_string(struct archive*);

struct archive* archive_write_new(void);
int archive_write_set_format_pax_restricted(struct archive*);
int archive_write_set_format_ar_bsd(struct archive*);
int archive_write_set_options(struct archive*, const char*);
int archive_write_add_filter_gzip(struct archive*);
int archive_write_add_filter_bzip2(struct archive*);
int archive_write_add_filter_xz(struct archive*);
int archive_write_open_filename(struct archive*, const char*);
int archive_write_header(struct archive*, struct archive_entry*);
ssize_t archive_write_data(struct archive*, const void*, size_t);
int archive_write_finish_entry(struct archive*);
int archive_write_free(struct archive*);
int archive_format(struct archive*);

struct archive* archive_write_disk_new(void);
int archive_write_disk_set_options(struct archive*, int);
int archive_write_disk_set_standard_lookup(struct archive*);
int archive_write_data_block(struct archive*, const void*, size_t, off_t);

struct archive_entry* archive_entry_new(void);
void archive_entry_free(struct archive_entry*);
struct archive_entry* archive_entry_clone(struct archive_entry*);
void archive_entry_copy_stat(struct archive_entry*, const struct stat*);
const char* archive_entry_pathname(struct archive_entry*);
void archive_entry_set_pathname(struct archive_entry*, const char*);
int64_t archive_entry_size(struct archive_entry*);
void archive_entry_set_size(struct archive_entry*, int64_t);
mode_t archive_entry_mode(struct archive_entry*);
void archive_entry_set_mode(struct archive_entry*, mode_t);
mode_t archive_entry_filetype(struct archive_entry*);
void archive_entry_set_uname(struct archive_entry*, const char*);
void archive_entry_set_gname(struct archive_entry*, const char*);
void archive_entry_set_uid(struct archive_entry*, uid_t);
void archive_entry_set_gid(struct archive_entry*, gid_t);
void archive_entry_set_symlink(struct archive_entry*, const char*);
const char* archive_entry_symlink(struct archive_entry*);
const char* archive_entry_hardlink(struct archive_entry*);

struct archive_entry_linkresolver* archive_entry_linkresolver_new(void);
void archive_entry_linkresolver_set_strategy(struct archive_entry_linkresolver*,
    int);
void archive_entry_linkify(struct archive_entry_linkresolver*,
    struct archive_entry**, struct archive_entry**);
void archive_entry_linkresolver_free(struct archive_entry_linkresolver*);

#ifdef __cplusplus
}
#endif

#endif
