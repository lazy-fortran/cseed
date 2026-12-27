/* Real numbers and unsigned division with whole numbers of 64 bits. C3 calculates constants with it, and every translated
   program that needs it contains the same file. The bits of a number are those of IEEE 754: sign, exponent, fraction. */

long __real_exponent;                  /* second result of __real_open */

long __bit(long n)
{
  long one;
  one = 1;
  return one << n;
}

long __below(long a, long b)           /* a < b without sign */
{
  return (a ^ __bit(63)) < (b ^ __bit(63));
}

long __divide(long a, long b)          /* without sign */
{
  long q, r;
  if (b < 0) return !__below(a, b);
  if (a >= 0) return a / b;
  q = ((a >> 1) & (__bit(63) - 1)) / b * 2;
  r = a - q * b;
  return q + !__below(r, b);
}

long __remainder(long a, long b)
{
  return a - __divide(a, b) * b;
}

long __half(long n, long shift)        /* n / 2^shift, n >= 0. The last bit also stands for all that is lost */
{
  if (shift > 62) return n != 0;
  return (n >> shift) | (n & (__bit(shift) - 1)) != 0;
}

/* n * 2^(exponent - 62), n >= 0, rounded to a number whose fraction has these bits. most: largest exponent */
long __real_close(long sign, long exponent, long n, long bits, long most)
{
  long drop, low, half;
  sign = sign * (most + 1) << bits;
  if (n == 0) return sign;
  while (n < __bit(62)) {
    n = n * 2;
    exponent = exponent - 1;
  }
  exponent = exponent + most / 2;
  if (exponent < 1) {
    n = __half(n, 1 - exponent);
    exponent = 1;
  }
  drop = 62 - bits;
  half = __bit(drop - 1);
  low = n & (__bit(drop) - 1);
  n = n >> drop;
  if (low > half || low == half && (n & 1) == 1) n = n + 1;
  if (exponent < most) n = n + ((exponent - 1) << bits);
  if (exponent >= most || n > most << bits) n = most << bits;
  return n | sign;
}

long __real_make(long sign, long exponent, long n)
{
  return __real_close(sign, exponent, n, 52, 2047);
}

long __real_sign(long x)
{
  return x < 0;
}

long __real_size(long x)               /* without sign */
{
  return x & (__bit(63) - 1);
}

long __real_infinite()
{
  return __bit(62) + (__bit(62) - __bit(52));
}

long __real_unknown(long x)            /* not a number */
{
  return __real_size(x) > __real_infinite();
}

long __real_special(long x)
{
  return __real_size(x) >= __real_infinite();
}

long __real_open(long x)               /* n with 2^52 <= n < 2^53 or 0, the number is n * 2^__real_exponent */
{
  long n;
  __real_exponent = (x >> 52) & 2047;
  n = x & (__bit(52) - 1);
  if (__real_exponent > 0) n = n + __bit(52); else __real_exponent = 1;
  __real_exponent = __real_exponent - 1075;
  if (n == 0) return 0;
  while (n < __bit(52)) {
    n = n * 2;
    __real_exponent = __real_exponent - 1;
  }
  return n;
}

long __real_add(long a, long b)
{
  long m, n, e, f, sum;
  if (__real_special(a) || __real_special(b)) {
    if (__real_unknown(a)) return a;
    if (__real_unknown(b)) return b;
    if (!__real_special(b)) return a;
    if (!__real_special(a) || a == b) return b;
    return __real_infinite() + 1;
  }
  m = __real_open(a) << 9;
  e = __real_exponent;
  n = __real_open(b) << 9;
  f = __real_exponent;
  if (m == 0) e = f;
  if (n == 0) f = e;
  if (e < f) {
    m = __half(m, f - e);
    e = f;
  } else {
    n = __half(n, e - f);
  }
  if (a < 0) m = 0 - m;
  if (b < 0) n = 0 - n;
  sum = m + n;
  if (sum < 0) return __real_make(1, e + 53, 0 - sum);
  return __real_make(sum == 0 && a < 0 && b < 0, e + 53, sum);
}

long __real_subtract(long a, long b)
{
  return __real_add(a, b ^ __bit(63));
}

long __real_multiply(long a, long b)
{
  long m, n, e, high, middle, low, sign, part;
  sign = __real_sign(a ^ b);
  if (__real_unknown(a)) return a;
  if (__real_unknown(b)) return b;
  if (__real_special(a) || __real_special(b)) {
    if (__real_size(a) == 0 || __real_size(b) == 0) return __real_infinite() + 1;
    return __real_infinite() | sign << 63;
  }
  m = __real_open(a);
  e = __real_exponent;
  n = __real_open(b);
  e = e + __real_exponent;
  part = __bit(26);
  middle = (m / part) * (n % part) + (m % part) * (n / part);
  low = (middle % part) * part + (m % part) * (n % part);
  high = (m / part) * (n / part) + middle / part + (low >> 52);
  low = low & (__bit(52) - 1);         /* the product is high * 2^52 + low */
  return __real_make(sign, e + 106, high << 8 | __half(low, 44));
}

