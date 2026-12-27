/* Expressions. e_ is a stack of operands. An operand is a number, an address or a value, all of them given as base + distance,
   or the place in memory at this address. Nothing is written for it before it is used, so that constants and variables cost nothing:

     base      number           + e_value
     global    t6               + e_value           (or the address of the global variables that stands at a name)
     frame     t7               + e_value
     code      address of o     + e_value           function or text
     value     t0               + e_value           only the last operand
     pushed    top of the stack + e_value                                                                       */

enum { DEPTH = 10000 };
enum { B_NUMBER = 1, B_VALUE, B_PUSHED, B_CODE, B_NAMED, B_GLOBAL, B_FRAME };

int top, e_type[DEPTH], e_place[DEPTH], e_base[DEPTH], e_object[DEPTH], e_bit[DEPTH], e_width[DEPTH], e_mark[DEPTH];
long e_value[DEPTH];

int frame, frame_most;                 /* bytes of local variables */
int text_bytes, more_arguments;        /* place in the frame of the first argument after the named ones */
char text[CHARACTERS];
int cursor, cursor_end;                /* in characters, inside of quotes */
int character_size;                    /* bytes of one character of the last text */
int checks, check_line[1000], check_label[1000];       /* of the present function */
int function_name;

void push_operand(int type, int place, int base, long value)
{
  top = top + 1;
  limit(top, DEPTH);
  e_type[top] = type;
  e_place[top] = place;
  e_base[top] = base;
  e_value[top] = value;
  e_object[top] = 0;
  e_bit[top] = 0;
  e_width[top] = 0;
}

void push_number(int type, long n)
{
  push_operand(type, 0, B_NUMBER, n);
}

void push_value(int type)
{
  push_operand(type, 0, B_VALUE, 0);
}

int is_number(int i)
{
  return e_base[i] == B_NUMBER && !e_place[i];
}

int new_slot(long size)                /* in the frame */
{
  frame = round_up(frame + size, 8);
  if (size >= 16) frame = round_up(frame, 16);
  if (frame > frame_most) frame_most = frame;
  return 0 - frame;
}

/* ------ From an operand to a register */

int base_in(int i, int r)              /* returns the register that holds the base, r if it is none of the fixed ones */
{
  int base;
  base = e_base[i];
  if (base == B_GLOBAL) return 6;
  if (base == B_FRAME) return 7;
  if (base == B_VALUE) return 0;
  if (base == B_PUSHED) emit(I_POP, r, 0, 0);
  if (base == B_NUMBER) {
    set(r, e_value[i]);
    e_value[i] = 0;
  }
  if (base == B_CODE || base == B_NAMED) {
    emit(I_ADDRESS, r, 0, e_object[i]);
    if (!quiet) o_used[e_object[i]] = 1;
  }
  if (base == B_NAMED) {
    if (!quiet) o_by_name[e_object[i]] = 1;
    emit(I_LOAD32, r, r, 0);
    emit(I_ADD, r, 6, 0);
  }
  return r;
}

void load(int r, int type, int base, long distance)
{
  int size;
  size = size_of(type);
  if (size == 1) emit(I_LOAD8, r, base, distance);
  if (size == 2) {
    emit(I_LOAD8, 3, base, distance);
    emit(I_LOAD8, r, base, distance + 1);
    with_number(I_LEFT, r, 8);
    emit(I_OR, r, 3, 0);
  }
  if (size == 4) emit(I_LOAD32, r, base, distance);
  if (size == 8) emit(I_LOAD64, r, base, distance);
  if (size == 16) {
    emit(I_LOAD64, 3, base, distance + 8);
    emit(I_LOAD64, r, base, distance);
    emit(I_PUSH, 3, 0, 0);
    emit(I_PUSH, r, 0, 0);
    call_named(W_REAL_FROM_LONG, 2);
  } else if (t_kind[type] == FLOAT) {
    emit(I_PUSH, r, 0, 0);
    call_named(W_REAL_FROM_SINGLE, 1);
  } else if (size == 4 && is_unsigned(type) || size < 4 && !is_unsigned(type)) {
    cut(r, 8 * size, !is_unsigned(type));
  }
}

void fetch(int i, int r)                 /* the value in register r, 0 or 1. Of a struct its address. Changes t2 and t3, a real number all */
{
  int base, width, type;
  base = base_in(i, r);
  type = e_type[i];
  if (e_place[i] && !is_struct(type)) {
    if (!fits(e_value[i])) error(sizeof("distance too large"), "distance too large");
    load(r, type, base, e_value[i]);
    width = e_width[i];
    if (width > 0) {
      if (is_unsigned(type)) {
        with_number(I_RIGHT, r, e_bit[i]);
        cut(r, width, 0);
        if (width < 32) e_type[i] = INT;
      } else {
        with_number(I_LEFT, r, 64 - width - e_bit[i]);
        with_number(I_RIGHT_SIGNED, r, 64 - width);
      }
    }
    e_place[i] = 0;
    e_width[i] = 0;
  } else {
    if (base != r) emit(I_COPY, r, base, 0);
    add_to(r, e_value[i]);
  }
  e_base[i] = B_VALUE;
  e_value[i] = 0;
}

void value()                           /* the last operand in t0 */
{
  fetch(top, 0);
}

void decay()                           /* arrays and functions become addresses, fields of bits numbers */
{
  int type;
  type = e_type[top];
  if (t_kind[type] == ARRAY) {
    e_type[top] = pointer_to(t_base[type]);
    e_place[top] = 0;
  }
  if (t_kind[type] == FUNCTION) e_type[top] = pointer_to(type);
  if (e_width[top] > 0) value();
}

void push_base()                       /* t0 becomes free */
{
  if (e_base[top] != B_VALUE) return;
  emit(I_PUSH, 0, 0, 0);
  e_base[top] = B_PUSHED;
  e_mark[top] = emitted;
}

void hold()                            /* the last operand gets a value that the next one cannot change */
{
  decay();
  if (e_place[top]) value();
  push_base();
}

int pushed_last(int i)                 /* takes the push back if nothing was written since */
{
  if (e_base[i] == B_PUSHED && (e_mark[i] == emitted || quiet)) {
    if (!quiet) held = 0;
    e_base[i] = B_VALUE;
  }
  return e_base[i] != B_PUSHED;
}

/* ------ Constants */

