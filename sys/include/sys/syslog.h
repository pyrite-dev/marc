#ifndef __SYS_SYSLOG_H__
#define __SYS_SYSLOG_H__

#define _PATH_LOG "/dev/log"

#define LOG_EMERG   0
#define LOG_ALERT   1
#define LOG_CRIT    2
#define LOG_ERR	    3
#define LOG_WARNING 4
#define LOG_NOTICE  5
#define LOG_INFO    6
#define LOG_DEBUG   7

#define LOG_PRIMASK     0x07    /* mask to extract priority part (internal) */

/* facility codes */
#define LOG_KERN        (0<<3)  /* kernel messages */
#define LOG_USER        (1<<3)  /* random user-level messages */
#define LOG_MAIL        (2<<3)  /* mail system */
#define LOG_DAEMON      (3<<3)  /* system daemons */
#define LOG_AUTH        (4<<3)  /* security/authorization messages */
#define LOG_SYSLOG      (5<<3)  /* messages generated internally by syslogd */
#define LOG_LPR         (6<<3)  /* line printer subsystem */
#define LOG_NEWS        (7<<3)  /* network news subsystem */
#define LOG_UUCP        (8<<3)  /* UUCP subsystem */
#define LOG_CRON        (9<<3)  /* clock daemon */
#define LOG_AUTHPRIV    (10<<3) /* security/authorization messages (private) */
#define LOG_FTP         (11<<3) /* ftp daemon */

/* other codes through 15 reserved for system use */
#define LOG_LOCAL0      (16<<3) /* reserved for local use */
#define LOG_LOCAL1      (17<<3) /* reserved for local use */
#define LOG_LOCAL2      (18<<3) /* reserved for local use */
#define LOG_LOCAL3      (19<<3) /* reserved for local use */
#define LOG_LOCAL4      (20<<3) /* reserved for local use */
#define LOG_LOCAL5      (21<<3) /* reserved for local use */
#define LOG_LOCAL6      (22<<3) /* reserved for local use */
#define LOG_LOCAL7      (23<<3) /* reserved for local use */

#define LOG_NFACILITIES 24      /* current number of facilities */
#define LOG_FACMASK     0x03f8  /* mask to extract facility part */

#define LOG_MAKEPRI(fac, pri)   (((fac) << 3) | (pri))
#define LOG_FAC(pri)            (((pri) & LOG_FACMASK) >> 3)
#define LOG_PRI(pri)            ((pri) & LOG_PRIMASK)

#ifdef SYSLOG_NAMES
#define INTERNAL_NOPRI  0x10    /* the "no priority" priority */
                                /* mark "facility" */
#define INTERNAL_MARK   LOG_MAKEPRI(LOG_NFACILITIES, 0)
typedef struct _code {
        char    *c_name;
        int     c_val;
} CODE;

CODE facilitynames[] = {
        "kern",         LOG_KERN,
        "user",         LOG_USER,
        "mail",         LOG_MAIL,
        "daemon",       LOG_DAEMON,
        "auth",         LOG_AUTH,
        "syslog",       LOG_SYSLOG,
        "lpr",          LOG_LPR,
        "news",         LOG_NEWS,
        "uucp",         LOG_UUCP,
        "cron",         LOG_CRON,
        "authpriv",     LOG_AUTHPRIV,
        "ftp",          LOG_FTP,
        "local0",       LOG_LOCAL0,
        "local1",       LOG_LOCAL1,
        "local2",       LOG_LOCAL2,
        "local3",       LOG_LOCAL3,
        "local4",       LOG_LOCAL4,
        "local5",       LOG_LOCAL5,
        "local6",       LOG_LOCAL6,
        "local7",       LOG_LOCAL7,
        NULL,           -1,
};

CODE prioritynames[] = {
        "alert",        LOG_ALERT,
        "crit",         LOG_CRIT,
        "debug",        LOG_DEBUG,
        "emerg",        LOG_EMERG,
        "err",          LOG_ERR,
        "error",        LOG_ERR,                /* DEPRECATED */
        "info",         LOG_INFO,
        "none",         INTERNAL_NOPRI,         /* INTERNAL */
        "notice",       LOG_NOTICE,
        "panic",        LOG_EMERG,              /* DEPRECATED */
        "warn",         LOG_WARNING,            /* DEPRECATED */
        "warning",      LOG_WARNING,
        NULL,           -1,
};
#endif

#endif
