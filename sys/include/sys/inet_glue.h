#ifndef __SYS_INET_GLUE_H__
#define __SYS_INET_GLUE_H__

#include <sys/types.h>
#include <sys/spinlock.h>
#include <sys/socket.h>

struct mbuf;
struct inpcb;
struct ifnet;

#ifdef __KERNEL__
extern spinlock_t net_lock;

#define splnet() spinlock_lock_irqsave(&net_lock)
#define splx(s)	 spinlock_unlock_irqrestore(&net_lock, (s))
#define splimp() splnet()

void			    inet_init(void);
int			    inet_ioctl(unsigned long cmd, void* data);
struct ifconf;
int			    inet_ifconf(struct ifconf* ifc);
extern const struct sockops inet_sockops;

void ipintr_enqueue(struct mbuf* m);
void arpintr_enqueue(struct ifnet* ifp, struct mbuf* m);

void inp_wakeup_read(struct inpcb* inp);
void inp_wakeup_write(struct inpcb* inp);
void inp_wakeup_conn(struct inpcb* inp);

struct uio;
int inet_chain_from_uio(struct uio* uio, size_t n, struct mbuf** result);

struct socket* inet_new_tcp_socket(void);
void	       inet_close_socket_locked(struct socket* so);
#endif

#endif
