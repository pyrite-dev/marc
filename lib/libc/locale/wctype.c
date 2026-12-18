#include <wctype.h>
#include <ctype.h>
#include <string.h>

int iswalnum(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _A | _D);
}
int iswalpha(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _A);
}
int iswblank(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _B);
}
int iswcntrl(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _C);
}
int iswdigit(wint_t wc) {
	return wc != WEOF && __isctype((rune_t)wc, _D);
}
int iswgraph(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _G);
}
int iswlower(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _L);
}
int iswprint(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _R);
}
int iswpunct(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _P);
}
int iswspace(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _S);
}
int iswupper(wint_t wc) {
	return wc != WEOF && __istype((rune_t)wc, _U);
}
int iswxdigit(wint_t wc) {
	return wc != WEOF && __isctype((rune_t)wc, _X);
}

wctype_t wctype(const char* name) {
	static const struct {
		const char*   name;
		unsigned long mask;
	} tab[] = {
	    {"alnum", _A | _D}, {"alpha", _A}, {"blank", _B}, {"cntrl", _C}, {"digit", _D}, {"graph", _G}, {"lower", _L}, {"print", _R}, {"punct", _P}, {"space", _S}, {"upper", _U}, {"xdigit", _X}, {NULL, 0}};
	int i;
	if(name == NULL) return 0;
	for(i = 0; tab[i].name != NULL; i++)
		if(strcmp(name, tab[i].name) == 0) return (wctype_t)tab[i].mask;
	return 0;
}

int iswctype(wint_t wc, wctype_t type) {
	if(wc == WEOF || type == 0) return 0;
	return __istype((rune_t)wc, (unsigned long)type);
}

wint_t towlower(wint_t wc) {
	if(wc == WEOF) return WEOF;
	return (wint_t)tolower((rune_t)wc);
}

wint_t towupper(wint_t wc) {
	if(wc == WEOF) return WEOF;
	return (wint_t)toupper((rune_t)wc);
}

wctrans_t wctrans(const char* name) {
	if(name == NULL) return 0;
	if(strcmp(name, "tolower") == 0) return 1;
	if(strcmp(name, "toupper") == 0) return 2;
	return 0;
}

wint_t towctrans(wint_t wc, wctrans_t trans) {
	if(trans == 1) return towlower(wc);
	if(trans == 2) return towupper(wc);
	return wc;
}
