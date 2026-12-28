/* Needs the C library, real numbers, and arguments of any number */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int compare(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

int main(void)
{
  int numbers[] = {5, 3, 9, 1};
  qsort(numbers, 4, sizeof numbers[0], compare);
  printf("GCC %s: %d %d %d %d, %.12f %Lg\n", __VERSION__, numbers[0], numbers[1], numbers[2], numbers[3], sqrt(2.0), 1.0L / 3);
  return 0;
}