long cut_number(long n, int type)
{
  long bits;
  bits = 8 * size_of(type);
  if (bits == 64) return n;
  n = n & (__bit(bits) - 1);
  if (!is_unsigned(type) && n >= __bit(bits - 1)) n = n - __bit(bits);
  return n;
}

long converted(long n, int from, int to)
{
  if (t_kind[to] == BOOL) {
    if (is_real(from)) return __real_size(n) != 0;
    return n != 0;
  }
  if (is_real(from) && is_real(to)) {
    if (t_kind[to] == FLOAT) return __real_round(n);
    return n;
  }
  if (is_real(from)) {
    if (t_kind[to] == UNSIGNED_LONG) return __real_to_unsigned(n);
    return cut_number(__real_to_whole(n), to);
  }
  if (is_real(to)) {
    if (t_kind[from] == UNSIGNED_LONG) n = __real_from_unsigned(n); else n = __real_from_whole(n);
    if (t_kind[to] == FLOAT) return __real_round(n);
    return n;
  }
  return cut_number(n, to);
}

long calculated_real(int op, long a, long b)
{
  if (op == W_MULTIPLY) return __real_multiply(a, b);
  if (op == W_DIVIDE) return __real_divide(a, b);
  if (op == W_ADD) return __real_add(a, b);
  if (op == W_SUBTRACT) return __real_subtract(a, b);
  if (op == W_LESS) return __real_less(a, b);
  if (op == W_GREATER) return __real_less(b, a);
  if (op == W_LESS_EQUAL) return __real_less_equal(a, b);
  if (op == W_GREATER_EQUAL) return __real_less_equal(b, a);
  if (op == W_EQUAL) return __real_equal(a, b);
  if (op == W_NOT_EQUAL) return !__real_equal(a, b);
  error_at_name(sizeof("operator for real numbers"), "operator for real numbers", op);
  return 0;
}

long calculated(int op, long a, long b, int type)
{
  long n;
  if (is_real(type)) return calculated_real(op, a, b);
  if ((op == W_DIVIDE || op == W_REMAINDER) && b == 0) error(sizeof("division by zero"), "division by zero");
  if (t_kind[type] == UNSIGNED_LONG) {
    if (op == W_DIVIDE) return __divide(a, b);
    if (op == W_REMAINDER) return __remainder(a, b);
    if (op >= W_LESS && op <= W_GREATER_EQUAL) {
      a = a ^ __bit(63);
      b = b ^ __bit(63);
    }
  }
  n = 0;
  if (op == W_MULTIPLY) n = a * b;
  if (op == W_DIVIDE) n = a / b;
  if (op == W_REMAINDER) n = a % b;
  if (op == W_ADD) n = a + b;
  if (op == W_SUBTRACT) n = a - b;
  if (op == W_LEFT) n = a << (b & 63);
  if (op == W_RIGHT) {
    b = b & 63;
    n = a;
    if (b > 0) n = (a >> b) & (__bit(64 - b) - 1);
    if (b > 0 && a < 0 && !is_unsigned(type)) n = n | 0 - __bit(64 - b);
  }
  if (op == W_AND) n = a & b;
  if (op == W_XOR) n = a ^ b;
  if (op == W_OR) n = a | b;
  if (op == W_LESS) return a < b;
  if (op == W_GREATER) return a > b;
  if (op == W_LESS_EQUAL) return a <= b;
  if (op == W_GREATER_EQUAL) return a >= b;
  if (op == W_EQUAL) return a == b;
  if (op == W_NOT_EQUAL) return a != b;
  return cut_number(n, type);
}

int digit_at(int i)                    /* 0 to 15, or 99 */
{
  int c;
  c = characters[i];
  if (is_digit(c)) return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return 99;
}

/* A real number in decimal digits: the digits as whole number, multiplied or divided by powers of ten, then its first 63 bits */
enum { PARTS = 1200, PART = 16777216 };
long big[PARTS];

void big_multiply_add(int factor, int n)
{
  int i;
  long part;
  for (i = 0; i < PARTS; i = i + 1) {
    part = big[i] * factor + n;
    big[i] = part % PART;
    n = part / PART;
  }
  if (n != 0) error(sizeof("number too long"), "number too long");
}

int big_divide(int n)                  /* returns 1 if there is a remainder */
{
  int i;
  long part;
  part = 0;
  for (i = PARTS - 1; i >= 0; i = i - 1) {
    part = part * PART + big[i];
    big[i] = part / n;
    part = part % n;
  }
  return part != 0;
}

long real_number(int i, int end)
{
  int exponent, c, sign, shift, rest, behind_point, n, base, e_big;
  long bits;
  for (n = 0; n < PARTS; n = n + 1) big[n] = 0;
  exponent = 0;
  behind_point = 0;
  base = 10;
  if (end - i > 2 && (characters[i + 1] == 'x' || characters[i + 1] == 'X')) {
    base = 16;
    i = i + 2;
  }
  while (i < end && (digit_at(i) < base || characters[i] == '.')) {
    if (characters[i] == '.') {
      behind_point = 1;
    } else {
      big_multiply_add(base, digit_at(i));
      exponent = exponent - behind_point;
    }
    i = i + 1;
  }
  if (base == 16) exponent = exponent * 4;
  if (i < end && (characters[i] == 'e' || characters[i] == 'E' || characters[i] == 'p' || characters[i] == 'P')) {
    i = i + 1;
    sign = 1;
    if (characters[i] == '-') sign = 0 - 1;
    if (characters[i] == '-' || characters[i] == '+') i = i + 1;
    n = 0;
    while (i < end && is_digit(characters[i])) {
      if (n < 10000) n = n * 10 + characters[i] - '0';
      i = i + 1;
    }
    exponent = exponent + sign * n;
  }
  e_big = 0;
  if (base == 16) {
    e_big = exponent;
    exponent = 0;
  }
  rest = 0;
  if (exponent > 400) exponent = 400;
  while (exponent > 0) {
    big_multiply_add(10, 0);
    exponent = exponent - 1;
  }
  if (exponent < 0) {                  /* room for the digits behind the point: 200 parts of 24 bits */
    for (n = PARTS - 201; n >= 0; n = n - 1) big[n + 200] = big[n];
    for (n = 0; n < 200; n = n + 1) big[n] = 0;
    e_big = 0 - 24 * 200;
  }
  while (exponent < 0) {
    rest = rest | big_divide(10);
    exponent = exponent + 1;
  }
  shift = 24 * PARTS - 1;
  while (shift >= 0 && ((big[shift / 24] >> shift % 24) & 1) == 0) shift = shift - 1;
  if (shift < 0) return 0;
  e_big = e_big + shift;
  bits = 0;
  for (n = 0; n < 63; n = n + 1) {
    c = 0;
    if (shift >= 0) c = (big[shift / 24] >> shift % 24) & 1;
    bits = bits * 2 + c;
    shift = shift - 1;
  }
  while (shift >= 0) {
    rest = rest | ((big[shift / 24] >> shift % 24) & 1);
    shift = shift - 1;
  }
  return __real_make(0, e_big, bits | rest);
}

