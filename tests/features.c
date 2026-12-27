int get_byte();
void put_byte(int byte);

enum { SIZE = 100, FIRST = 3, SECOND };
struct pair { int number; char letter; int *list; };
struct pair pairs[4];
int numbers[SIZE];
char line[20];

void put_number(long n)
{
  if (n < 0) {
    put_byte('-');
    n = -n;
  }
  if (n > 9) put_number(n / 10);
  put_byte('0' + n % 10);
}

void put_text(char *text)
{
  int i;
  for (i = 0; text[i] != 0; i = i + 1) put_byte(text[i]);
}

int sum(int n, int *a)
{
  int i, s;
  s = 0;
  for (i = 0; i < n; i = i + 1) s = s + a[i];
  return s;
}

int main()
{
  int i, j, length;
  length = 0;
  while ((i = get_byte()) >= 0) {
    if (i == 10) break;
    line[length] = i;
    length = length + 1;
  }
  for (i = 0; i < length; i = i + 1)
    for (j = i + 1; j < length; j = j + 1)
      if (line[j] < line[i]) {
        int before;
        before = line[i];
        line[i] = line[j];
        line[j] = before;
      }
  line[length] = 0;
  put_text(line);
  put_byte(10);
  for (i = 0; i < SIZE; i = i + 1) numbers[i] = i * i - 50;
  put_number(sum(SIZE, numbers));
  put_byte(' ');
  put_number(-7 / 2);
  put_number(-7 % 3);
  put_number(1 << 20 | 5 ^ 1 & 3);
  put_byte(' ');
  pairs[SECOND - 1].number = 12;
  pairs[FIRST].letter = 'z';
  pairs[FIRST].list = numbers;
  put_number(pairs[3].number + pairs[3].list[10]);
  put_byte(pairs[3].letter);
  put_number(sizeof(struct pair));
  switch (length) {
  case 0:
    put_text("empty");
    break;
  case 7:
    put_text(" seven\n");
  default:
    put_text("and on");
  }
  put_number(3000000000 * 3);
  put_number(length > 3 && length < 5 || !length);
  put_byte(10);
  return 0;
}
