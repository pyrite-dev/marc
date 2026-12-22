#ifndef __FSTAB_H__
#define __FSTAB_H__

#include <stdio.h>

#define FSTAB_PATH "/etc/fstab"

#define FSTAB_RW "rw"
#define FSTAB_RO "ro"
#define FSTAB_SW "sw"
#define FSTAB_XX "xx"

struct fstab {
	char*	    fs_spec;
	char*	    fs_file;
	char*	    fs_vfstype;
	char*	    fs_mntops;
	const char* fs_type;
	int	    fs_freq;
	int	    fs_passno;
};

struct fstab* getfsent(void);
struct fstab* getfsfile(const char* file);
struct fstab* getfsspec(const char* spec);
int	      setfsent(void);
int	      endfsent(void);

#endif