void number()                          /* token */
{
  int i, end, base, type, c, longs, is_u;
  long n;
  i = n_place[token];
  end = i + n_length[token];
  base = 10;
  if (characters[i] == '0' && end - i > 1) {
    base = 8;
    if (characters[i + 1] == 'x' || characters[i + 1] == 'X') base = 16;
  }
  type = 0;
  for (n = i; n < end; n = n + 1) {
    c = characters[n];
    if (c == '.' || base < 16 && (c == 'e' || c == 'E') || c == 'p' || c == 'P') type = DOUBLE;
  }
  if (type == DOUBLE) {
    c = characters[end - 1];
    n = real_number(i, end);
    if (c == 'f' && base < 16 || c == 'F' && base < 16) {
      type = FLOAT;
      n = __real_round(n);
    }
    if (c == 'l' || c == 'L') type = LONG_DOUBLE;
    push_number(type, n);
    return;
  }
  if (base == 16) i = i + 2;
  n = 0;
  while (i < end && digit_at(i) < base) {
    n = n * base + digit_at(i);
    i = i + 1;
  }
  longs = in_condition;
  is_u = 0;
  while (i < end) {
    c = characters[i];
    if (c == 'l' || c == 'L') longs = 1;
    else if (c == 'u' || c == 'U') is_u = 1;
    else error_at_name(sizeof("wrong number"), "wrong number", token);
    i = i + 1;
  }
  type = LONG;
  if (n < 0 || is_u) type = UNSIGNED_LONG;
  if (!longs && n >= 0 && n < __bit(32)) {
    if (is_u || n >= __bit(31) && base != 10) type = UNSIGNED;
    if (!is_u && n < __bit(31)) type = INT;
  }
  push_number(type, n);
}

int next_character()                   /* inside of quotes, cursor is on it */
{
  int c, n, i;
  c = characters[cursor];
  cursor = cursor + 1;
  if (c != '\\') return c;
  c = characters[cursor];
  cursor = cursor + 1;
  if (c == 'n') return 10;
  if (c == 't') return 9;
  if (c == 'r') return 13;
  if (c == 'a') return 7;
  if (c == 'b') return 8;
  if (c == 'f') return 12;
  if (c == 'v') return 11;
  if (c == 'e') return 27;
  if (c == 'x') {
    n = 0;
    while (cursor < cursor_end && digit_at(cursor) < 16) {
      n = n * 16 + digit_at(cursor);
      cursor = cursor + 1;
    }
    return n;
  }
  if (c < '0' || c > '7') return c;
  n = c - '0';
  for (i = 0; i < 2 && cursor < cursor_end && digit_at(cursor) < 8; i = i + 1) {
    n = n * 8 + digit_at(cursor);
    cursor = cursor + 1;
  }
  return n;
}

int open_quotes()                      /* cursor to the first character of token. Returns the bytes of one character */
{
  cursor = n_place[token] + 1;
  cursor_end = n_place[token] + n_length[token] - 1;
  if (characters[n_place[token]] != 'L') return 1;
  cursor = cursor + 1;
  return 4;
}

void character()
{
  int size;
  long n;
  size = open_quotes();
  n = 0;
  while (cursor < cursor_end) n = n * 256 + next_character();
  if (size == 1) n = cut_number(n, CHAR);
  push_number(INT, n);
}

int text_object()                      /* texts that follow each other are one */
{
  int size, i, n, o;
  o = new_object(0, O_TEXT);
  o_place[o] = text_bytes;
  size = 1;
  for (i = here; n_kind[p_name[i]] == K_TEXT; i = i + 1) if (characters[n_place[p_name[i]]] == 'L') size = 4;
  while (n_kind[token] == K_TEXT) {
    open_quotes();
    while (cursor < cursor_end) {
      n = next_character();
      limit(text_bytes + 10, CHARACTERS);
      for (i = 0; i < size; i = i + 1) {
        text[text_bytes] = n % 256;
        n = n / 256;
        text_bytes = text_bytes + 1;
      }
    }
    next();
  }
  text_bytes = text_bytes + size;      /* the zero at the end */
  o_size[o] = text_bytes - o_place[o];
  character_size = size;
  return o;
}

/* ------ Conversions */

void cut_register(int r, int from, int to)     /* whole numbers */
{
  int a, b;
  a = size_of(from);
  b = size_of(to);
  if (b == 8) return;
  if (is_unsigned(from) && a < b || is_unsigned(from) == is_unsigned(to) && a <= b) return;
  cut(r, 8 * b, !is_unsigned(to));
}

void call_with_t0(int name)
{
  emit(I_PUSH, 0, 0, 0);
  call_named(name, 1);
}

void is_not_zero()                     /* t0 becomes 0 or 1 */
{
  if (is_comparison(held) && !quiet) return;
  set(1, 0);
  emit(I_NOT_EQUAL, 0, 1, 0);
}

void forget_sign()                     /* of a real number, before a comparison with zero */
{
  set(1, 1);
  emit(I_LEFT, 0, 1, 0);
}

