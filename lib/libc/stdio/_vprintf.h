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
	int	   plus	  = 0;
	int	   space  = 0;
	int	   alt	  = 0;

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
			plus	    = 0;
			space	    = 0;
			alt	    = 0;

			while((c = format[++i]) != 0) {
				int brk = 0;

				switch(c) {
				case '-':
				{
					minus = 1;
					break;
				}
				case '+':
				{
					plus = 1;
					break;
				}
				case ' ':
				{
					space = 1;
					break;
				}
				case '#':
				{
					alt = 1;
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
				case 'L':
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
				case 'i':
				case 'u':
				case 'x':
				case 'X':
				case 'p':
				case 'o':
				case 'c':
				{
					long long	   n;
					unsigned long long mag;
					int		   s = 0;
					int		   b = (c == 'x' || c == 'X' || c == 'p') ? 16 : (c == 'o' ? 8 : 10);

					if(c == 'u' || c == 'x' || c == 'X' || c == 'p' || c == 'o') {
						if(strcmp(typespec, "l") == 0) {
							mag = va_arg(ap, unsigned long);
						} else if(strcmp(typespec, "ll") == 0) {
							mag = va_arg(ap, unsigned long long);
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

					switch(c) {
					case 'd':
					case 'i':
					case 'u':
					case 'x':
					case 'X':
					case 'p':
					case 'o':
					{
						unsigned long long div = 1;
						unsigned long long tmp;
						const char*	   prefix  = "";
						int		   plen	   = 0;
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

						if(s) {
							prefix = "-";
							plen   = 1;
						} else if((c == 'd' || c == 'i') && plus) {
							prefix = "+";
							plen   = 1;
						} else if((c == 'd' || c == 'i') && space) {
							prefix = " ";
							plen   = 1;
						}

						if(c == 'p') {
							prefix = "0x";
							plen   = 2;
						} else if((c == 'x' || c == 'X') && alt && mag != 0) {
							prefix = c == 'X' ? "0X" : "0x";
							plen   = 2;
						} else if(c == 'o' && alt && (mag != 0 || nodigit)) {
							prefix = "0";
							plen   = 1;
						}

						if(prec >= 0) {
							zpad = prec - len;
						} else if(zero && !minus) {
							zpad = width - len - plen;
						}

						if(zpad < 0) zpad = 0;

						pad = width - len - plen - zpad;
						if(pad < 0) pad = 0;

						if(!minus) {
							while(pad-- > 0) HELPER(' ');
						}

						for(j = 0; j < plen; j++) HELPER(prefix[j]);

						while(zpad-- > 0) HELPER('0');

						if(!nodigit) {
							while(div > 0) {
								char d = num[mag / div];

								if(c == 'X' && d >= 'a' && d <= 'f') d -= 32;

								HELPER(d);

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
				case 'e':
				case 'E':
				case 'g':
				case 'G':
				case 'a':
				case 'A':
				{
#ifdef _VPRINTF_NO_FLOAT
					if(strcmp(typespec, "L") == 0) {
						(void)va_arg(ap, long double);
					} else {
						(void)va_arg(ap, double);
					}
#else
					long double v;
					int	    is_nan = 0;
					int	    is_inf = 0;
					int	    neg	   = 0;
					int	    upper  = (c == 'F' || c == 'E' || c == 'G' || c == 'A');
					int	    mode;
					int	    fprec;
					int	    keep;
					int	    exp10      = 0;
					int	    nd	       = 0;
					int	    is_zero    = 0;
					int	    is_special = 0;
					int	    style_e    = 0;
					int	    is_g       = 0;
					int	    outlen     = 0;
					int	    outcap     = 768;
					char	    signch     = 0;
					char	    digits[520];
					char	    out[768];
					int	    k;

					if(strcmp(typespec, "L") == 0)
						v = va_arg(ap, long double);
					else
						v = (long double)va_arg(ap, double);

					if(v != v) {
						is_nan = 1;
					} else {
						if(strcmp(typespec, "L") == 0) {
							union {
								long double f;
								struct {
									unsigned long long m;
									unsigned short	   se;
								} i;
							} u;
							u.f = v;
							neg = (u.i.se >> 15) & 1;
							if((u.i.se & 0x7fff) == 0x7fff) is_inf = 1;
						} else {
							union {
								double		   f;
								unsigned long long i;
							} u;
							u.f = (double)v;
							neg = (int)((u.i >> 63) & 1);
							if(((u.i >> 52) & 0x7ff) == 0x7ff) is_inf = 1;
						}
					}
					if(!is_nan && !is_inf && neg) v = -v;

					if(is_nan || is_inf) {
						const char* w = is_nan ? (upper ? "NAN" : "nan")
								       : (upper ? "INF" : "inf");
						is_special    = 1;
						out[0]	      = w[0];
						out[1]	      = w[1];
						out[2]	      = w[2];
						outlen	      = 3;
					} else {
						if(c == 'f' || c == 'F') mode = 'f';
						else if(c == 'e' || c == 'E')
							mode = 'e';
						else if(c == 'g' || c == 'G') {
							mode = 'g';
							is_g = 1;
						} else
							mode = 'f';
						fprec = prec < 0 ? 6 : prec;
						if(fprec > 100) fprec = 100;
						is_zero = (v == 0.0L);
						if(!is_zero) {
							long double x	  = v;
							int	    guard = 0;
							while(x >= 10.0L && guard++ < 6000) {
								x /= 10.0L;
								exp10++;
							}
							guard = 0;
							while(x < 1.0L && x > 0.0L && guard++ < 6000) {
								x *= 10.0L;
								exp10--;
							}
							if(mode == 'f' && exp10 > 480) {
								mode  = 'e';
								fprec = 6;
							}
							if(mode == 'f') {
								keep = exp10 + fprec + 1;
								if(keep <= 0) {
									int	    first = 0;
									long double tx	  = x;
									if(tx >= 1.0L) first = (int)tx;
									if(keep == 0 && first >= 5) {
										digits[0] = 1;
										nd	  = 1;
										exp10	  = -fprec;
									} else {
										is_zero	  = 1;
										digits[0] = 0;
										nd	  = 1;
										exp10	  = 0;
									}
								} else {
									if(keep > (int)sizeof(digits) - 2) keep = (int)sizeof(digits) - 2;
									for(k = 0; k < keep; k++) {
										int d = (int)x;
										if(d < 0) d = 0;
										if(d > 9) d = 9;
										digits[k] = (char)d;
										x	  = (x - (long double)d) * 10.0L;
									}
									if((int)x >= 5) {
										int pos = keep - 1;
										while(pos >= 0 && digits[pos] == 9) {
											digits[pos] = 0;
											pos--;
										}
										if(pos >= 0) {
											digits[pos]++;
										} else {
											int q;
											exp10++;
											digits[0] = 1;
											for(q = 1; q < keep; q++) digits[q] = 0;
										}
									}
									nd = keep;
								}
							} else if(mode == 'e') {
								keep = fprec + 1;
								if(keep < 1) keep = 1;
								if(keep > (int)sizeof(digits) - 2) keep = (int)sizeof(digits) - 2;
								for(k = 0; k < keep; k++) {
									int d = (int)x;
									if(d < 0) d = 0;
									if(d > 9) d = 9;
									digits[k] = (char)d;
									x	  = (x - (long double)d) * 10.0L;
								}
								if((int)x >= 5) {
									int pos = keep - 1;
									while(pos >= 0 && digits[pos] == 9) {
										digits[pos] = 0;
										pos--;
									}
									if(pos >= 0) {
										digits[pos]++;
									} else {
										int q;
										exp10++;
										digits[0] = 1;
										for(q = 1; q < keep; q++) digits[q] = 0;
									}
								}
								nd = keep;
							} else {
								int P = fprec == 0 ? 1 : fprec;
								if(P < 1) P = 1;
								if(P > (int)sizeof(digits) - 2) P = (int)sizeof(digits) - 2;
								keep = P;
								for(k = 0; k < keep; k++) {
									int d = (int)x;
									if(d < 0) d = 0;
									if(d > 9) d = 9;
									digits[k] = (char)d;
									x	  = (x - (long double)d) * 10.0L;
								}
								if((int)x >= 5) {
									int pos = keep - 1;
									while(pos >= 0 && digits[pos] == 9) {
										digits[pos] = 0;
										pos--;
									}
									if(pos >= 0) {
										digits[pos]++;
									} else {
										int q;
										exp10++;
										digits[0] = 1;
										for(q = 1; q < keep; q++) digits[q] = 0;
									}
								}
								nd	= keep;
								style_e = (exp10 < -4 || exp10 >= P);
								fprec	= style_e ? (keep - 1) : (keep - 1 - exp10);
								if(fprec < 0) fprec = 0;
								mode = style_e ? 'e' : 'f';
							}
						} else {
							digits[0] = 0;
							nd	  = 1;
							exp10	  = 0;
							if(is_g) {
								int P = fprec == 0 ? 1 : fprec;
								if(P < 1) P = 1;
								if(P > 100) P = 100;
								mode  = 'f';
								fprec = P - 1;
							}
						}

						if(mode == 'f') {
							int p;
							if(is_zero) {
								out[outlen++] = '0';
							} else if(exp10 >= 0) {
								for(p = exp10; p >= 0; p--) {
									int idx = exp10 - p;
									int d	= (idx >= 0 && idx < nd) ? digits[idx] : 0;
									if(outlen < outcap) out[outlen++] = num[d];
								}
							} else {
								out[outlen++] = '0';
							}
							if(fprec > 0 || alt) out[outlen++] = '.';
							for(p = 1; p <= fprec; p++) {
								int idx = exp10 + p;
								int d	= (idx >= 0 && idx < nd) ? digits[idx] : 0;
								if(outlen < outcap) out[outlen++] = num[d];
							}
						} else {
							int p;
							int e;
							int fracdigits = fprec;
							if(is_zero) {
								out[outlen++] = '0';
								fracdigits    = fprec;
								digits[0]     = 0;
							} else {
								out[outlen++] = num[digits[0]];
							}
							if(fracdigits > 0 || alt) out[outlen++] = '.';
							for(p = 1; p <= fracdigits; p++) {
								int d = (!is_zero && p < nd) ? digits[p] : 0;
								if(outlen < outcap) out[outlen++] = num[d];
							}
							if(is_g && !alt) {
								while(outlen > 0 && out[outlen - 1] == '0') {
									if(outlen >= 2 && out[outlen - 2] == '.') break;
									if(outlen >= 2 && out[outlen - 2] == '1' && out[outlen - 1] == '0' && fracdigits == 0) break;
									outlen--;
								}
								if(outlen > 0 && out[outlen - 1] == '.') outlen--;
							}
							if(mode == 'e') {
								out[outlen++] = upper ? 'E' : 'e';
								e	      = exp10;
								if(e < 0) {
									out[outlen++] = '-';
									e	      = -e;
								} else {
									out[outlen++] = '+';
								}
								if(e >= 100) out[outlen++] = num[(e / 100) % 10];
								out[outlen++] = num[(e / 10) % 10];
								out[outlen++] = num[e % 10];
							}
						}
						if(is_g && mode == 'f' && !alt) {
							while(outlen > 1 && out[outlen - 1] == '0') {
								if(outlen >= 2 && out[outlen - 2] == '.') {
									outlen--;
									break;
								}
								outlen--;
							}
							if(outlen > 0 && out[outlen - 1] == '.') outlen--;
						}
					}

					if(neg) signch = '-';
					else if(plus)
						signch = '+';
					else if(space)
						signch = ' ';
					{
						int len	 = outlen + (signch != 0 ? 1 : 0);
						int pad	 = width - len;
						int zpad = 0;
						if(pad < 0) pad = 0;
						if(zero && !minus && !is_special) {
							zpad = pad;
							pad  = 0;
						}
						if(!minus) {
							while(pad-- > 0) HELPER(' ');
						}
						if(signch != 0) HELPER(signch);
						while(zpad-- > 0) HELPER('0');
						for(k = 0; k < outlen; k++) HELPER(out[k]);
						if(minus) {
							while(pad-- > 0) HELPER(' ');
						}
					}
#endif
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
