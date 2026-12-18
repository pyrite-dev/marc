#ifndef __WCTYPE_H__
#define __WCTYPE_H__

#include <sys/cdefs.h>
#include <wchar.h>

typedef unsigned long wctype_t;
typedef int	      wctrans_t;

__BEGIN_EXTERN_C__

int	  iswalnum(wint_t wc);
int	  iswalpha(wint_t wc);
int	  iswblank(wint_t wc);
int	  iswcntrl(wint_t wc);
int	  iswdigit(wint_t wc);
int	  iswgraph(wint_t wc);
int	  iswlower(wint_t wc);
int	  iswprint(wint_t wc);
int	  iswpunct(wint_t wc);
int	  iswspace(wint_t wc);
int	  iswupper(wint_t wc);
int	  iswxdigit(wint_t wc);
int	  iswctype(wint_t wc, wctype_t type);
wctype_t  wctype(const char* name);
wint_t	  towlower(wint_t wc);
wint_t	  towupper(wint_t wc);
wint_t	  towctrans(wint_t wc, wctrans_t trans);
wctrans_t wctrans(const char* name);

__END_EXTERN_C__

#endif