void convert(int to)                   /* the last operand */
{
  int from;
  decay();
  from = e_type[top];
  if (t_kind[to] == VOID) {
    top = top - 1;
    push_number(VOID, 0);
    return;
  }
  if (t_kind[from] == VOID) error(sizeof("a value is missing"), "a value is missing");
  if (is_struct(to) || is_struct(from)) {
    if (is_struct(to) != is_struct(from)) error(sizeof("struct and number"), "struct and number");
    return;
  }
  if (is_number(top)) {
    e_value[top] = converted(e_value[top], from, to);
  } else if (is_real(from) || is_real(to)) {
    value();
    if (!is_real(from)) {
      if (is_unsigned(from) && size_of(from) == 8) call_with_t0(W_REAL_FROM_UNSIGNED); else call_with_t0(W_REAL_FROM_WHOLE);
    }
    if (!is_real(to)) {
      if (t_kind[to] == BOOL) {
        forget_sign();
        is_not_zero();
      } else {
        if (is_unsigned(to) && size_of(to) == 8) call_with_t0(W_REAL_TO_UNSIGNED); else call_with_t0(W_REAL_TO_WHOLE);
        cut_register(0, LONG, to);
      }
    }
    if (t_kind[to] == FLOAT && t_kind[from] != FLOAT) call_with_t0(W_REAL_ROUND);
  } else if (size_of(from) < 8 || size_of(to) < 8) {
    value();
    if (t_kind[to] == BOOL) is_not_zero(); else cut_register(0, from, to);
  }
  e_type[top] = to;
}

/* ------ Operators */

void settle(int left, int right)       /* the last two operands in t0 and t1 with these types, whole numbers */
{
  int base, from;
  base = e_base[top];
  if ((base == B_GLOBAL || base == B_FRAME || base == B_NUMBER || base == B_CODE) && t_kind[e_type[top]] != FLOAT && pushed_last(top - 1)) {
    from = e_type[top - 1];
    fetch(top - 1, 0);
    cut_register(0, from, left);
    from = e_type[top];
    fetch(top, 1);
    cut_register(1, from, right);
  } else {
    value();
    cut_register(0, e_type[top], right);
    emit(I_COPY, 1, 0, 0);
    from = e_type[top - 1];
    fetch(top - 1, 0);
    cut_register(0, from, left);
  }
}

void finish(int type)                  /* one value instead of the last two operands */
{
  top = top - 2;
  push_value(type);
}

void operate_real(int op, int type)
{
  int left;
  convert(DOUBLE);
  value();
  left = e_type[top - 1];
  emit(I_COPY, 1, 0, 0);
  if (is_number(top - 1)) e_value[top - 1] = converted(e_value[top - 1], left, DOUBLE);
  else if (!is_real(left)) {
    fetch(top - 1, 0);
    emit(I_PUSH, 1, 0, 0);
    if (is_unsigned(left) && size_of(left) == 8) call_with_t0(W_REAL_FROM_UNSIGNED); else call_with_t0(W_REAL_FROM_WHOLE);
    emit(I_POP, 1, 0, 0);
  }
  fetch(top - 1, 0);
  if (op == W_GREATER || op == W_GREATER_EQUAL) {
    emit(I_PUSH, 0, 0, 0);
    emit(I_PUSH, 1, 0, 0);
  } else {
    emit(I_PUSH, 1, 0, 0);
    emit(I_PUSH, 0, 0, 0);
  }
  if (op == W_MULTIPLY) call_named(W_REAL_MULTIPLY, 2);
  else if (op == W_DIVIDE) call_named(W_REAL_DIVIDE, 2);
  else if (op == W_ADD) call_named(W_REAL_ADD, 2);
  else if (op == W_SUBTRACT) call_named(W_REAL_SUBTRACT, 2);
  else if (op == W_LESS || op == W_GREATER) call_named(W_REAL_LESS, 2);
  else if (op == W_LESS_EQUAL || op == W_GREATER_EQUAL) call_named(W_REAL_LESS_EQUAL, 2);
  else if (op == W_EQUAL || op == W_NOT_EQUAL) call_named(W_REAL_EQUAL, 2);
  else error_at_name(sizeof("operator for real numbers"), "operator for real numbers", op);
  if (op == W_NOT_EQUAL) {
    set(1, 0);
    emit(I_EQUAL, 0, 1, 0);
  }
  if (op < W_LESS && t_kind[type] == FLOAT) call_with_t0(W_REAL_ROUND);
  if (op >= W_LESS) type = INT;
  finish(type);
}

void multiply_register(int r, long n)
{
  if (n != 1) with_number(I_MULTIPLY, r, n);
}

void operate_pointer(int op)
{
  int left, type, other;
  long size;
  left = t_kind[e_type[top - 1]] == POINTER;
  if (op >= W_LESS || op == W_SUBTRACT && left && t_kind[e_type[top]] == POINTER) {
    size = 1;
    if (op == W_SUBTRACT) size = size_of(t_base[e_type[top]]);
    if (e_base[top] == e_base[top - 1] && e_object[top] == e_object[top - 1] && e_base[top] != B_VALUE && !e_place[top]) {
      e_value[top - 1] = calculated(op, e_value[top - 1], e_value[top], LONG) / size;   /* two addresses in one object */
      top = top - 1;
      e_base[top] = B_NUMBER;
    } else {
      settle(LONG, LONG);
      emit(op - W_MULTIPLY + I_MULTIPLY, 0, 1, 0);
      if (size > 1) with_number(I_DIVIDE, 0, size);
      finish(LONG);
    }
    if (op >= W_LESS) e_type[top] = INT; else e_type[top] = LONG;
    return;
  }
  other = top - !left;                 /* the one that is no pointer */
  type = e_type[2 * top - 1 - other];
  if (op != W_ADD && !(op == W_SUBTRACT && left) || is_real(e_type[other]) || t_kind[e_type[other]] > POINTER)
    error_at_name(sizeof("operator for pointers"), "operator for pointers", op);
  size = size_of(t_base[type]);
  if (is_number(other)) {
    size = size * e_value[other];
    if (op == W_SUBTRACT) size = 0 - size;
    if (left) {
      pushed_last(top - 1);
      top = top - 1;
      if (e_base[top] == B_PUSHED) value();
    } else {
      decay();
      value();
      top = top - 1;
      e_base[top] = B_VALUE;
      e_value[top] = 0;
    }
    e_type[top] = type;
    e_value[top] = e_value[top] + size;
    return;
  }
  if (left && op == W_ADD && (e_base[top - 1] == B_GLOBAL || e_base[top - 1] == B_FRAME)) {   /* its distance stays a number */
    value();
    multiply_register(0, size);
    emit(I_ADD, 0, base_in(top - 1, 0), 0);
    top = top - 1;
    e_base[top] = B_VALUE;
    return;
  }
  settle(LONG, LONG);
  multiply_register(left, size);
  if (op == W_ADD) emit(I_ADD, 0, 1, 0); else emit(I_SUBTRACT, 0, 1, 0);
  finish(type);
}

