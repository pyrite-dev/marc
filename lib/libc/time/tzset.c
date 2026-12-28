#include <time.h>
#include <tzfile.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include "_tz.h"
#define TZ_MAXT	 1024
#define TZ_MAXTY 64
#define TZ_MAXCH 512
struct tztype {
	long gmtoff;
	int  isdst;
	int  abbrind;
};
struct tzrule {
	int  month;
	int  week;
	int  wday;
	int  yday;
	int  julian;
	long tod;
};
static long	     trans[TZ_MAXT];
static unsigned char transidx[TZ_MAXT];
static struct tztype types[TZ_MAXTY];
static char	     chars[TZ_MAXCH];
static int	     ntrans, ntypes, loaded, cachevalid, hasdst;
static char*	     cachedtz;
static char	     stdname[32], dstname[32];
static long	     stdoff, dstoff;
static struct tzrule startrule, endrule;
char*		     tzname[2] = {(char*)"UTC", (char*)"UTC"};
long		     timezone  = 0;
int		     daylight  = 0;
static long	     rd32(const unsigned char* p) {
	 unsigned long v;
	 v = ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | (unsigned long)p[3];
	 return (long)v;
}
static void setutc(void) {
	loaded		 = 1;
	ntrans		 = 0;
	ntypes		 = 1;
	types[0].gmtoff	 = 0;
	types[0].isdst	 = 0;
	types[0].abbrind = 0;
	strcpy(chars, "UTC");
	tzname[0] = chars;
	tzname[1] = chars;
	timezone  = 0;
	daylight  = 0;
}
static int loadfile(const char* path) {
	FILE*	       fp;
	unsigned char  hdr[44];
	unsigned char* buf;
	long	       leap, timecnt, typecnt, charcnt, need, i;
	int	       idx;
	size_t	       got;
	fp = fopen(path, "rb");
	if(fp == NULL) return -1;
	if(fread(hdr, 1, sizeof hdr, fp) != sizeof hdr) {
		fclose(fp);
		return -1;
	}
	leap	= rd32(hdr + 28);
	timecnt = rd32(hdr + 32);
	typecnt = rd32(hdr + 36);
	charcnt = rd32(hdr + 40);
	if(timecnt < 0 || timecnt > TZ_MAXT || typecnt <= 0 || typecnt > TZ_MAXTY || charcnt < 0 || charcnt > TZ_MAXCH - 1 || leap < 0) {
		fclose(fp);
		return -1;
	}
	need = timecnt * 5 + typecnt * 6 + charcnt;
	buf  = malloc(need > 0 ? (size_t)need : 1);
	if(buf == NULL) {
		fclose(fp);
		return -1;
	}
	got = fread(buf, 1, (size_t)need, fp);
	fclose(fp);
	if(got != (size_t)need) {
		free(buf);
		return -1;
	}
	ntrans = (int)timecnt;
	ntypes = (int)typecnt;
	for(i = 0; i < timecnt; i++) trans[i] = rd32(buf + i * 4);
	for(i = 0; i < timecnt; i++) {
		transidx[i] = buf[timecnt * 4 + i];
		if(transidx[i] >= ntypes) transidx[i] = 0;
	}
	for(i = 0; i < typecnt; i++) {
		unsigned char* p = buf + timecnt * 5 + i * 6;
		types[i].gmtoff	 = rd32(p);
		if(types[i].gmtoff < -86400L || types[i].gmtoff > 86400L) return -1;
		types[i].isdst	 = p[4] != 0;
		types[i].abbrind = p[5];
		if(types[i].abbrind >= charcnt) types[i].abbrind = 0;
	}
	memcpy(chars, buf + timecnt * 5 + typecnt * 6, (size_t)charcnt);
	chars[charcnt] = '\0';
	free(buf);
	loaded	  = 1;
	daylight  = 0;
	tzname[0] = chars + types[0].abbrind;
	tzname[1] = tzname[0];
	timezone  = -types[0].gmtoff;
	for(i = 0; i < (ntrans > 0 ? ntrans : ntypes); i++) {
		idx = ntrans > 0 ? transidx[i] : (int)i;
		if(types[idx].isdst) {
			daylight  = 1;
			tzname[1] = chars + types[idx].abbrind;
		} else {
			tzname[0] = chars + types[idx].abbrind;
			timezone  = -types[idx].gmtoff;
		}
	}
	return 0;
}
static const char* parsename(const char* s, char* out) {
	int n = 0;
	if(*s == '<') {
		s++;
		while(*s != '\0' && *s != '>' && n < 31) out[n++] = *s++;
		if(*s == '>') s++;
	} else
		while(isalpha((unsigned char)*s) && n < 31) out[n++] = *s++;
	out[n] = '\0';
	return n >= 3 ? s : NULL;
}
static const char* parseoff(const char* s, long* gmtoff) {
	int   sign = 1;
	long  h, m, sec;
	char* end;
	if(*s == '-') {
		sign = -1;
		s++;
	} else if(*s == '+')
		s++;
	if(!isdigit((unsigned char)*s)) return NULL;
	errno = 0;
	h     = strtol(s, &end, 10);
	s     = end;
	m = sec = 0;
	if(*s == ':') {
		if(!isdigit((unsigned char)s[1])) return NULL;
		m = strtol(s + 1, &end, 10);
		s = end;
		if(*s == ':') {
			if(!isdigit((unsigned char)s[1])) return NULL;
			sec = strtol(s + 1, &end, 10);
			s   = end;
		}
	}
	if(errno != 0 || h > 24 || m > 59 || sec > 59) return NULL;
	*gmtoff = -(long)sign * (h * 3600L + m * 60L + sec);
	return s;
}
static const char* parserule(const char* s, struct tzrule* r) {
	char* end;
	memset(r, 0, sizeof *r);
	r->tod = 2 * 3600L;
	if(*s == 'M') {
		r->month = (int)strtol(s + 1, &end, 10);
		if(*end != '.') return NULL;
		r->week = (int)strtol(end + 1, &end, 10);
		if(*end != '.') return NULL;
		r->wday = (int)strtol(end + 1, &end, 10);
		s	= end;
		if(r->month < 1 || r->month > 12 || r->week < 1 || r->week > 5 || r->wday < 0 || r->wday > 6) return NULL;
	} else if(*s == 'J') {
		r->julian = 1;
		r->yday	  = (int)strtol(s + 1, &end, 10);
		s	  = end;
		if(r->yday < 1 || r->yday > 365) return NULL;
	} else if(isdigit((unsigned char)*s)) {
		r->julian = 2;
		r->yday	  = (int)strtol(s, &end, 10);
		s	  = end;
		if(r->yday < 0 || r->yday > 365) return NULL;
	} else
		return NULL;
	if(*s == '/') {
		long off;
		s = parseoff(s + 1, &off);
		if(s == NULL) return NULL;
		r->tod = -off;
	}
	return s;
}
static int parseposix(const char* s) {
	const char* p = parsename(s, stdname);
	if(p == NULL) return -1;
	p = parseoff(p, &stdoff);
	if(p == NULL) return -1;
	hasdst = 0;
	if(*p != '\0') {
		p = parsename(p, dstname);
		if(p == NULL) return -1;
		hasdst = 1;
		dstoff = stdoff + 3600;
		if(*p != '\0' && *p != ',') {
			p = parseoff(p, &dstoff);
			if(p == NULL) return -1;
		}
		if(*p == ',') {
			p = parserule(p + 1, &startrule);
			if(p == NULL || *p != ',') return -1;
			p = parserule(p + 1, &endrule);
			if(p == NULL || *p != '\0') return -1;
		} else if(*p == '\0') {
			memset(&startrule, 0, sizeof startrule);
			memset(&endrule, 0, sizeof endrule);
			startrule.month = 3;
			startrule.week	= 2;
			endrule.month	= 11;
			endrule.week	= 1;
			startrule.tod = endrule.tod = 2 * 3600L;
		} else
			return -1;
	}
	loaded	  = 2;
	tzname[0] = stdname;
	tzname[1] = hasdst ? dstname : stdname;
	timezone  = -stdoff;
	daylight  = hasdst;
	return 0;
}
static void loadtz(void) {
	const char* tz = getenv("TZ");
	char	    path[256];
	if(tz == NULL || *tz == '\0') {
		if(loadfile(TZDEFAULT) != 0) setutc();
		return;
	}
	if(*tz == ':') tz++;
	if(tz[0] == '/') {
		if(getuid() != geteuid() && (strncmp(tz, TZDIR "/", sizeof(TZDIR)) != 0 || strstr(tz, "..") != NULL)) {
			if(loadfile(TZDEFAULT) != 0) setutc();
			return;
		}
		if(loadfile(tz) == 0) return;
	} else if(strstr(tz, "..") == NULL) {
		snprintf(path, sizeof path, "%s/%s", TZDIR, tz);
		if(loadfile(path) == 0) return;
	}
	if(parseposix(tz) != 0) setutc();
}
void tzset(void) {
	const char* tz = getenv("TZ");
	free(cachedtz);
	cachedtz   = tz != NULL ? strdup(tz) : NULL;
	cachevalid = 1;
	loadtz();
}
static void ensuretz(void) {
	const char* tz = getenv("TZ");
	if(cachevalid && ((tz == NULL && cachedtz == NULL) || (tz != NULL && cachedtz != NULL && strcmp(tz, cachedtz) == 0))) return;
	tzset();
}
static long ruleinstant(const struct tzrule* r, int year, long gmtoffbefore) {
	static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	long		 days, z, era, doe, yoe;
	int		 i, dim, wday, mday;
	z    = (long)year - 1;
	era  = (z >= 0 ? z : z - 399) / 400;
	yoe  = z - era * 400;
	doe  = yoe * 365 + yoe / 4 - yoe / 100 + (153 * 10 + 2) / 5;
	days = era * 146097 + doe - 719468;
	if(r->julian == 1) {
		days += r->yday - 1;
		if(isleap(year) && r->yday > 59) days++;
	} else if(r->julian == 2)
		days += r->yday;
	else {
		for(i = 1; i < r->month; i++) {
			days += mdays[i - 1];
			if(i == 2 && isleap(year)) days++;
		}
		dim  = mdays[r->month - 1] + (r->month == 2 && isleap(year) ? 1 : 0);
		wday = (int)(((days % 7) + 7 + EPOCH_WDAY) % 7);
		mday = 1 + ((r->wday - wday + 7) % 7) + (r->week - 1) * 7;
		if(mday > dim) mday -= 7;
		days += mday - 1;
	}
	return days * SECSPERDAY + r->tod - gmtoffbefore;
}
void __tz_lookup(time_t t, long* gmtoff, int* isdst, char** abbr) {
	int	  i, idx;
	struct tm tm;
	long	  start, end;
	ensuretz();
	if(loaded == 2) {
		if(!hasdst) {
			*gmtoff = stdoff;
			*isdst	= 0;
			*abbr	= stdname;
			return;
		}
		gmtime_r(&t, &tm);
		start	= ruleinstant(&startrule, tm.tm_year + TM_YEAR_BASE, stdoff);
		end	= ruleinstant(&endrule, tm.tm_year + TM_YEAR_BASE, dstoff);
		*isdst	= start < end ? (t >= start && t < end) : (t >= start || t < end);
		*gmtoff = *isdst ? dstoff : stdoff;
		*abbr	= *isdst ? dstname : stdname;
		return;
	}
	idx = 0;
	if(ntrans > 0 && t < trans[0]) {
		for(i = 0; i < ntypes; i++)
			if(!types[i].isdst) {
				idx = i;
				break;
			}
	} else {
		for(i = 0; i < ntrans; i++) {
			if(t >= trans[i]) idx = transidx[i];
			else
				break;
		}
	}
	*gmtoff = types[idx].gmtoff;
	*isdst	= types[idx].isdst;
	*abbr	= chars + types[idx].abbrind;
}
