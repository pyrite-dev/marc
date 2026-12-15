#ifndef __SYS_SOCKIO_H__
#define __SYS_SOCKIO_H__

#include <sys/ioctl.h>
#include <sys/socket.h>
#include <net/if.h>
#include <net/route.h>

#define SIOCADDRT	 _IOW('r', 10, struct ortentry)
#define SIOCDELRT	 _IOW('r', 11, struct ortentry)

#define SIOCSIFADDR	 _IOW('i', 12, struct ifreq)
#define SIOCGIFADDR	 _IOWR('i', 33, struct ifreq)
#define SIOCSIFDSTADDR	 _IOW('i', 14, struct ifreq)
#define SIOCGIFDSTADDR	 _IOWR('i', 34, struct ifreq)
#define SIOCSIFFLAGS	 _IOW('i', 16, struct ifreq)
#define SIOCGIFFLAGS	 _IOWR('i', 17, struct ifreq)
#define SIOCGIFBRDADDR	 _IOWR('i', 35, struct ifreq)
#define SIOCSIFBRDADDR	 _IOW('i', 19, struct ifreq)
#define SIOCGIFCONF	 _IOWR('i', 36, struct ifconf)
#define SIOCGIFNETMASK	 _IOWR('i', 37, struct ifreq)
#define SIOCSIFNETMASK	 _IOW('i', 22, struct ifreq)
#define SIOCGIFMETRIC	 _IOWR('i', 23, struct ifreq)
#define SIOCSIFMETRIC	 _IOW('i', 24, struct ifreq)
#define SIOCDIFADDR	 _IOW('i', 25, struct ifreq)
#define SIOCAIFADDR	 _IOW('i', 26, struct ifaliasreq)
#define SIOCGIFMTU	 _IOWR('i', 51, struct ifreq)
#define SIOCSIFMTU	 _IOW('i', 52, struct ifreq)
#define SIOCGIFGW	 _IOWR('i', 60, struct ifreq)

#endif