void operate(int op)                   /* the last two operands */
{
  int left, right, type, is_shift;
  long n;
  decay();
  left = e_type[top - 1];
  right = e_type[top];
  if (is_struct(left) || is_struct(right) || left == VOID || right == VOID) error_at_name(sizeof("operands of"), "operands of", op);
  if (t_kind[left] == POINTER || t_kind[right] == POINTER) {
    operate_pointer(op);
    return;
  }
  is_shift = op == W_LEFT || op == W_RIGHT;
  type = promoted(left);
  right = promoted(right);
  if (!is_shift) {
    if (t_kind[right] > t_kind[type]) type = right;
    right = type;
  }
  if (is_number(top) && is_number(top - 1)) {
    n = calculated(op, converted(e_value[top - 1], left, type), converted(e_value[top], e_type[top], right), type);
    top = top - 2;
    if (is_real(type) && t_kind[type] == FLOAT && op < W_LESS) n = __real_round(n);
    if (op >= W_LESS) type = INT;
    push_number(type, n);
    return;
  }
  if (is_real(type)) {
    operate_real(op, type);
    return;
  }
  if (is_number(top) && fits(e_value[top]) && (op == W_ADD || op == W_SUBTRACT)) {
    n = converted(e_value[top], e_type[top], type);
    if (op == W_SUBTRACT) n = 0 - n;
    pushed_last(top - 1);
    fetch(top - 1, 0);
    cut_register(0, left, type);
    add_to(0, n);
  } else {
    settle(type, right);
    if (t_kind[type] == UNSIGNED_LONG && (op == W_DIVIDE || op == W_REMAINDER)) {
      emit(I_PUSH, 1, 0, 0);
      emit(I_PUSH, 0, 0, 0);
      if (op == W_DIVIDE) call_named(W_UNSIGNED_DIVIDE, 2); else call_named(W_UNSIGNED_REMAINDER, 2);
    } else if (op == W_RIGHT && !is_unsigned(type)) {
      emit(I_RIGHT_SIGNED, 0, 1, 0);
    } else {
      if (t_kind[type] == UNSIGNED_LONG && op >= W_LESS && op <= W_GREATER_EQUAL) {     /* the order with sign */
        set(2, __bit(63));
        emit(I_XOR, 0, 2, 0);
        emit(I_XOR, 1, 2, 0);
      }
      emit(op - W_MULTIPLY + I_MULTIPLY, 0, 1, 0);
    }
  }
  if (op == W_MULTIPLY || op == W_ADD || op == W_SUBTRACT || op == W_LEFT) cut_register(0, LONG, type);
  if (op >= W_LESS) type = INT;
  finish(type);
}

/* ------ Assignment */

void copy_struct(int type)             /* from t0 to t1. t0 is the new place then */
{
  set(2, size_of(type));
  plain(sizeof("call x_copy\n"), "call x_copy\n");
}

void store()                           /* the last operand, already converted, to the place before it. One value remains */
{
  int i, type, base, bits;
  long mask;
  i = top - 1;
  type = e_type[i];
  value();
  if (t_kind[type] == FLOAT) {
    emit(I_PUSH, 0, 0, 0);
    call_with_t0(W_REAL_TO_SINGLE);
    emit(I_POP, 4, 0, 0);
  }
  if (t_kind[type] == LONG_DOUBLE) {
    emit(I_PUSH, 0, 0, 0);
    call_with_t0(W_REAL_TO_LONG_HIGH);
    emit(I_POP, 1, 0, 0);
    emit(I_PUSH, 1, 0, 0);
    emit(I_PUSH, 0, 0, 0);
    emit(I_COPY, 0, 1, 0);
    call_with_t0(W_REAL_TO_LONG);
    emit(I_POP, 5, 0, 0);
    emit(I_POP, 4, 0, 0);
  }
  if (e_width[i] > 0 && t_kind[type] != BOOL) cut(0, e_width[i], !is_unsigned(type));
  base = base_in(i, 1);
  if (!fits(e_value[i])) error(sizeof("distance too large"), "distance too large");
  bits = 8 * size_of(type);
  if (is_struct(type)) {
    if (base != 1) emit(I_COPY, 1, base, 0);
    add_to(1, e_value[i]);
    copy_struct(type);
  } else if (e_width[i] > 0) {
    if (base != 1) emit(I_COPY, 1, base, 0);
    add_to(1, e_value[i]);
    mask = __bit(e_width[i] - 1) * 2 - 1;
    emit(I_COPY, 4, 0, 0);
    with_number(I_AND, 4, mask);
    with_number(I_LEFT, 4, e_bit[i]);
    while (bits > 0) {                 /* byte by byte, as every type has the lowest one first */
      if (e_bit[i] + e_width[i] > bits - 8 && e_bit[i] < bits) {
        emit(I_LOAD8, 3, 1, bits / 8 - 1);
        with_number(I_AND, 3, 255 ^ (((mask << e_bit[i]) >> (bits - 8)) & 255));
        emit(I_COPY, 5, 4, 0);
        with_number(I_RIGHT, 5, bits - 8);
        with_number(I_AND, 5, 255);
        emit(I_OR, 3, 5, 0);
        emit(I_STORE8, 3, 1, bits / 8 - 1);
      }
      bits = bits - 8;
    }
  } else {
    if (bits == 8) emit(I_STORE8, 0, base, e_value[i]);
    if (bits == 16) {
      emit(I_STORE8, 0, base, e_value[i]);
      emit(I_COPY, 3, 0, 0);
      with_number(I_RIGHT, 3, 8);
      emit(I_STORE8, 3, base, e_value[i] + 1);
    }
    if (bits == 32) emit(I_STORE32, 0, base, e_value[i]);
    if (bits >= 64) emit(I_STORE64, 0, base, e_value[i]);
    if (bits == 128) emit(I_STORE64, 5, base, e_value[i] + 8);
  }
  if (t_kind[type] == FLOAT || bits == 128) emit(I_COPY, 0, 4, 0);
  if (e_width[i] > 0 && e_width[i] < 32) type = INT;
  finish(type);
  e_place[top] = is_struct(type);
}

void need_place()
{
  if (!e_place[top] || t_kind[e_type[top]] == ARRAY) error(sizeof("no variable to change"), "no variable to change");
}

