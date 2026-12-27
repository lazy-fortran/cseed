/* aince and ai, ab and bC have the same hash value in first_stage.f90 */
void put_byte(int byte);
int aince;
int ai;
int ab;
int bC;
int main() {
  aince = 'a';
  ai = 'b';
  ab = 'c';
  bC = 'd';
  put_byte(aince);
  put_byte(ai);
  put_byte(ab);
  put_byte(bC);
  put_byte(10);
  return 0;
}
