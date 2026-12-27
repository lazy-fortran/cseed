/* Everything that C1 knows */
/*/ This comment does not end at its beginning */
int get_byte();
void put_byte(int byte);

enum { SIZE = 100, FIRST = 3, SECOND, THIRD = SECOND };
enum { RED, GREEN };
int numbers[SIZE], line[20], total;
char letters[THIRD];
long factor;

int is_even(int n);

int is_odd(int n)
{
  if (n == 0) return 0;
  return is_even(n - 1);
}

int is_even(int n)
{
  if (n == 0) return 1; else return is_odd(n - 1);
}

void put_number(long n)
{
  if (n < 0) {
    put_byte('-');
    n = -n;
  }
  if (n > 9) put_number(n / 10);
  put_byte('0' + n % 10);
}

void put_text(int n, char s[n])
{
  int i;
  for (i = 0; i < n - 1; i = i + 1) put_byte(s[i]);
}

int sum(int first, int n, int a[n], int last)
{
  int i, s;
  s = 0;
  i = first;
  while (i < n && a[i] < last) {
    s = s + a[i];
    i = i + 1;
  }
  a[0] = 77;
  return s;
}

int touched(int result)
{
  total = total + 1;
  return result;
}

void show(int n)
{
  put_number(n);
  put_byte(' ');
}

int main()
{
  int c, i;
  int j, before;
  i = 0;
  c = get_byte();
  while (c >= 0 && c != '\n') {
    line[i] = c;
    i = i + 1;
    c = get_byte();
  }
  for (c = 0; c < i; c = c + 1)
    for (j = c + 1; j < i; j = j + 1)
      if (line[j] < line[c]) {
        before = line[c];
        line[c] = line[j];
        line[j] = before;
      }
  for (c = 0; c < i; c = c + 1) put_byte(line[c]);
  put_text(sizeof(" text\\\t\"\'\n"), " text\\\t\"\'\n");
  for (i = 0; i < SIZE; i = i + 1) numbers[i] = i * i - 50;
  show(sum(1, SIZE, numbers, 5000));
  show(numbers[0] + numbers[SIZE - 1]);
  show(-7 / 2);
  show(-7 % 3);
  show(7 - 2 - 1 + 2 * 3 << 2 + 1);
  show(1000 >> 3 & 15);
  show((3 < 4) + (4 < 4) + (4 <= 4) + (5 <= 4));
  show((3 > 4) + (4 > 4) + (4 >= 4) + (5 >= 4) + (3 >= 4));
  show((3 == 4) + (4 == 4) + (4 != 4) + (5 != 4) + !5 + !0);
  show(5 && 6 || 0);
  show(touched(0) && touched(1) || touched(7) || touched(1));
  show(total);
  show(1 || 0 && 0);
  show(is_even(10) + 10 * is_odd(10));
  show(SECOND + THIRD);
  show(GREEN * 10 + RED + '\0');
  factor = 3000000;
  factor = factor * factor;
  put_number(factor);
  letters[SECOND - 1] = 'a';
  letters[2] = letters[3] + 1;
  if (letters[2] == 'b') put_byte('b'); else put_byte('?');
  put_byte(10);
  return 0;
}