void duplicate()                       /* the last operand, a place. Its base remains on the stack and in t0 */
{
  int bit, width;
  bit = e_bit[top];
  width = e_width[top];
  push_base();
  push_operand(e_type[top], 1, e_base[top], e_value[top]);
  e_object[top] = e_object[top - 1];
  if (e_base[top] == B_PUSHED) e_base[top] = B_VALUE;
  e_bit[top] = bit;
  e_width[top] = width;
}

void assignment();
void expression();
void conditional();
void unary();
int type_name();
int starts_type(int name);

void increase(int op, int is_behind)   /* ++ and --. Behind the operand the old value is the result */
{
  int type, slot;
  need_place();
  type = e_type[top];
  slot = 0;
  duplicate();
  decay();
  value();
  if (is_behind) {
    slot = new_slot(8);
    emit(I_STORE64, 0, 7, slot);
  }
  hold();
  push_number(INT, 1);
  operate(op - W_INCREASE + W_ADD);
  convert(type);
  store();
  if (is_behind) {
    top = top - 1;
    if (is_real(type)) type = DOUBLE;
    push_operand(type, 1, B_FRAME, slot);
  }
}

/* ------ Operands */

void follow()                          /* the place a pointer shows to */
{
  int type;
  decay();
  type = e_type[top];
  if (t_kind[type] != POINTER) error(sizeof("no pointer"), "no pointer");
  if (e_place[top]) value();
  type = t_base[type];
  e_type[top] = type;
  e_place[top] = t_kind[type] != FUNCTION;
}

int find_member(int type, int name, long place)        /* also in a member without name. The operand becomes this member */
{
  int m;
  for (m = t_first[type]; m != 0; m = m_next[m]) {
    if (m_member[m] == name) {
      e_type[top] = m_type[m];
      e_value[top] = e_value[top] + place + m_place[m];
      e_bit[top] = m_bit[m];
      e_width[top] = m_width[m];
      return 1;
    }
    if (m_member[m] == 0 && is_struct(m_type[m]) && find_member(m_type[m], name, place + m_place[m])) return 1;
  }
  return 0;
}

void member()                          /* token is its name */
{
  if (!is_struct(e_type[top])) error(sizeof("no struct"), "no struct");
  if (!find_member(e_type[top], token, 0)) error_at_name(sizeof("unknown member"), "unknown member", token);
  next();
}

int label_of_check()                   /* the program goes there if a check fails in this line */
{
  if (checks > 0 && check_line[checks - 1] == line) return check_label[checks - 1];
  limit(checks, 1000);
  check_line[checks] = line;
  check_label[checks] = new_label();
  checks = checks + 1;
  return check_label[checks - 1];
}

void index()                           /* behind [ */
{
  int count;
  count = 0;
  if (t_kind[e_type[top]] == ARRAY) count = t_count[e_type[top]];
  hold();
  expression();
  if (checked && count > 0) {
    decay();
    value();
    if (!quiet) {
      plain(sizeof("jump_outside_number t0 "), "jump_outside_number t0 ");
      out_digits(count, 28);
      put_byte(' ');
      out_label(label_of_check());
    }
  }
  operate(W_ADD);
  follow();
  expect(W_INDEX_END);
}

int find_arguments(int function)       /* behind (. The place and type of each argument, returns their number. The present token is ) then */
{
  int first, depth, m, is_known;
  first = arguments;
  depth = 0;
  m = t_first[function];
  is_known = t_count[function] != ARGUMENTS_OLD;
  if (!is_known) m = 0;
  while (depth > 0 || token != W_CLOSE) {
    if (depth == 0) {                  /* begin of an argument */
      limit(arguments, ARGUMENTS);
      a_first[arguments] = here;
      a_type[arguments] = 0;
      if (m != 0) {
        a_type[arguments] = m_type[m];
        m = m_next[m];
      } else if (t_count[function] == ARGUMENTS_KNOWN) {
        error(sizeof("too many arguments"), "too many arguments");
      }
      arguments = arguments + 1;
      depth = 1;
    }
    if (token == 0) error(sizeof("missing: )"), "missing: )");
    if (token == W_OPEN || token == W_INDEX || token == W_BEGIN) depth = depth + 1;
    if (token == W_CLOSE || token == W_INDEX_END || token == W_END) depth = depth - 1;
    if (depth == 1 && token == W_COMMA) depth = 0;
    if (depth > 0 || token == W_COMMA) next();
  }
  if (m != 0) error(sizeof("argument missing"), "argument missing");
  return arguments - first;
}

void call()                            /* behind (. The last argument is calculated and pushed first */
{
  int function, result, words, is_direct, i, end, slot, size, type;
  decay();
  function = t_base[e_type[top]];
  if (t_kind[e_type[top]] != POINTER || t_kind[function] != FUNCTION) error(sizeof("no function"), "no function");
  is_direct = e_base[top] == B_CODE && !e_place[top];
  if (!is_direct) {
    value();
    push_base();
  }
  words = 0;
  i = find_arguments(function);
  end = here;
  while (i > 0) {
    i = i - 1;
    arguments = arguments - 1;
    type = a_type[arguments];
    arguments = arguments + 1;         /* those of calls inside come behind it */
    go_to(a_first[arguments - 1]);
    assignment();
    if (token != W_COMMA && here != end) error_at_name(sizeof("missing: , before"), "missing: , before", token);
    arguments = arguments - 1;
    decay();
    if (type == 0) type = promoted(e_type[top]);
    convert(type);
    value();
    size = size_as_argument(type);
    if (is_struct(type)) {
      emit(I_RESERVE, 0, 0, size);
      emit(I_STACK, 1, 0, 0);
      copy_struct(type);
    } else {
      emit(I_PUSH, 0, 0, 0);
    }
    words = words + size / 8;
    top = top - 1;
  }
  go_to(end + 1);
  result = t_base[function];
  slot = 0;
  if (is_struct(result)) {             /* the address for the result is the first argument */
    slot = new_slot(size_of(result));
    push_operand(LONG, 0, B_FRAME, slot);
    value();
    emit(I_PUSH, 0, 0, 0);
    top = top - 1;
    words = words + 1;
  }
  if (is_direct) {
    if (!quiet) o_used[e_object[top]] = 1;
    emit(I_CALL, 0, 0, e_object[top]);
  } else {
    emit(I_STACK, 3, 0, 0);
    emit(I_LOAD64, 3, 3, 8 * words);
    emit(I_CALL_REGISTER, 3, 0, 0);
    words = words + 1;
  }
  if (words > 0) emit(I_DROP, 0, 0, 8 * words);
  top = top - 1;
  if (is_struct(result)) push_operand(result, 1, B_FRAME, slot); else push_value(result);
}

