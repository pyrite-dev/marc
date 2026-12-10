#ifndef _SHIM_ZLIB_H_
#define _SHIM_ZLIB_H_
typedef struct gzFile_s* gzFile;
#define Z_OK	0
#define Z_ERRNO (-1)
gzFile	    gzopen(const char*, const char*);
gzFile	    gzdopen(int, const char*);
int	    gzread(gzFile, void*, unsigned);
int	    gzclose(gzFile);
const char* gzerror(gzFile, int*);
const char* zError(int);
#endif
