/*
 * Out-of-line ctype helpers derived from 4.4BSD-Lite2
 * lib/libc/locale/rune.c and isctype.c.
 */
#define _USE_CTYPE_CLIBRARY_ 1

#include <ctype.h>

int __istype(rune_t c, unsigned long f) {
	return ((((c & _CRMASK) ? ___runetype(c)
				: _CurrentRuneLocale->runetype[c]) &
		 f)
		    ? 1
		    : 0);
}

int __isctype(rune_t c, unsigned long f) {
	return ((((c & _CRMASK) ? 0
				: _DefaultRuneLocale.runetype[c]) &
		 f)
		    ? 1
		    : 0);
}