void builtin(int word)                 /* variable arguments: a list is the address of the next one */
{
  int type, size;
  expect(W_OPEN);
  if (word == W_DISTANCE) {            /* offsetof */
    push_operand(type_name(), 1, B_NUMBER, 0);
    expect(W_COMMA);
    member();
    while (token != W_CLOSE) {
      if (take(W_POINT)) member();
      else {
        expect(W_INDEX);
        index();
      }
    }
    e_type[top] = UNSIGNED_LONG;
    e_place[top] = 0;
  } else if (word == W_IS_CONSTANT) {
    quiet = quiet + 1;
    assignment();
    quiet = quiet - 1;
    decay();
    size = is_number(top);
    top = top - 1;
    push_number(INT, size);
  } else {
    assignment();
    expect(W_COMMA);
    need_place();
    if (word == W_LIST_START) {
      push_base();
      push_operand(e_type[top], 0, B_FRAME, more_arguments);
      next();
      store();
    } else {
      type = type_name();
      if (is_real(type)) type = DOUBLE;
      size = size_as_argument(type);
      duplicate();
      value();
      add_to(0, size);
      store();
      e_value[top] = 0 - size;
      e_type[top] = type;
      e_place[top] = 1;
    }
  }
  expect(W_CLOSE);
}

void named()                           /* token is a name */
{
  int s, type, o;
  s = n_symbol[token];
  if (in_condition) {
    push_number(LONG, 0);
    next();
    return;
  }
  if (token >= W_LIST_START && token <= W_DISTANCE) {
    o = token;
    next();
    builtin(o);
    return;
  }
  if (s == 0 && p_name[here + 1] == W_OPEN) {          /* C90: a function that is not declared */
    type = new_type(FUNCTION, INT, 1, 1);
    t_count[type] = ARGUMENTS_OLD;
    s = new_symbol(token, S_OBJECT, type, object_named(token, O_FUNCTION));
  }
  if (s == 0 || s_class[s] == S_TYPE) error_at_name(sizeof("unknown name"), "unknown name", token);
  next();
  type = s_type[s];
  if (s_class[s] == S_CONSTANT) push_number(type, s_value[s]);
  if (s_class[s] == S_LOCAL) push_operand(type, 1, B_FRAME, s_value[s]);
  if (s_class[s] == S_DYNAMIC) {
    push_operand(pointer_to(type), 1, B_FRAME, s_value[s]);
    follow();
  }
  if (s_class[s] == S_OBJECT) {
    o = s_value[s];
    if (t_kind[type] == FUNCTION) {
      push_operand(type, 0, B_CODE, 0);
    } else {
      if (o_place[o] == 0 && t_size[type] >= 0) place_object(o, type);
      if (o_place[o] == 0) push_operand(type, 1, B_NAMED, 0); else push_operand(type, 1, B_GLOBAL, o_place[o]);
      if (!quiet) o_used[o] = 1;
    }
    e_object[top] = o;
  }
}

void primary()
{
  int kind;
  if (token == W_FUNCTION_NAME) {      /* the text of its name */
    add_character('"');
    add_name(function_name);
    add_character('"');
    token = new_name();
  }
  kind = n_kind[token];
  if (kind == K_NUMBER) {
    number();
    next();
  } else if (kind == K_CHARACTER) {
    character();
    next();
  } else if (kind == K_TEXT) {
    kind = text_object();
    push_operand(array_of(CHAR, o_size[kind]), 1, B_CODE, 0);
    if (character_size == 4) e_type[top] = array_of(INT, o_size[kind] / 4);
    e_object[top] = kind;
  } else if (take(W_OPEN)) {
    expression();
    expect(W_CLOSE);
  } else if (kind == K_NAME) {
    named();
  } else {
    error_at_name(sizeof("expression expected instead of"), "expression expected instead of", token);
  }
}

void behind_operand()                  /* [ ] ( ) . -> ++ -- */
{
  while (1) {
    if (take(W_INDEX)) {
      index();
    } else if (take(W_OPEN)) {
      call();
    } else if (take(W_POINT)) {
      member();
    } else if (take(W_ARROW)) {
      follow();
      member();
    } else if (token == W_INCREASE || token == W_DECREASE) {
      next();
      increase(p_name[here - 1], 1);
    } else {
      return;
    }
  }
}

void truth()                           /* the last operand in t0, 0 if it is 0 */
{
  decay();
  if (is_struct(e_type[top]) || e_type[top] == VOID) error(sizeof("no number"), "no number");
  value();
  if (is_real(e_type[top])) forget_sign();
}

void size_operator()
{
  int type;
  if (token == W_OPEN && starts_type(p_name[here + 1])) {
    next();
    type = type_name();
    expect(W_CLOSE);
  } else {
    quiet = quiet + 1;
    unary();
    quiet = quiet - 1;
    type = e_type[top];
    top = top - 1;
  }
  push_number(UNSIGNED_LONG, size_of(type));
}

void unary()
{
  int op, type;
  op = token;
  if (op == W_OPEN && !in_condition && starts_type(p_name[here + 1])) {
    next();
    type = type_name();
    expect(W_CLOSE);
    unary();
    convert(type);
    if (e_place[top] && !is_struct(type)) value();
  } else if (take(W_INCREASE) || take(W_DECREASE)) {
    unary();
    increase(op, 0);
  } else if (take(W_AND)) {
    unary();
    type = e_type[top];
    if (!e_place[top] && t_kind[type] != FUNCTION || e_width[top] > 0) error(sizeof("no address"), "no address");
    e_place[top] = 0;
    e_type[top] = pointer_to(type);
  } else if (take(W_MULTIPLY)) {
    unary();
    follow();
  } else if (take(W_ADD)) {
    unary();
    decay();
    convert(promoted(e_type[top]));
  } else if (take(W_SUBTRACT)) {
    unary();
    decay();
    type = promoted(e_type[top]);
    convert(type);
    if (is_number(top)) {
      if (is_real(type)) e_value[top] = e_value[top] ^ __bit(63); else e_value[top] = cut_number(0 - e_value[top], type);
    } else {
      value();
      if (is_real(type)) {
        with_number(I_XOR, 0, __bit(63));
      } else {
        emit(I_COPY, 1, 0, 0);
        set(0, 0);
        emit(I_SUBTRACT, 0, 1, 0);
        cut_register(0, LONG, type);
      }
    }
  } else if (take(W_TILDE)) {
    unary();
    hold();
    push_number(INT, 0 - 1);
    operate(W_XOR);
  } else if (take(W_NOT)) {
    unary();
    decay();
    if (is_number(top)) {
      if (is_real(e_type[top])) e_value[top] = __real_size(e_value[top]);
      e_value[top] = e_value[top] == 0;
    } else {
      truth();
      if (is_comparison(held) && !quiet) {
        held = opposite(held);
      } else {
        set(1, 0);
        emit(I_EQUAL, 0, 1, 0);
      }
    }
    e_type[top] = INT;
  } else if (take(W_SIZEOF)) {
    size_operator();
  } else {
    primary();
    behind_operand();
  }
}

