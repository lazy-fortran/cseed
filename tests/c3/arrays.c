#include <stdio.h>
#include <string.h>
/* lengths that the program calculates, extern inline of GNU, wide texts, an array at the end of a struct */
extern inline int twice(int x) { return -1; }
int twice(int x) { return 2 * x; }
struct tail { char n; char text[]; };
static struct tail one = { 1, "first" }, two = { 2, "second one" };
static const int wide[] = L"wx";
static int sum(int n, int a[n]) { int i, s = 0; for (i = 0; i < n; i++) s += a[i]; return s; }
static int squares(int n)
{
  int a[n], i;
  char b[2 * n], *c = b;
  for (i = 0; i < n; i++) { a[i] = i * i; b[2 * i] = 'a' + i; b[2 * i + 1] = 0; }
  return sum(n, a) + strlen(c + 2) + (&a[3] - a);
}
#define K(a) #a
int main(void)
{
  printf("%d %d %d\n", squares(5), squares(20), twice(4));
  printf("%s %s %d %d\n", one.text, two.text, (int)(sizeof wide / sizeof *wide), wide[1]);
  printf("%s %d\n", K(K(1)), __builtin_constant_p(3) + __builtin_constant_p(one.n));
  return 0;
}
