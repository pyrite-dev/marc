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
	const char num[]  = "0123456789abcdef";
	int	   r	  = 0;
	int	   minus  = 0;
	int	   zero	  = 0;
	int	   width  = 0;
	int	   wdig	  = 0;
	int	   prec	  = -1;
	int	   inprec = 0;

	for(i = 0; format[i] != 0; i++) {
		if(format[i] == '%') {
			char c;

			typespec[0] = 0;
			minus	    = 0;
			zero	    = 0;
			width	    = 0;
			wdig	    = 0;
			prec	    = -1;
			inprec	    = 0;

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
					int v = va_arg(ap, int);

					if(inprec) {
						prec = v < 0 ? -1 : v;
					} else if(v < 0) {
						minus = 1;
						width = -v;
					} else {
						width = v;
					}

					break;
				}
				case '.':
				{
					inprec = 1;
					prec   = 0;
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
					int   pad;

					if(v == NULL) v = "(null)";

					for(l = 0; (prec < 0 || l < prec) && v[l] != 0; l++);

					pad = width - l;

					if(pad < 0) pad = 0;

					if(!minus) {
						while(pad-- > 0) HELPER(' ');
					}

					for(j = 0; j < l; j++) HELPER(v[j]);

					if(minus) {
						while(pad-- > 0) HELPER(' ');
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
						int		   len	   = 1;
						int		   pad	   = 0;
						int		   zpad	   = 0;
						int		   nodigit = 0;

						/* %.0 of zero prints no digits. */
						if(prec == 0 && mag == 0 && c != 'p') {
							nodigit = 1;
							len	= 0;
						}

						while(mag / div >= (unsigned long long)b) div *= b;

						for(tmp = mag; tmp >= (unsigned long long)b; tmp /= b) len++;

						if(nodigit) len = 0;

						if(prec >= 0) {
							zpad = prec - len;
						} else if(zero && !minus) {
							zpad = width - len - (c == 'p' ? 0 : s);
						}

						if(zpad < 0) zpad = 0;

						if(!(zero && !minus && prec < 0)) {
							pad = width - len - zpad - (c == 'p' ? 0 : s);
						}

						if(pad < 0) pad = 0;

						if(!minus) {
							while(pad-- > 0) HELPER(' ');
						}

						if(s) HELPER('-');

						while(zpad-- > 0) HELPER('0');

						if(!nodigit) {
							while(div > 0) {
								HELPER(num[mag / div]);

								mag %= div;
								div /= b;
							}
						}

						if(minus) {
							while(pad-- > 0) HELPER(' ');
						}
						break;
					}
					case 'c':
					{
						int pad = width - 1;

						if(pad < 0) pad = 0;

						if(!minus) {
							while(pad-- > 0) HELPER(' ');
						}

						HELPER((char)n);

						if(minus) {
							while(pad-- > 0) HELPER(' ');
						}
						break;
					}
					}

					brk = 1;
					break;
				}
				case 'f':
				case 'F':
				{
#ifdef _VPRINTF_NO_FLOAT
					(void)va_arg(ap, double);
#else
					double	    v	  = va_arg(ap, double);
					int	    s	  = 0;
					int	    fprec = prec < 0 ? 6 : prec;
					int	    len;
					int	    pad;
					int	    zpad  = 0;
					int	    trail = 0;
					int	    bl	  = 0;
					char	    buf[24];
					double	    av;
					double	    frac = 0;
					const char* word = NULL;

					if(v != v) {
						word = "nan";
					} else {
						if(v < 0) {
							s = 1;
							v = -v;
						}

						av = v;

						if(av != 0 && av / 2 == av) {
							word = "inf";
						} else {
							double		   scale = 1;
							unsigned long long mag;
							int		   k;

							for(k = 0; k < fprec; k++) scale *= 10;

							/* Round half up. */
							av += 0.5 / scale;

							while(av >= 1e19) {
								av /= 10;
								trail++;
							}

							mag = (unsigned long long)av;

							if(trail == 0) frac = av - (double)mag;

							if(mag == 0) buf[bl++] = '0';

							while(mag > 0) {
								buf[bl++] = num[mag % 10];
								mag /= 10;
							}
						}
					}

					if(word != NULL) {
						len = s + 3;
					} else {
						len = s + bl + trail + (fprec > 0 ? fprec + 1 : 0);
					}

					pad = width - len;

					if(pad < 0) pad = 0;

					if(zero && !minus && word == NULL) {
						zpad = pad;
						pad  = 0;
					}

					if(!minus) {
						while(pad-- > 0) HELPER(' ');
					}

					if(s) HELPER('-');

					while(zpad-- > 0) HELPER('0');

					if(word != NULL) {
						for(j = 0; word[j] != 0; j++) HELPER(word[j]);
					} else {
						int k;

						for(j = bl - 1; j >= 0; j--) HELPER(buf[j]);

						while(trail-- > 0) HELPER('0');

						if(fprec > 0) {
							HELPER('.');

							for(k = 0; k < fprec; k++) {
								int d;

								frac *= 10;
								d = (int)frac;

								if(d > 9) d = 9;
								if(d < 0) d = 0;

								HELPER(num[d]);
								frac -= d;
							}
						}
					}

					if(minus) {
						while(pad-- > 0) HELPER(' ');
					}
#endif
					brk = 1;
					break;
				}
				case 'e':
				case 'E':
				case 'g':
				case 'G':
				case 'a':
				case 'A':
				{
					/* TODO */
					(void)va_arg(ap, double);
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
				{
					int d = c - '0';

					if(inprec) {
						if(prec < 100000) prec = prec * 10 + d;
					} else if(c == '0' && !wdig) {
						zero = 1;
					} else {
						wdig = 1;

						if(width < 100000) width = width * 10 + d;
					}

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
