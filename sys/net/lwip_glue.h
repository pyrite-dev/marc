#ifndef __SYS_NET_LWIP_GLUE_H__
#define __SYS_NET_LWIP_GLUE_H__

#ifdef __KERNEL__

int  net_lwip_init(void);
void net_lwip_start(void);

void net_lwip_lock(void);
void net_lwip_unlock(void);

#endif

#endif
