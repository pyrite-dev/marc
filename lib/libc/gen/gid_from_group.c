#include <stddef.h>
#include <grp.h>

int gid_from_group(const char* name, gid_t* gid) {
	struct group* gr = getgrnam(name);
	if(gr == NULL) return -1;
	*gid = gr->gr_gid;
	return 0;
}
