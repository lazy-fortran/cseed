/* Joins files where only programs of the chain exist: the input becomes the output */
int get_byte();
void put_byte(int byte);

int main()
{
  int c;
  c = get_byte();
  while (c >= 0) {
    put_byte(c);
    c = get_byte();
  }
  return 0;
}
