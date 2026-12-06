#ifndef __ASSERT_H__
#define __ASSERT_H__

#include <sys/cdefs.h>

__BEGIN_EXTERN_C__

void assert_body(const char* msg);

#define assert(expr) ((expr) ? (void)0 : assert_body("Assertion failed: " #expr "\n"))

__END_EXTERN_C__

#endif
