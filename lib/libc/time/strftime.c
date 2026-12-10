#include <time.h>
#include <string.h>
#include <stdio.h>

static const char* months[] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"};

static const char* months_abbr[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

size_t strftime(char* s, size_t max, const char* format, const struct tm* tm) {
	char	    buf[16];
	size_t	    n = 0;
	size_t	    len, i;
	const char* str;

	if(max == 0) return 0;

	while(*format != '\0') {
		if(*format != '%') {
			if(n + 1 >= max) return 0;
			s[n++] = *format++;
			continue;
		}

		format++;
		str    = NULL;
		buf[0] = '\0';

		switch(*format) {
		case 'Y':
			snprintf(buf, sizeof(buf), "%04d", tm->tm_year + 1900);
			str = buf;
			break;
		case 'm':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_mon + 1);
			str = buf;
			break;
		case 'd':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_mday);
			str = buf;
			break;
		case 'e':
			snprintf(buf, sizeof(buf), "%2d", tm->tm_mday);
			str = buf;
			break;
		case 'H':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_hour);
			str = buf;
			break;
		case 'M':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_min);
			str = buf;
			break;
		case 'S':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_sec);
			str = buf;
			break;
		case 'B':
			if(tm->tm_mon >= 0 && tm->tm_mon < 12) str = months[tm->tm_mon];
			else
				str = "";
			break;
		case 'b':
			if(tm->tm_mon >= 0 && tm->tm_mon < 12) str = months_abbr[tm->tm_mon];
			else
				str = "";
			break;
		case '%':
			str = "%";
			break;
		case '\0':
			format--;
			str = "%";
			break;
		default:
			if(n + 2 >= max) return 0;
			s[n++] = '%';
			s[n++] = *format;
			format++;
			continue;
		}

		len = strlen(str);
		if(n + len >= max) return 0;
		for(i = 0; i < len; i++) s[n++] = str[i];
		format++;
	}

	s[n] = '\0';
	return n;
}
