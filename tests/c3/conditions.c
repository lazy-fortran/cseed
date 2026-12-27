#include <stdio.h>
/* the value of conditions, which every operator decides */
#define EIGHT 8
int main(void)
{
#if EIGHT == 4 || 8 != 8 || 3 > 5 || 5 < 3 || 5 <= 4 || 4 >= 5
  puts("wrong");
#elif 1 - 1 || 7 & 8 || 6 ^ 6 || !1 || ~0 != -1
  puts("wrong");
#elif 7 / 2 != 3 || -7 % 3 != -1 || 1 << 3 != EIGHT || -8 >> 1 != -4
  puts("wrong");
#elif 0xffffffffffffffffu < 1 || -1 > 0u != 1 || (2 ? 3 : 4) != 3 || 'a' != 97
  puts("wrong");
#elif defined EIGHT && !defined(NINE) && NINE == 0 && 0x7fffffff + 1 > 0
  puts("right");
#endif
  return 0;
}
