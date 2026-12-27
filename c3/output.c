/* Output. The translated program: t6 = global variables, t7 = frame, values in t0, right side of an operator in t1. t2 to t5 for steps
   between them. A value stands in all 64 bits: numbers with sign are filled with the sign, others with zeros. Real numbers are always
   64 bits long. The last argument is pushed first, each in 8 bytes or more. The last instruction is held back, since the next one may replace it. */

enum { I_SET = 1, I_COPY, I_MULTIPLY, I_DIVIDE, I_REMAINDER, I_ADD, I_SUBTRACT, I_LEFT, I_RIGHT, I_AND, I_XOR, I_OR,
       I_LESS, I_GREATER, I_LESS_EQUAL, I_GREATER_EQUAL, I_EQUAL, I_NOT_EQUAL,
       I_RIGHT_SIGNED, I_ADD_NUMBER, I_LOAD8, I_LOAD32, I_LOAD64, I_STORE8, I_STORE32, I_STORE64,
       I_PUSH, I_POP, I_EXTEND, I_STACK, I_CALL_REGISTER, I_RESERVE, I_DROP, I_ADDRESS, I_CALL };

int quiet;                             /* > 0: nothing is written */
int held, h_a, h_b, emitted, labels;
long h_n;

void out_register(int r)
{
  out(sizeof(" t"), " t");
  put_byte('0' + r);
}

void out_object(int o)
{
  if (o_kind[o] == O_TEXT) {
    out(sizeof("d"), "d");
    out_digits(o, 28);
    return;
  }
  if (o_kind[o] == O_FUNCTION) out(sizeof("f_"), "f_"); else out(sizeof("g_"), "g_");
  out_name(o_name[o]);
  if (o_static[o]) {
    put_byte('.');
    out_digits(o, 28);
  }
}

void out_word(int number, int n, char s[n])     /* the word with this number in a text, each has a blank behind it */
{
  int i;
  i = 0;
  while (number > 1) {
    if (s[i] == ' ') number = number - 1;
    i = i + 1;
  }
  while (s[i] != ' ') {
    put_byte(s[i]);
    i = i + 1;
  }
}

void out_comparison(int op)
{
  if (op == I_EQUAL || op == I_NOT_EQUAL) out(sizeof("equal t0 t1"), "equal t0 t1");
  if (op == I_LESS || op == I_GREATER_EQUAL) out(sizeof("less t0 t1"), "less t0 t1");
  if (op == I_LESS_EQUAL || op == I_GREATER) out(sizeof("less_equal t0 t1"), "less_equal t0 t1");
  if (op == I_NOT_EQUAL || op == I_GREATER || op == I_GREATER_EQUAL) out(sizeof("\nset t1 1\nxor t0 t1"), "\nset t1 1\nxor t0 t1");
}

int is_comparison(int op)
{
  return op >= I_LESS && op <= I_NOT_EQUAL;
}

void flush()
{
  int op;
  op = held;
  held = 0;
  if (op == 0) return;
  if (is_comparison(op)) {
    out_comparison(op);
  } else {
    if (op > I_NOT_EQUAL) out_word(op - 18, sizeof("shift_right_signed add_number load8 load32 load64 store8 store32 store64 push pop extend32 stack_to call_address reserve drop address call "),
      "shift_right_signed add_number load8 load32 load64 store8 store32 store64 push pop extend32 stack_to call_address reserve drop address call ");
    else out_word(op, sizeof("set copy multiply divide remainder add subtract shift_left shift_right and xor or "),
      "set copy multiply divide remainder add subtract shift_left shift_right and xor or ");
    if (op != I_RESERVE && op != I_DROP && op != I_CALL) out_register(h_a);
    if (op >= I_COPY && op <= I_RIGHT_SIGNED || op >= I_LOAD8 && op <= I_STORE64) out_register(h_b);
    if (op == I_SET || op >= I_ADD_NUMBER && op <= I_STORE64 || op >= I_RESERVE) put_byte(' ');
    if (op == I_SET) out_digits(h_n, 60);
    if (op >= I_ADD_NUMBER && op <= I_STORE64 || op == I_RESERVE || op == I_DROP) out_digits(h_n, 28);
    if (op == I_ADDRESS || op == I_CALL) out_object(h_n);
  }
  put_byte(10);
}

