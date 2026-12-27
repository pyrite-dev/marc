#include "misc.h"
#include "os.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#ifndef RGB_TXT
#define RGB_TXT "/usr/X11/lib/rgb.txt"
#endif

static int
eqnocase(char* a, char* b, int len) {
	int i;
	for(i = 0; i < len; i++) {
		if(!b[i]) return 0;
		if(tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
			return 0;
	}
	return b[len] == '\0';
}

int OsLookupColor(int screen, char* name, unsigned len, unsigned short* pred,
		  unsigned short* pgreen, unsigned short* pblue) {
	FILE* f;
	char  line[256], cname[128];
	int   r, g, b;
	(void)screen;
	f = fopen(RGB_TXT, "r");
	if(!f) return 0;
	while(fgets(line, sizeof(line), f)) {
		if(sscanf(line, "%d %d %d %127[^\n]", &r, &g, &b, cname) != 4)
			continue;
		/* trim trailing spaces */
		{
			int n = strlen(cname);
			while(n > 0 && (cname[n - 1] == ' ' || cname[n - 1] == '\t'))
				cname[--n] = '\0';
		}
		if(eqnocase(name, cname, (int)len)) {
			*pred	= (unsigned short)(r * 257);
			*pgreen = (unsigned short)(g * 257);
			*pblue	= (unsigned short)(b * 257);
			fclose(f);
			return 1;
		}
	}
	fclose(f);
	return 0;
}

int fs_register_fpe_functions(void) {
	return 0;
}

void SpeedoRegisterFontFileFunctions(void) {
}

int snfReadFont(struct _Font* pFont, FILE* file, int bit, int byte, int glyph, int scan) {
	(void)pFont;
	(void)file;
	(void)bit;
	(void)byte;
	(void)glyph;
	(void)scan;
	return -1;
}

int snfReadFontInfo(struct _FontInfo* pFontInfo, FILE* file) {
	(void)pFontInfo;
	(void)file;
	return -1;
}

void OsInitColors(void) {
}

static long marcLastInput;

void SetTimeSinceLastInputEvent(void) {
	marcLastInput = GetTimeInMillis();
}

long TimeSinceLastInputEvent(void) {
	return GetTimeInMillis() - marcLastInput;
}

int ffs(int i) {
	int n;
	if(i == 0) return 0;
	for(n = 1; (i & 1) == 0; n++) i >>= 1;
	return n;
}
