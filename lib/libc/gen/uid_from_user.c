#include <stddef.h>
#include <pwd.h>

int uid_from_user(const char* name, uid_t* uid) {
	struct passwd* pw = getpwnam(name);
	if(pw == NULL) return -1;
	*uid = pw->pw_uid;
	return 0;
}