long __real_divide(long a, long b)
{
  long m, n, e, q, i, sign;
  sign = __real_sign(a ^ b) << 63;
  if (__real_unknown(a)) return a;
  if (__real_unknown(b)) return b;
  if (__real_special(a)) {
    if (__real_special(b)) return __real_infinite() + 1;
    return __real_infinite() | sign;
  }
  if (__real_special(b)) return sign;
  if (__real_size(b) == 0) {
    if (__real_size(a) == 0) return __real_infinite() + 1;
    return __real_infinite() | sign;
  }
  m = __real_open(a);
  e = __real_exponent;
  n = __real_open(b);
  e = e - __real_exponent;
  q = 0;
  for (i = 0; i < 62; i = i + 1) {
    q = q * 2;
    if (m >= n) {
      q = q + 1;
      m = m - n;
    }
    m = m * 2;
  }
  return __real_make(__real_sign(a ^ b), e + 1, q | m != 0);
}

long __real_order(long x)              /* whole numbers in the same order */
{
  if (x < 0) return __bit(63) - x;
  return x;
}

long __real_less(long a, long b)
{
  return !__real_unknown(a) && !__real_unknown(b) && __real_order(a) < __real_order(b);
}

long __real_less_equal(long a, long b)
{
  return !__real_unknown(a) && !__real_unknown(b) && __real_order(a) <= __real_order(b);
}

long __real_equal(long a, long b)
{
  return !__real_unknown(a) && !__real_unknown(b) && __real_order(a) == __real_order(b);
}

long __real_from_unsigned(long n)
{
  if (n < 0) return __real_make(0, 63, __half(n ^ __bit(63), 1) | __bit(62));
  return __real_make(0, 62, n);
}

long __real_from_whole(long n)
{
  if (n < 0) return __real_from_unsigned(0 - n) | __bit(63);
  return __real_from_unsigned(n);
}

long __real_to_whole(long x)           /* toward zero */
{
  long n;
  n = __real_open(x);
  if (__real_exponent > 10) return __bit(63);
  if (__real_exponent >= 0) n = n << __real_exponent;
  else if (__real_exponent < 0 - 52) n = 0;
  else n = n >> (0 - __real_exponent);
  if (x < 0) return 0 - n;
  return n;
}

long __real_to_unsigned(long x)
{
  long limit;
  limit = __real_from_unsigned(__bit(63));
  if (x < limit) return __real_to_whole(x);
  return __real_to_whole(__real_subtract(x, limit)) ^ __bit(63);
}

/* Numbers of 32 bits are calculated with 64 bits and rounded afterwards, which gives the same */
long __real_from_single(long x)
{
  long exponent, n, sign;
  sign = (x >> 31) & 1;
  exponent = (x >> 23) & 255;
  n = x & (__bit(23) - 1);
  if (exponent == 255) return __real_infinite() | sign << 63 | n << 29;
  if (exponent == 0) return __real_make(sign, 62 - 149, n);
  return __real_make(sign, exponent + 62 - 150, n + __bit(23));
}

long __real_to_single(long x)
{
  long n;
  n = __real_open(x);
  if (__real_unknown(x)) n = 255 * __bit(23) + ((x >> 29) & (__bit(23) - 1)) | __bit(22);
  else return __real_close(__real_sign(x), __real_exponent + 62, n, 23, 255);
  return n | __real_sign(x) << 31;
}

/* Numbers of 80 bits are calculated with 64 bits. In memory they have a fraction of 64 bits, and behind it 16 bits */
long __real_from_long(long n, long high)
{
  long exponent, sign;
  exponent = high & 32767;
  sign = (high >> 15) & 1;
  if (exponent == 32767) return __real_infinite() | sign << 63 | (n & (__bit(63) - 1)) != 0;
  if (n == 0) return sign << 63;
  if (n < 0) return __real_make(sign, exponent - 16383, __half(n ^ __bit(63), 1) | __bit(62));
  return __real_make(sign, exponent - 16384, n);
}

long __real_to_long(long x)            /* the fraction */
{
  if (__real_unknown(x)) return __bit(63) + __bit(62);
  if (__real_special(x)) return __bit(63);
  return __real_open(x) << 11;
}

long __real_to_long_high(long x)
{
  long sign;
  sign = __real_sign(x) << 15;
  if (__real_special(x)) return sign + 32767;
  if (__real_open(x) == 0) return sign;
  return sign + __real_exponent + 52 + 16383;
}

long __real_round(long x)
{
  return __real_from_single(__real_to_single(x));
}