void emit(int op, int a, int b, long n)
{
  if (quiet) return;
  flush();
  held = op;
  h_a = a;
  h_b = b;
  h_n = n;
  emitted = emitted + 1;
}

void plain(int n, char s[n])           /* a line of A2 */
{
  if (quiet) return;
  flush();
  emitted = emitted + 1;
  out(n, s);
}

int fits(long n)                       /* in 32 bits */
{
  return n >= 0 - 2147483647 && n <= 2147483647;
}

void set(int r, long n)
{
  emit(I_SET, r, 0, n);
}

void add_to(int r, long n)             /* may change t2 */
{
  if (n == 0) return;
  if (fits(n)) {
    emit(I_ADD_NUMBER, r, 0, n);
  } else {
    set(2, n);
    emit(I_ADD, r, 2, 0);
  }
}

void with_number(int op, int r, long n)     /* changes t2 */
{
  set(2, n);
  emit(op, r, 2, 0);
}

void call_named(int name, int words)   /* a function of numbers.c */
{
  int o;
  o = object_named(name, O_FUNCTION);
  emit(I_CALL, 0, 0, o);
  emit(I_DROP, 0, 0, 8 * words);
}

int new_label()
{
  labels = labels + 1;
  return labels;
}

void out_label(int label)
{
  put_byte('l');
  out_digits(label, 28);
  put_byte(10);
}

void put_label(int label)
{
  if (quiet) return;
  plain(sizeof(":"), ":");
  out_label(label);
}

void jump(int label)
{
  if (quiet) return;
  plain(sizeof("jump "), "jump ");
  out_label(label);
}

int opposite(int op)                   /* of a comparison */
{
  if (op == I_LESS) return I_GREATER_EQUAL;
  if (op == I_GREATER) return I_LESS_EQUAL;
  if (op == I_LESS_EQUAL) return I_GREATER;
  if (op == I_GREATER_EQUAL) return I_LESS;
  if (op == I_EQUAL) return I_NOT_EQUAL;
  return I_EQUAL;
}

void jump_if(int is_true, int label)   /* t0 decides */
{
  int op;
  if (quiet) return;
  op = held;
  if (is_comparison(op)) held = 0;
  if (is_comparison(op) && !is_true) op = opposite(op);
  flush();
  if (op == I_EQUAL) out(sizeof("jump_equal t0 t1 "), "jump_equal t0 t1 ");
  else if (op == I_NOT_EQUAL) out(sizeof("jump_not_equal t0 t1 "), "jump_not_equal t0 t1 ");
  else if (op == I_LESS) out(sizeof("jump_less t0 t1 "), "jump_less t0 t1 ");
  else if (op == I_LESS_EQUAL) out(sizeof("jump_less_equal t0 t1 "), "jump_less_equal t0 t1 ");
  else if (op == I_GREATER) out(sizeof("jump_less t1 t0 "), "jump_less t1 t0 ");
  else if (op == I_GREATER_EQUAL) out(sizeof("jump_less_equal t1 t0 "), "jump_less_equal t1 t0 ");
  else if (is_true) out(sizeof("jump_is_not t0 0 "), "jump_is_not t0 0 ");
  else out(sizeof("jump_is t0 0 "), "jump_is t0 0 ");
  emitted = emitted + 1;
  out_label(label);
}

void cut(int r, int bits, int with_sign)    /* the low bits of a register, changes t2 */
{
  if (bits == 64) return;
  if (bits == 32 && with_sign) {
    emit(I_EXTEND, r, 0, 0);
  } else if (with_sign) {
    with_number(I_LEFT, r, 64 - bits);
    emit(I_RIGHT_SIGNED, r, 2, 0);
  } else {
    with_number(I_AND, r, __bit(bits) - 1);
  }
}
