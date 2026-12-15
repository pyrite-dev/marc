#include <syslog.h>

void _syslog_close(void);

void closelog(void) {
	_syslog_close();
}
