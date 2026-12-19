#include <time.h>
#include <string.h>
#include <stdio.h>

static const char* months[] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"};

static const char* months_abbr[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static const char* weekdays[] = {
    "Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"};

static const char* weekdays_abbr[] = {
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

static int isleap(int year) {
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static void iso_week(const struct tm* tm, int* year, int* week) {
	int wday = tm->tm_wday == 0 ? 7 : tm->tm_wday; /* Mon=1..Sun=7 */
	int y	 = tm->tm_year + 1900;
	int w	 = (tm->tm_yday - wday + 11) / 7;
	int jan1;

	if(w < 1) {
		y--;
		jan1 = (tm->tm_wday - (tm->tm_yday % 7) + 7) % 7;
		jan1 = (jan1 - (isleap(y) ? 366 : 365) % 7 + 7) % 7;
		w    = (jan1 == 4 || (jan1 == 3 && isleap(y))) ? 53 : 52;
	} else {
		jan1 = (tm->tm_wday - (tm->tm_yday % 7) + 7) % 7;
		if(w > ((jan1 == 4 || (jan1 == 3 && isleap(y))) ? 53 : 52)) {
			y++;
			w = 1;
		}
	}
	*year = y;
	*week = w;
}

size_t strftime(char* s, size_t max, const char* format, const struct tm* tm) {
	char	    buf[64];
	size_t	    n = 0;
	size_t	    len, i;
	const char* str;
	int	    hour12, year, week;
	long	    off;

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
		hour12 = tm->tm_hour % 12;
		if(hour12 == 0) hour12 = 12;

		switch(*format) {
		case 'a':
			if(tm->tm_wday >= 0 && tm->tm_wday < 7) {
				str = weekdays_abbr[tm->tm_wday];
			} else {
				str = "";
			}
			break;
		case 'A':
			if(tm->tm_wday >= 0 && tm->tm_wday < 7) {
				str = weekdays[tm->tm_wday];
			} else {
				str = "";
			}
			break;
		case 'b':
		case 'h':
			if(tm->tm_mon >= 0 && tm->tm_mon < 12) {
				str = months_abbr[tm->tm_mon];
			} else {
				str = "";
			}
			break;
		case 'B':
			if(tm->tm_mon >= 0 && tm->tm_mon < 12) {
				str = months[tm->tm_mon];
			} else {
				str = "";
			}
			break;
		case 'c':
			/* okay this is too long so i am making exception to my own codestyle and use more than one line to call the function... */
			snprintf(buf, sizeof(buf), "%s %s %2d %02d:%02d:%02d %04d",
				 (tm->tm_wday >= 0 && tm->tm_wday < 7) ? weekdays_abbr[tm->tm_wday] : "",
				 (tm->tm_mon >= 0 && tm->tm_mon < 12) ? months_abbr[tm->tm_mon] : "",
				 tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec,
				 tm->tm_year + 1900);
			str = buf;
			break;
		case 'C':
			snprintf(buf, sizeof(buf), "%02d", (tm->tm_year + 1900) / 100);
			str = buf;
			break;
		case 'd':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_mday);
			str = buf;
			break;
		case 'D':
			snprintf(buf, sizeof(buf), "%02d/%02d/%02d", tm->tm_mon + 1, tm->tm_mday, (tm->tm_year + 1900) % 100);
			str = buf;
			break;
		case 'e':
			snprintf(buf, sizeof(buf), "%2d", tm->tm_mday);
			str = buf;
			break;
		case 'F':
			snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday);
			str = buf;
			break;
		case 'g':
			iso_week(tm, &year, &week);
			snprintf(buf, sizeof(buf), "%02d", year % 100);
			str = buf;
			break;
		case 'G':
			iso_week(tm, &year, &week);
			snprintf(buf, sizeof(buf), "%04d", year);
			str = buf;
			break;
		case 'H':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_hour);
			str = buf;
			break;
		case 'I':
			snprintf(buf, sizeof(buf), "%02d", hour12);
			str = buf;
			break;
		case 'j':
			snprintf(buf, sizeof(buf), "%03d", tm->tm_yday + 1);
			str = buf;
			break;
		case 'k':
			snprintf(buf, sizeof(buf), "%2d", tm->tm_hour);
			str = buf;
			break;
		case 'l':
			snprintf(buf, sizeof(buf), "%2d", hour12);
			str = buf;
			break;
		case 'm':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_mon + 1);
			str = buf;
			break;
		case 'M':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_min);
			str = buf;
			break;
		case 'n':
			str = "\n";
			break;
		case 'p':
			str = tm->tm_hour < 12 ? "AM" : "PM";
			break;
		case 'P':
			str = tm->tm_hour < 12 ? "am" : "pm";
			break;
		case 'r':
			snprintf(buf, sizeof(buf), "%02d:%02d:%02d %s", hour12, tm->tm_min, tm->tm_sec, tm->tm_hour < 12 ? "AM" : "PM");
			str = buf;
			break;
		case 'R':
			snprintf(buf, sizeof(buf), "%02d:%02d", tm->tm_hour, tm->tm_min);
			str = buf;
			break;
		case 'S':
			snprintf(buf, sizeof(buf), "%02d", tm->tm_sec);
			str = buf;
			break;
		case 't':
			str = "\t";
			break;
		case 'T':
		case 'X':
			snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec);
			str = buf;
			break;
		case 'u':
			snprintf(buf, sizeof(buf), "%d", tm->tm_wday == 0 ? 7 : tm->tm_wday);
			str = buf;
			break;
		case 'U':
			snprintf(buf, sizeof(buf), "%02d", (tm->tm_yday - tm->tm_wday + 7) / 7);
			str = buf;
			break;
		case 'v':
			snprintf(buf, sizeof(buf), "%2d-%s-%04d", tm->tm_mday, (tm->tm_mon >= 0 && tm->tm_mon < 12) ? months_abbr[tm->tm_mon] : "", tm->tm_year + 1900);
			str = buf;
			break;
		case 'V':
			iso_week(tm, &year, &week);
			snprintf(buf, sizeof(buf), "%02d", week);
			str = buf;
			break;
		case 'w':
			snprintf(buf, sizeof(buf), "%d", tm->tm_wday);
			str = buf;
			break;
		case 'W':
			snprintf(buf, sizeof(buf), "%02d", (tm->tm_yday - (tm->tm_wday + 6) % 7 + 7) / 7);
			str = buf;
			break;
		case 'x':
			snprintf(buf, sizeof(buf), "%02d/%02d/%02d", tm->tm_mon + 1, tm->tm_mday, (tm->tm_year + 1900) % 100);
			str = buf;
			break;
		case 'y':
			snprintf(buf, sizeof(buf), "%02d", (tm->tm_year + 1900) % 100);
			str = buf;
			break;
		case 'Y':
			snprintf(buf, sizeof(buf), "%04d", tm->tm_year + 1900);
			str = buf;
			break;
		case 'z':
			off = tm->tm_gmtoff;
			snprintf(buf, sizeof(buf), "%c%02ld%02ld", off < 0 ? '-' : '+', (off < 0 ? -off : off) / 3600, ((off < 0 ? -off : off) % 3600) / 60);
			str = buf;
			break;
		case 'Z':
			str = tm->tm_zone != NULL ? tm->tm_zone : "UTC";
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
