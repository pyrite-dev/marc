#ifndef __MACHINE_SETJMP_H__
#define __MACHINE_SETJMP_H__

typedef int jmp_buf[13];
/* 0-5	 d2-d7
 * 6-10	 a2-a6
 * 11	 sp (as it will be after setjmp returns)
 * 12	 return pc
 */

#endif
