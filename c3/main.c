/* The whole program */

void out_byte(int n)
{
  out_digit((n >> 4) & 15);
  out_digit(n & 15);
}

void out_bytes_of_image()              /* "zeros" only at multiples of 4, as every instruction on RISC-V and ARM */
{
  int i, zeros;
  i = 0;
  while (i < image_end) {
    zeros = 0;
    if ((i & 3) == 0) {
      while (i + zeros < image_end && image[i + zeros] == 0) zeros = zeros + 1;
    }
    zeros = zeros - (zeros & 3);
    if (zeros > 0) {
      out(sizeof("\nzeros "), "\nzeros ");
      out_digits(zeros, 28);
      put_byte(10);
      i = i + zeros;
    } else {
      out_byte(image[i]);
      put_byte(' ');
      i = i + 1;
    }
  }
  put_byte(10);
}

/* The program begins here: memory for the global variables, their first content, the addresses in it, then the first function */
void write_start()
{
  int i, start;
  out(sizeof(":memory\npush t0\nset t0 "), ":memory\npush t0\nset t0 ");
  out_digits(globals, 28);
  out(sizeof("\nstack_to t1\nload64 t1 t1 0\nload64 t1 t1 18\ncall_address t1\ncopy t6 t0\n"),
      "\nstack_to t1\nload64 t1 t1 0\nload64 t1 t1 18\ncall_address t1\ncopy t6 t0\n");
  out(sizeof("copy t1 t6\naddress t0 image\nset t2 "), "copy t1 t6\naddress t0 image\nset t2 ");
  out_digits(image_end, 28);
  out(sizeof("\ncall x_copy\npop t0\nstore64 t0 t6 0\n"), "\ncall x_copy\npop t0\nstore64 t0 t6 0\n");
  for (i = 0; i < addresses; i = i + 1) {
    top = 0;
    push_operand(LONG, 1, B_GLOBAL, a_place[i]);
    push_operand(LONG, 0, a_base[i], a_value[i]);
    e_object[top] = a_object[i];
    store();
  }
  start = n_object[W_START];
  if (start == 0) start = object_named(W_MAIN, O_FUNCTION);
  emit(I_CALL, 0, 0, start);
  plain(sizeof("push t0\ncall f_stop\n:image\n"), "push t0\ncall f_stop\n:image\n");
  out_bytes_of_image();
}

void write_objects()
{
  int o, i;
  for (o = 1; o <= objects; o = o + 1) {
    if (o_kind[o] == O_TEXT && o_used[o]) {
      put_byte(':');
      out_object(o);
      put_byte(10);
      for (i = 0; i < o_size[o]; i = i + 1) {
        out_byte(text[o_place[o] + i]);
        put_byte(' ');
      }
      put_byte(10);
    }
    if (o_kind[o] == O_VARIABLE && o_used[o] && !o_defined[o]) error_at_name(sizeof("not defined"), "not defined", o_name[o]);
    if (o_by_name[o]) {
      put_byte(':');
      out_object(o);
      put_byte(10);
      for (i = 0; i < 4; i = i + 1) {
        out_byte(o_place[o] >> 8 * i);
        put_byte(' ');
      }
      put_byte(10);
    }
  }
}

void translate(int number)
{
  int i;
  basic_types();
  preprocess(number);
  if (is_runtime) {                    /* its variables and labels are apart from those of the program */
    globals = 256;
    labels = __bit(30);
  } else if (labels == 0) {
    out(sizeof("jump memory\n"), "jump memory\n");
  }
  go_to(0);
  while (token != 0) {
    if (!take(W_SEMICOLON) && declaration(0)) {
      for (i = 0; i < gotos; i = i + 1) n_label[g_name[i]] = 0;
      gotos = 0;
    }
  }
  leave_scope(0);
}

void write_tokens(int number)
{
  int i;
  basic_types();
  preprocess(number);
  for (i = 0; i < parsed; i = i + 1) {
    out_name(p_name[i]);
    put_byte(10);
  }
}

/* ------ Commands */

int only_tokens;                       /* -E */
int c_at, c_end;                       /* place in the first file of the archive */

int next_command()                     /* to spell. 0 at the end */
{
  spell_length = 0;
  while (c_at < c_end && is_blank(source[c_at])) c_at = c_at + 1;
  while (c_at < c_end && !is_blank(source[c_at])) {
    add_character(source[c_at]);
    c_at = c_at + 1;
  }
  return spell_length;
}

void add_source(int n, char s[n])      /* to the text that every file begins with */
{
  int i;
  limit(source_end + n, SOURCE);
  for (i = 0; i < n - 1; i = i + 1) source[source_end + i] = s[i];
  source_end = source_end + n - 1;
  f_end[0] = source_end;
  f_token_end[0] = 0;
}

