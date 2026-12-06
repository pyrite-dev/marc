#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <ctype.h>

#ifdef STATIC
static
#endif
    int
    FUNCNAME(ARG1TYPE ARG1, const char* format, va_list ap) {
	int  assigned = 0;
	int  convdone = 0;
	long total    = 0;
	long width;
	long rem;
	char tok[256];
	int  tlen;
	int  c;
	int  i;

#define GETC() (c = in_getc(ARG1))
#define TAKE() \
	{ \
		total++; \
		GETC(); \
	}
#define TOKTAKE() \
	{ \
		if(tlen < (int)sizeof(tok) - 1) tok[tlen++] = (char)c; \
		total++; \
		if(rem > 0) rem--; \
		GETC(); \
	}
#define ISDIGBASE(ch, b) \
	(((ch) >= '0' && (ch) <= '9' && (ch) - '0' < (b)) || \
	 ((b) == 16 && (((ch) >= 'a' && (ch) <= 'f') || ((ch) >= 'A' && (ch) <= 'F'))))

	GETC();

	for(i = 0; format[i] != 0; i++) {
		if(isspace((unsigned char)format[i])) {
			while(format[i] != 0 && isspace((unsigned char)format[i])) i++;

			i--;

			while(c != EOF && isspace(c)) TAKE();

			continue;
		}

		if(format[i] != '%') {
			if(c == EOF) goto input_fail;
			if(c != (unsigned char)format[i]) goto match_fail;

			TAKE();

			continue;
		}

		{
			int  suppress = 0;
			int  len      = 0; /* 1 hh, 2 h, 3 l, 4 ll, 5 L */
			char conv;

			i++;

			if(format[i] == '%') {
				if(c == EOF) goto input_fail;
				if(c != '%') goto match_fail;

				TAKE();

				continue;
			}

			if(format[i] == '*') {
				suppress = 1;
				i++;
			}

			width = -1;

			if(isdigit((unsigned char)format[i])) {
				width = 0;

				while(isdigit((unsigned char)format[i])) {
					width = width * 10 + (format[i] - '0');
					i++;
				}
			}

			if(format[i] == 'h') {
				i++;

				if(format[i] == 'h') {
					len = 1;
					i++;
				} else {
					len = 2;
				}
			} else if(format[i] == 'l') {
				i++;

				if(format[i] == 'l') {
					len = 4;
					i++;
				} else {
					len = 3;
				}
			} else if(format[i] == 'q') {
				len = 4;
				i++;
			} else if(format[i] == 'L') {
				len = 5;
				i++;
			}

			conv = format[i];

			if(conv == 0) break;

			if(conv == 'n') {
				if(!suppress) {
					switch(len) {
					case 1:
					{
						signed char* p = va_arg(ap, signed char*);
						*p	       = (signed char)total;
						break;
					}
					case 2:
					{
						short* p = va_arg(ap, short*);
						*p	 = (short)total;
						break;
					}
					case 3:
					{
						long* p = va_arg(ap, long*);
						*p	= (long)total;
						break;
					}
					case 4:
					case 5:
					{
						long long* p = va_arg(ap, long long*);
						*p	     = total;
						break;
					}
					default:
					{
						int* p = va_arg(ap, int*);
						*p     = (int)total;
						break;
					}
					}
				}

				continue;
			}

			if(conv != 'c' && conv != '[') {
				while(c != EOF && isspace(c)) TAKE();
			}

			switch(conv) {
			case 'c':
			{
				char* dst  = NULL;
				long  want = width < 0 ? 1 : width;
				long  n	   = 0;

				if(!suppress) dst = va_arg(ap, char*);

				while(n < want && c != EOF) {
					if(dst != NULL) dst[n] = (char)c;

					n++;
					TAKE();
				}

				if(n == 0) goto input_fail;

				convdone++;
				if(!suppress) assigned++;

				break;
			}
			case 's':
			{
				char* dst = NULL;
				long  n	  = 0;

				if(c == EOF) goto input_fail;
				if(!suppress) dst = va_arg(ap, char*);

				while(c != EOF && !isspace(c) && (width < 0 || n < width)) {
					if(dst != NULL) dst[n] = (char)c;

					n++;
					TAKE();
				}

				if(dst != NULL) dst[n] = 0;

				convdone++;
				if(!suppress) assigned++;

				break;
			}
			case '[':
			{
				unsigned char tab[256];
				char*	      dst    = NULL;
				long	      n	     = 0;
				int	      negate = 0;
				int	      j;

				memset(tab, 0, sizeof(tab));

				i++;

				if(format[i] == '^') {
					negate = 1;
					i++;
				}

				tlen = 0;

				if(format[i] == ']') {
					tok[tlen++] = ']';
					i++;
				}

				while(format[i] != 0 && format[i] != ']') {
					if(tlen < (int)sizeof(tok) - 1) tok[tlen++] = format[i];

					i++;
				}

				for(j = 0; j < tlen; j++) {
					if(j + 2 < tlen && tok[j + 1] == '-') {
						int lo = (unsigned char)tok[j];
						int hi = (unsigned char)tok[j + 2];
						int k;

						if(lo > hi) {
							int t = lo;
							lo    = hi;
							hi    = t;
						}

						for(k = lo; k <= hi; k++) tab[k] = 1;

						j += 2;
					} else {
						tab[(unsigned char)tok[j]] = 1;
					}
				}

				if(negate) {
					for(j = 0; j < 256; j++) tab[j] = !tab[j];
				}

				if(!suppress) dst = va_arg(ap, char*);

				while(c != EOF && (width < 0 || n < width) && tab[(unsigned char)c]) {
					if(dst != NULL) dst[n] = (char)c;

					n++;
					TAKE();
				}

				if(n == 0) {
					if(c == EOF) goto input_fail;

					goto match_fail;
				}

				if(dst != NULL) dst[n] = 0;

				convdone++;
				if(!suppress) assigned++;

				break;
			}
			case 'd':
			case 'i':
			case 'o':
			case 'u':
			case 'x':
			case 'X':
			case 'p':
			{
				int base;
				int neg	 = 0;
				int ndig = 0;

				tlen = 0;
				rem  = width;

				if(c == EOF) goto input_fail;

				if(conv == 'd' || conv == 'u') base = 10;
				else if(conv == 'o')
					base = 8;
				else if(conv == 'i')
					base = 0;
				else
					base = 16;

				if((c == '+' || c == '-') && rem != 0) {
					if(c == '-') neg = 1;

					TOKTAKE();
				}

				if(base == 0) {
					if(c == '0' && rem != 0) {
						TOKTAKE();
						ndig = 1;

						if((c == 'x' || c == 'X') && rem != 0) {
							TOKTAKE();
							base = 16;
							ndig = 0;
						} else {
							base = 8;
						}
					} else if(c >= '1' && c <= '9') {
						base = 10;
					} else {
						goto match_fail;
					}
				} else if(base == 16) {
					if(c == '0' && rem != 0) {
						TOKTAKE();
						ndig = 1;

						if((c == 'x' || c == 'X') && rem != 0) {
							TOKTAKE();
							ndig = 0;
						}
					}
				}

				while(c != EOF && rem != 0 && ISDIGBASE(c, base)) {
					TOKTAKE();
					ndig++;
				}

				if(ndig == 0) {
					if(tlen >= 2 && (tok[tlen - 1] == 'x' || tok[tlen - 1] == 'X') && tok[tlen - 2] == '0') {
						/* value 0 */
					} else if(c == EOF) {
						goto input_fail;
					} else {
						goto match_fail;
					}
				}

				tok[tlen] = 0;

				if(!suppress) {
					if(conv == 'd' || conv == 'i') {
						long long v = strtoll(tok, NULL, base);

						switch(len) {
						case 1:
						{
							signed char* p = va_arg(ap, signed char*);
							*p	       = (signed char)v;
							break;
						}
						case 2:
						{
							short* p = va_arg(ap, short*);
							*p	 = (short)v;
							break;
						}
						case 3:
						{
							long* p = va_arg(ap, long*);
							*p	= (long)v;
							break;
						}
						case 4:
						case 5:
						{
							long long* p = va_arg(ap, long long*);
							*p	     = v;
							break;
						}
						default:
						{
							int* p = va_arg(ap, int*);
							*p     = (int)v;
							break;
						}
						}
					} else {
						const char*	   s = tok;
						unsigned long long mag;

						if(*s == '+' || *s == '-') s++;

						mag = strtoull(s, NULL, base);

						if(neg) mag = 0ULL - mag;

						if(conv == 'p') {
							void** p = va_arg(ap, void**);
							*p	 = (void*)(paddr_t)mag;
						} else {
							switch(len) {
							case 1:
							{
								unsigned char* p = va_arg(ap, unsigned char*);
								*p		 = (unsigned char)mag;
								break;
							}
							case 2:
							{
								unsigned short* p = va_arg(ap, unsigned short*);
								*p		  = (unsigned short)mag;
								break;
							}
							case 3:
							{
								unsigned long* p = va_arg(ap, unsigned long*);
								*p		 = (unsigned long)mag;
								break;
							}
							case 4:
							case 5:
							{
								unsigned long long* p = va_arg(ap, unsigned long long*);
								*p		      = mag;
								break;
							}
							default:
							{
								unsigned int* p = va_arg(ap, unsigned int*);
								*p		= (unsigned int)mag;
								break;
							}
							}
						}
					}

					assigned++;
				}

				convdone++;

				break;
			}
			default:
				goto match_fail;
			}
		}
	}

	if(c != EOF) in_ungetc(ARG1, c);

	return assigned;

input_fail:
	if(c != EOF) in_ungetc(ARG1, c);

	return (assigned == 0 && convdone == 0) ? EOF : assigned;

match_fail:
	if(c != EOF) in_ungetc(ARG1, c);

	return assigned;
}

#undef ISDIGBASE
#undef TOKTAKE
#undef TAKE
#undef GETC
