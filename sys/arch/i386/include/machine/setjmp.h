#ifndef __MACHINE_SETJMP_H__
#define __MACHINE_SETJMP_H__

typedef int jmp_buf[6];
/* 0 ebx
 * 1 esi
 * 2 edi
 * 3 ebp
 * 4 esp (as it will be after setjmp returns)
 * 5 return pc
 */

#endif