void first_definitions()
{
  f_place[0] = source_end;
  add_source(sizeof("#define __STDC__ 1\n#define __cseed__ 1\n#define __inline inline\n#define __inline__ inline\n"),
                    "#define __STDC__ 1\n#define __cseed__ 1\n#define __inline inline\n#define __inline__ inline\n");
  add_source(sizeof("#define __const const\n#define __signed__ signed\n#define __volatile volatile\n#define __volatile__ volatile\n#define __restrict restrict\n#define __extension__\n#define __FUNCTION__ __func__\n#define __SIZE_TYPE__ unsigned long\n#define __attribute__(x)\n"),
                    "#define __const const\n#define __signed__ signed\n#define __volatile volatile\n#define __volatile__ volatile\n#define __restrict restrict\n#define __extension__\n#define __FUNCTION__ __func__\n#define __SIZE_TYPE__ unsigned long\n#define __attribute__(x)\n");
}

void option_value()                    /* to spell what stands behind the letter of the option, or the next command */
{
  int i;
  if (spell_length == 2) {
    next_command();
  } else {
    for (i = 2; i < spell_length; i = i + 1) spell[i - 2] = spell[i];
    spell_length = spell_length - 2;
  }
}

void definition_command()              /* NAME or NAME=VALUE is in spell */
{
  int i, c;
  add_source(sizeof("#define "), "#define ");
  c = 0;
  for (i = 0; i < spell_length; i = i + 1) {
    if (spell[i] == '=' && c != '=') {
      c = '=';
      spell[i] = ' ';
    }
    source[source_end] = spell[i];
    source_end = source_end + 1;
  }
  if (c == 0) add_source(sizeof(" 1"), " 1");
  add_source(sizeof("\n"), "\n");
}

void commands()
{
  int name;
  c_at = f_place[1];
  c_end = f_end[1];
  while (next_command()) {
    if (spell[0] == '-' && spell[1] == 'E') {
      only_tokens = 1;
    } else if (spell[0] == '-' && spell[1] == 'D') {
      option_value();
      definition_command();
    } else if (spell[0] == '-' && spell[1] == 'N') {
      folders = 0;
      first_definitions();
    } else if (spell[0] == '-' && spell[1] == 'I') {
      option_value();
      folder[folders] = new_name();
      folders = folders + 1;
    } else {
      name = new_name();
      if (n_file[name] == 0) error_at_name(sizeof("file not found"), "file not found", name);
      if (only_tokens) write_tokens(n_file[name]); else translate(n_file[name]);
    }
  }
}

int main()
{
  enter_words(sizeof("( ) [ ] { } , ; : ? . -> ... ~ ! ++ -- # ## * / % + - << >> & ^ | < > <= >= == != && || = *= /= %= += -= <<= >>= &= ^= |= "),
              "( ) [ ] { } , ; : ? . -> ... ~ ! ++ -- # ## * / % + - << >> & ^ | < > <= >= == != && || = *= /= %= += -= <<= >>= &= ^= |= ");
  enter_words(sizeof("typedef extern static auto register inline const volatile restrict void _Bool char short int long float double signed unsigned struct union enum "),
              "typedef extern static auto register inline const volatile restrict void _Bool char short int long float double signed unsigned struct union enum ");
  enter_words(sizeof("if else while do for switch case default break continue return goto sizeof "),
              "if else while do for switch case default break continue return goto sizeof ");
  enter_words(sizeof("__builtin_va_list __builtin_va_start __builtin_va_arg __builtin_constant_p __builtin_offsetof "),
              "__builtin_va_list __builtin_va_start __builtin_va_arg __builtin_constant_p __builtin_offsetof ");
  enter_words(sizeof("define undef include ifdef ifndef elif endif error line pragma defined __VA_ARGS__ __LINE__ __FILE__ checked runtime __func__ main _ffc_start 0 1 "),
              "define undef include ifdef ifndef elif endif error line pragma defined __VA_ARGS__ __LINE__ __FILE__ checked runtime __func__ main _ffc_start 0 1 ");
  enter_words(sizeof("__real_multiply __real_divide __real_add __real_subtract __real_less __real_less_equal __real_equal __real_round "),
              "__real_multiply __real_divide __real_add __real_subtract __real_less __real_less_equal __real_equal __real_round ");
  enter_words(sizeof("__real_from_single __real_to_single __real_from_whole __real_from_unsigned __real_to_whole __real_to_unsigned "),
              "__real_from_single __real_to_single __real_from_whole __real_from_unsigned __real_to_whole __real_to_unsigned ");
  enter_words(sizeof("__real_from_long __real_to_long __real_to_long_high __divide __remainder "),
              "__real_from_long __real_to_long __real_to_long_high __divide __remainder ");
  read_source();
  read_archive();
  first_definitions();
  globals = 512;                       /* the table of operations, and memory for the runtime */
  text_bytes = 1;
  if (files == 1) {
    translate(1);
  } else {
    commands();
  }
  if (only_tokens) return 0;
  if (is_runtime) {
    flush();
    limit(globals, 512);
    return 0;
  }
  write_start();
  write_objects();
  return 0;
}
