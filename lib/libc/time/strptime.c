#include <ctype.h>
#include <string.h>
#include <time.h>

static int match_name(const char** sp, const char* const* names, int count) {
	const char* s = *sp;
	int i;

	for(i = 0; i < count; i++) {
		size_t len = strlen(names[i]);
		size_t j;
		for(j = 0; j < len; j++) {
			if(tolower((unsigned char)s[j]) != tolower((unsigned char)names[i][j]))
				break;
		}
		if(j == len) {
			*sp = s + len;
			return i;
		}
	}
	return -1;
}

static int parse_num(const char** sp, int minw, int maxw, int* out) {
	const char* s = *sp;
	int v = 0, n = 0;

	while(n < maxw && isdigit((unsigned char)*s)) {
		v = v * 10 + (*s - '0');
		s++;
		n++;
	}
	if(n < minw) return 0;
	*out = v;
	*sp = s;
	return 1;
}

char* strptime(const char* s, const char* format, struct tm* tm) {
	static const char* const wday[] = {
		"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
	};
	static const char* const mon[] = {
		"January", "February", "March", "April", "May", "June",
		"July", "August", "September", "October", "November", "December"
	};
	const char* p = format;

	if(tm == NULL) return NULL;
	while(*p) {
		if(isspace((unsigned char)*p)) {
			while(isspace((unsigned char)*s)) s++;
			p++;
			continue;
		}
		if(*p != '%') {
			if(*s != *p) return NULL;
			s++; p++; continue;
		}
		p++;
		if(*p == '\0') break;
		switch(*p) {
		case '%':
			if(*s != '%') return NULL;
			s++;
			break;
		case 'a':
		case 'A': {
			int v = match_name(&s, wday, 7);
			if(v < 0) {
				/* also allow 3-letter abbreviations */
				int v2 = match_name(&s, wday, 7);
				if(v2 < 0) return NULL;
				v = v2;
			}
			tm->tm_wday = v;
			break;
		}
		case 'b':
		case 'B':
		case 'h': {
			int v = match_name(&s, mon, 12);
			if(v < 0) {
				static const char* const m3[] = {
					"Jan", "Feb", "Mar", "Apr", "May", "Jun",
					"Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
				};
				v = match_name(&s, m3, 12);
				if(v < 0) return NULL;
			}
			tm->tm_mon = v;
			break;
		}
		case 'd':
		case 'e':
			if(!parse_num(&s, 1, 2, &tm->tm_mday)) return NULL;
			break;
		case 'm':
			if(!parse_num(&s, 1, 2, &tm->tm_mon)) return NULL;
			tm->tm_mon--;
			break;
		case 'Y':
			if(!parse_num(&s, 1, 4, &tm->tm_year)) return NULL;
			tm->tm_year -= 1900;
			break;
		case 'y':
			if(!parse_num(&s, 1, 2, &tm->tm_year)) return NULL;
			if(tm->tm_year < 69) tm->tm_year += 100;
			break;
		case 'H':
			if(!parse_num(&s, 1, 2, &tm->tm_hour)) return NULL;
			break;
		case 'M':
			if(!parse_num(&s, 1, 2, &tm->tm_min)) return NULL;
			break;
		case 'S':
			if(!parse_num(&s, 1, 2, &tm->tm_sec)) return NULL;
			break;
		case 'Z':
		case 'z': {
			const char* start = s;
			if(*p == 'z' && (*s == '+' || *s == '-')) {
				s++;
				while(isdigit((unsigned char)*s) || *s == ':') s++;
			} else {
				while(isalpha((unsigned char)*s)) s++;
			}
			if(s == start && *p == 'z') return NULL;
			break;
		}
		default:
			return NULL;
		}
		p++;
	}
	return (char*)s;
}
