#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>

#include <sys/types.h>

#ifdef ARG1
#define ARG1CALL ARG1,
#else
#define ARG1CALL
#endif
#ifdef ARG2
#define ARG2CALL ARG2,
#else
#define ARG2CALL
#endif

static void helper(
#ifdef ARG1
    ARG1TYPE ARG1,
#endif
#ifdef ARG2
    ARG2TYPE ARG2,
#endif
    char c);

#define HELPER(x) \
	{ \
		helper(ARG1CALL ARG2CALL(x)); \
		r++; \
	}

#ifdef STATIC
static
#endif
    int
    FUNCNAME(
#ifdef ARG1
	ARG1TYPE ARG1,
#endif
#ifdef ARG2
	ARG2TYPE ARG2,
#endif
	const char* format, va_list ap) {
	int	   i;
	int	   j;
	char	   typespec[32];
	char	   typearg[32];
	const char num[]  = "0123456789abcdef";
	int	   r	  = 0;
	int	   minus  = 0;
	int	   star	  = 0;
	int	   swidth = 0;

	for(i = 0; format[i] != 0; i++) {
		if(format[i] == '%') {
			char c;

			typespec[0] = 0;
			typearg[0]  = 0;
			minus	    = 0;
			star	    = 0;
			swidth	    = 0;

			while((c = format[++i]) != 0) {
				int brk = 0;

				switch(c) {
				case '-':
				{
					minus = 1;
					break;
				}
				case '*':
				{
					star   = 1;
					swidth = va_arg(ap, int);

					if(swidth < 0) {
						minus  = 1;
						swidth = -swidth;
					}

					break;
				}
				case 'z':
				case 't':
					/* size_t/ptrdiff_t are long. */
					c = 'l';
					/* FALLTHROUGH */
				case 'l':
				{
					int l = strlen(typespec);

					if(l == (sizeof(typespec) - 1)) break;

					typespec[l]	= c;
					typespec[l + 1] = 0;

					break;
				}
				case 'j':
				case 'q':
				{
					int l = strlen(typespec);

					/* intmax_t/quad are long long. */

					if(l == (sizeof(typespec) - 1)) break;

					typespec[l]	= 'l';
					typespec[l + 1] = 0;

					if(l + 1 == (sizeof(typespec) - 1)) break;

					typespec[l + 1] = 'l';
					typespec[l + 2] = 0;

					break;
				}
				case 's':
				{
					char* v = va_arg(ap, char*);
					int   l;
					int   w;

					if(v == NULL) v = "(null)";

					w = star ? swidth : atoi(typearg);
					l = w - strlen(v);

					if(l < 0) l = 0;

					if(!minus) {
						int k = l;

						while(k-- > 0) {
							HELPER(' ');
						}
					}

					for(j = 0; v[j] != 0; j++) HELPER(v[j]);

					if(minus) {
						while(l-- > 0) {
							HELPER(' ');
						}
					}

					brk = 1;
					break;
				}
				case 'd':
				case 'u':
				case 'x':
				case 'p':
				case 'o':
				case 'c':
				{
					long long	   n;
					unsigned long long mag;
					int		   s = 0;
					int		   b = (c == 'x' || c == 'p') ? 16 : (c == 'o' ? 8 : 10);

					if(c == 'u' || c == 'x' || c == 'p' || c == 'o') {
						if(strcmp(typespec, "l") == 0) {
							mag = va_arg(ap, unsigned long);
						} else if(strcmp(typespec, "ll") == 0) {
							mag = va_arg(ap, unsigned long long);
						} else if(strcmp(typespec, "p") == 0) {
							mag = va_arg(ap, paddr_t);
						} else {
							mag = va_arg(ap, unsigned int);
						}
					} else {
						if(strcmp(typespec, "l") == 0) {
							n = va_arg(ap, long);
						} else if(strcmp(typespec, "ll") == 0) {
							n = va_arg(ap, long long);
						} else {
							n = va_arg(ap, int);
						}

						s = n < 0 ? 1 : 0;

						mag = s ? (unsigned long long)(-(n + 1)) + 1 : (unsigned long long)n;
					}

					if(c == 'p') {
						HELPER('0');
						HELPER('x');
					}

					switch(c) {
					case 'd':
					case 'u':
					case 'x':
					case 'p':
					case 'o':
					{
						unsigned long long div = 1;
						unsigned long long tmp;
						int		   len	= 1;
						int		   pad	= 0;
						char		   fill = ' ';

						while(mag / div >= (unsigned long long)b) div *= b;

						for(tmp = mag; tmp >= (unsigned long long)b; tmp /= b) len++;

						if(star) {
							pad = swidth - len - s;
						} else if(typearg[0] == '.') {
							fill = '0';
							pad  = atoi(typearg + 1) - len;
						} else if(typearg[0] != 0) {
							if(typearg[0] == '0') fill = '0';

							pad = atoi(typearg) - len - s;
						}

						if(pad < 0) pad = 0;

						if(fill == ' ' && !minus) {
							while(pad-- > 0) HELPER(' ');
						}

						if(s) HELPER('-');

						if(fill != ' ') {
							while(pad-- > 0) HELPER(fill);
						}

						while(div > 0) {
							HELPER(num[mag / div]);

							mag %= div;
							div /= b;
						}

						if(minus) {
							while(pad-- > 0) HELPER(' ');
						}
						break;
					}
					case 'c':
					{
						HELPER((char)n);
						break;
					}
					}

					brk = 1;
					break;
				}
				case '0':
				case '1':
				case '2':
				case '3':
				case '4':
				case '5':
				case '6':
				case '7':
				case '8':
				case '9':
				case '.':
				{
					int l = strlen(typearg);

					if(l == (sizeof(typearg) - 1)) break;

					typearg[l]     = c;
					typearg[l + 1] = 0;

					break;
				}
				case '%':
				{
					HELPER('%');
					brk = 1;
					break;
				}
				default:
				{
					if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
						brk = 1;
					break;
				}
				}

				if(brk) break;
			}

			if(format[i] == 0) break;
		} else {
			HELPER(format[i]);
		}
	}

	return r;
}

#undef HELPER
#undef ARG2CALL
#undef ARG1CALL