/* ------ Operators with two and three operands */

int level(int op)                      /* the higher, the closer. 0: no operator with two operands */
{
  if (op < W_MULTIPLY || op > W_EITHER) return 0;
  if (op <= W_REMAINDER) return 10;
  if (op <= W_SUBTRACT) return 9;
  if (op <= W_RIGHT) return 8;
  if (op >= W_LESS && op <= W_GREATER_EQUAL) return 7;
  if (op == W_EQUAL || op == W_NOT_EQUAL) return 6;
  if (op == W_AND) return 5;
  if (op == W_XOR) return 4;
  if (op == W_OR) return 3;
  if (op == W_BOTH) return 2;
  return 1;
}

void binary(int least);

int number_is_true()                   /* the last operand is a number */
{
  if (is_real(e_type[top])) return __real_size(e_value[top]) != 0;
  return e_value[top] != 0;
}

void shortcut(int is_or)               /* && and ||: the second one only if the first one does not decide */
{
  int behind, decided, is_true;
  decay();
  if (is_number(top)) {
    is_true = number_is_true();
    top = top - 1;
    if (is_true == is_or) quiet = quiet + 1;
    binary(2 + !is_or);
    if (is_true == is_or) {
      quiet = quiet - 1;
      top = top - 1;
      push_number(INT, is_or);
      return;
    }
    decay();
    if (is_number(top)) {
      e_value[top] = number_is_true();
    } else {
      truth();
      is_not_zero();
    }
    e_type[top] = INT;
    return;
  }
  behind = new_label();
  decided = new_label();
  truth();
  jump_if(is_or, decided);
  top = top - 1;
  binary(2 + !is_or);
  truth();
  is_not_zero();
  jump(behind);
  put_label(decided);
  set(0, is_or);
  put_label(behind);
  top = top - 1;
  push_value(INT);
}

void binary(int least)
{
  int op;
  unary();
  while (level(token) >= least) {
    op = token;
    next();
    if (op == W_BOTH || op == W_EITHER) {
      shortcut(op == W_EITHER);
    } else {
      hold();
      binary(level(op) + 1);
      operate(op);
    }
  }
}

int common_type(int a, int b, int a_is_zero, int b_is_zero)    /* of the two results of ?: */
{
  if (t_kind[a] < POINTER && t_kind[b] < POINTER && a != VOID && b != VOID) {
    a = promoted(a);
    b = promoted(b);
    if (t_kind[b] > t_kind[a]) return b;
    return a;
  }
  if (a == VOID || b == VOID) return VOID;
  if (t_kind[b] == POINTER && (t_kind[a] != POINTER || a_is_zero || t_base[b] == VOID && !b_is_zero)) return b;
  return a;
}

void choose_known(int is_true)         /* ?: behind a constant condition: only one result is written */
{
  int type, zero, other;
  quiet = quiet + !is_true;
  expression();
  decay();
  zero = is_number(top) && e_value[top] == 0;
  quiet = quiet - !is_true;
  expect(W_COLON);
  quiet = quiet + is_true;
  conditional();
  decay();
  quiet = quiet - is_true;
  type = common_type(e_type[top - 1], e_type[top], zero, is_number(top) && e_value[top] == 0);
  other = top;
  top = top - 1;
  if (!is_true) {
    e_type[top] = e_type[other];
    e_place[top] = e_place[other];
    e_base[top] = e_base[other];
    e_value[top] = e_value[other];
    e_object[top] = e_object[other];
  }
  convert(type);
}

void conditional()
{
  int first, second, behind, a, zero, type, is_true;
  binary(1);
  if (!take(W_QUESTION)) return;
  decay();
  if (is_number(top)) {
    is_true = number_is_true();
    top = top - 1;
    choose_known(is_true);
    return;
  }
  second = new_label();
  first = new_label();
  behind = new_label();
  truth();
  jump_if(0, second);
  top = top - 1;
  expression();
  decay();
  zero = is_number(top) && e_value[top] == 0;
  if (e_type[top] != VOID) value();
  a = e_type[top];
  top = top - 1;
  jump(first);
  put_label(second);
  expect(W_COLON);
  conditional();
  decay();
  type = common_type(a, e_type[top], zero, is_number(top) && e_value[top] == 0);
  convert(type);
  if (type != VOID) value();
  top = top - 1;
  jump(behind);
  put_label(first);
  push_value(a);
  e_place[top] = is_struct(a);
  convert(type);
  put_label(behind);
}

void assignment()
{
  int op, type;
  conditional();
  op = token;
  if (op < W_ASSIGN || op > W_ASSIGN_OR) return;
  next();
  need_place();
  type = e_type[top];
  if (op == W_ASSIGN) {
    push_base();
    assignment();
  } else {
    op = op - W_ASSIGN_MULTIPLY + W_MULTIPLY;
    duplicate();
    hold();
    assignment();
    operate(op);
  }
  convert(type);
  store();
}

void expression()
{
  assignment();
  while (take(W_COMMA)) {
    top = top - 1;
    assignment();
  }
}

long constant()
{
  long n;
  quiet = quiet + 1;
  conditional();
  quiet = quiet - 1;
  if (!is_number(top)) error(sizeof("no constant"), "no constant");
  n = e_value[top];
  top = top - 1;
  return n;
}

long line_value()                      /* of the condition behind #if, its tokens begin at parsed */
{
  long n;
  in_condition = 1;
  go_to(parsed);
  n = constant();
  if (token != 0) error_at_name(sizeof("condition with"), "condition with", token);
  in_condition = 0;
  return n;
}
