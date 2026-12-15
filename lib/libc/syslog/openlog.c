#include <syslog.h>

void _syslog_open(const char* ident, int logopt, int facility);

void openlog(const char* ident, int logopt, int facility) {
	_syslog_open(ident, logopt, facility);
}
