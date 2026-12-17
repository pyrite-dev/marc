#ifndef _FEATURES_H
#define _FEATURES_H
#define hidden
#define weak_alias(name, aliasname) extern __typeof(name) aliasname __attribute__((__alias__(#name)));
#endif
