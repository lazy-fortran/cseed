#include <stdio.h>
#include <string.h>
#include <stdarg.h>
static long double g = -2.5L; long double a[2] = {1, 1e15L};
static long double f(long double x, int n, ...) { va_list l; va_start(l, n); while (n--) x += va_arg(l, long double); va_end(l); return x / 2; }
union v { long double l; double d; unsigned char c[16]; };
struct s { char c; long double l; };
int main(void) { int i; union v u; long double x = 0.1; struct s t = { 1, 3 }; float q = 3;
 printf("%d %d %d\n", (int)sizeof x, (int)sizeof(struct s), (int)sizeof(union v));
 u.l = g; for (i = 0; i < 10; i++) printf("%02x ", u.c[i]); u.l = a[1]; for (i = 0; i < 10; i++) printf("%02x ", u.c[i]);
 u.l = 0; for (i = 0; i < 10; i++) printf("%02x ", u.c[i]); u.l = 1/(x-x); for (i = 0; i < 10; i++) printf("%02x ", u.c[i]);
 u.l = 18446744073709551616.0L; printf("%g\n", (double)u.l); 
 printf("%.5Lf %g %d\n", f(1.5L, 2, g, (long double)3), (double)(x * 3), (int)(t.l + 0.5));
 x++; --x; x += q; x = -x; printf("%g %d %d %d\n", (double)x, x < 0, !x, x ? 1 : 2);
 { long double *p = &x; *p *= 2; p = a; p++; printf("%g %g\n", (double)*p, (double)x); }
 return 0; }
