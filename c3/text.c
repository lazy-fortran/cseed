#pragma checked
/* C3: translates a C program to A2. Written in the C that C2 knows: whole numbers, arrays and functions, every index checked.
   Input: an archive in the tar format. Its first file holds the commands, the others are the files of the program.
   An input that is no archive is one file of C.
   This part: limits, words, input, messages, names, output of text. */

enum { SOURCE = 120000000, CHARACTERS = 20000000, NAMES = 500000, HASHES = 65536, SPELL = 100000, FILES = 5000, FOLDERS = 100 };
enum { K_NAME = 1, K_NUMBER, K_TEXT, K_CHARACTER, K_OTHER };

/* Words with a meaning, in the order of enter_words in main. An operator with = follows the order of the operator without it */
enum { W_OPEN = 1, W_CLOSE, W_INDEX, W_INDEX_END, W_BEGIN, W_END, W_COMMA, W_SEMICOLON, W_COLON, W_QUESTION, W_POINT, W_ARROW, W_MORE,
       W_TILDE, W_NOT, W_INCREASE, W_DECREASE, W_HASH, W_PASTE,
       W_MULTIPLY, W_DIVIDE, W_REMAINDER, W_ADD, W_SUBTRACT, W_LEFT, W_RIGHT, W_AND, W_XOR, W_OR,
       W_LESS, W_GREATER, W_LESS_EQUAL, W_GREATER_EQUAL, W_EQUAL, W_NOT_EQUAL, W_BOTH, W_EITHER,
       W_ASSIGN, W_ASSIGN_MULTIPLY, W_ASSIGN_DIVIDE, W_ASSIGN_REMAINDER, W_ASSIGN_ADD, W_ASSIGN_SUBTRACT, W_ASSIGN_LEFT, W_ASSIGN_RIGHT,
       W_ASSIGN_AND, W_ASSIGN_XOR, W_ASSIGN_OR,
       W_TYPEDEF, W_EXTERN, W_STATIC, W_AUTO, W_REGISTER, W_INLINE, W_CONST, W_VOLATILE, W_RESTRICT,
       W_VOID, W_BOOL, W_CHAR, W_SHORT, W_INT, W_LONG, W_FLOAT, W_DOUBLE, W_SIGNED, W_UNSIGNED, W_STRUCT, W_UNION, W_ENUM,
       W_IF, W_ELSE, W_WHILE, W_DO, W_FOR, W_SWITCH, W_CASE, W_DEFAULT, W_BREAK, W_CONTINUE, W_RETURN, W_GOTO, W_SIZEOF,
       W_LIST, W_LIST_START, W_LIST_NEXT, W_IS_CONSTANT, W_DISTANCE,
       W_DEFINE, W_UNDEF, W_INCLUDE, W_IFDEF, W_IFNDEF, W_ELIF, W_ENDIF, W_ERROR, W_LINE, W_PRAGMA, W_DEFINED, W_REST, W_THIS_LINE, W_THIS_FILE,
       W_CHECKED, W_RUNTIME, W_FUNCTION_NAME, W_MAIN, W_START, W_ZERO, W_ONE,
       W_REAL_MULTIPLY, W_REAL_DIVIDE, W_REAL_ADD, W_REAL_SUBTRACT, W_REAL_LESS, W_REAL_LESS_EQUAL, W_REAL_EQUAL, W_REAL_ROUND,
       W_REAL_FROM_SINGLE, W_REAL_TO_SINGLE, W_REAL_FROM_WHOLE, W_REAL_FROM_UNSIGNED, W_REAL_TO_WHOLE, W_REAL_TO_UNSIGNED,
       W_REAL_FROM_LONG, W_REAL_TO_LONG, W_REAL_TO_LONG_HIGH,
       W_UNSIGNED_DIVIDE, W_UNSIGNED_REMAINDER };

int get_byte();
void put_byte(int byte);
void put_error_byte(int byte);
void stop(int status);

char source[SOURCE];
int source_end;

char spell[SPELL];                     /* the text that becomes a name next */
int spell_length;
char characters[CHARACTERS];           /* spelling of all names */
int characters_used;
int names, hash_name[HASHES], n_next[NAMES], n_place[NAMES], n_length[NAMES], n_kind[NAMES];
int n_file[NAMES], n_macro[NAMES], n_symbol[NAMES], n_tag[NAMES], n_object[NAMES], n_label[NAMES];

int files, f_name[FILES], f_place[FILES], f_end[FILES], f_token[FILES], f_token_end[FILES];
int folders, folder[FOLDERS];

int file, line;                        /* present place, for messages */

/* ------ Messages and output */

void say(int n, char s[n])
{
  int i;
  for (i = 0; i < n - 1; i = i + 1) put_error_byte(s[i]);
}

void say_number(int n)
{
  if (n > 9) say_number(n / 10);
  put_error_byte('0' + n % 10);
}

void say_name(int name)
{
  int i;
  for (i = 0; i < n_length[name]; i = i + 1) put_error_byte(characters[n_place[name] + i]);
}

void error_at_name(int n, char s[n], int name)
{
  say_name(f_name[file]);
  say(sizeof(":"), ":");
  say_number(line);
  say(sizeof(": "), ": ");
  say(n, s);
  if (name != 0) say(sizeof(": "), ": ");
  say_name(name);
  put_error_byte(10);
  stop(1);
}

void error(int n, char s[n])
{
  error_at_name(n, s, 0);
}

void limit(long n, long most)
{
  if (n >= most) error(sizeof("program too large"), "program too large");
}

void out(int n, char s[n])
{
  int i;
  for (i = 0; i < n - 1; i = i + 1) put_byte(s[i]);
}

void out_digit(int d)
{
  if (d > 9) put_byte('a' + d - 10); else put_byte('0' + d);
}

void out_digits(long n, int shift)     /* hexadecimal, from the digit at this bit downwards */
{
  while (shift > 0 && ((n >> shift) & 15) == 0) shift = shift - 4;
  while (shift >= 0) {
    out_digit((n >> shift) & 15);
    shift = shift - 4;
  }
}

void out_name(int name)
{
  int i;
  for (i = 0; i < n_length[name]; i = i + 1) put_byte(characters[n_place[name] + i]);
}

/* ------ Names: the same number for the same text */

int is_letter(int c)
{
  return c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c == '_' || c == '$';
}

int is_digit(int c)
{
  return c >= '0' && c <= '9';
}

int is_blank(int c)
{
  return c == ' ' || c >= 9 && c <= 13;
}

void add_character(int c)
{
  limit(spell_length, SPELL);
  spell[spell_length] = c;
  spell_length = spell_length + 1;
}

void add_name(int name)
{
  int i;
  for (i = 0; i < n_length[name]; i = i + 1) add_character(characters[n_place[name] + i]);
}

void add_number(int n)
{
  if (n > 9) add_number(n / 10);
  add_character('0' + n % 10);
}

int kind_of_spell()
{
  int c;
  c = spell[0];
  if (c == 'L' && spell_length > 1) c = spell[1];
  if (c == '"') return K_TEXT;
  if (c == '\'' && spell_length > 1) return K_CHARACTER;
  c = spell[0];
  if (is_letter(c)) return K_NAME;
  if (is_digit(c) || c == '.' && spell_length > 1 && is_digit(spell[1])) return K_NUMBER;
  return K_OTHER;
}

int name_of_spell(int may_be_new)      /* 0 if it is new and may not be */
{
  int hash, i, name, same;
  hash = spell_length;
  for (i = 0; i < spell_length; i = i + 1) hash = (hash * 31 + spell[i]) & (HASHES - 1);
  for (name = hash_name[hash]; name != 0; name = n_next[name]) {
    same = n_length[name] == spell_length;
    for (i = 0; same && i < spell_length; i = i + 1) same = characters[n_place[name] + i] == spell[i];
    if (same) return name;
  }
  if (!may_be_new) return 0;
  names = names + 1;
  limit(names, NAMES);
  limit(characters_used + spell_length, CHARACTERS);
  n_place[names] = characters_used;
  n_length[names] = spell_length;
  n_kind[names] = kind_of_spell();
  n_next[names] = hash_name[hash];
  hash_name[hash] = names;
  for (i = 0; i < spell_length; i = i + 1) characters[characters_used + i] = spell[i];
  characters_used = characters_used + spell_length;
  return names;
}

int new_name()
{
  int name;
  name = name_of_spell(1);
  spell_length = 0;
  return name;
}

void enter_words(int n, char s[n])     /* in the order of W_..., a blank behind each */
{
  int i;
  for (i = 0; i < n - 1; i = i + 1) if (s[i] == ' ') new_name(); else add_character(s[i]);
}

/* ------ The archive */

void read_source()
{
  int c;
  for (c = get_byte(); c >= 0; c = get_byte()) {
    limit(source_end + 100000, SOURCE);
    source[source_end] = c;
    source_end = source_end + 1;
  }
}

int new_file(int name, int place, int end)
{
  files = files + 1;
  limit(files, FILES);
  f_name[files] = name;
  f_place[files] = place;
  f_end[files] = end;
  n_file[name] = files;
  return files;
}

void add_field(int place, int size)    /* a text in the head of a file in the archive */
{
  int i;
  for (i = 0; i < size && source[place + i] != 0; i = i + 1) add_character(source[place + i]);
}

void read_archive()                    /* the files get the numbers 1, 2, ... */
{
  int at, size, i;
  if (source_end < 512 || source[257] != 'u' || source[258] != 's' || source[259] != 't') {
    add_character('-');
    new_file(new_name(), 0, source_end);
    return;
  }
  at = 0;
  while (at + 512 <= source_end && source[at] != 0) {
    size = 0;
    for (i = 124; i < 136; i = i + 1) if (is_digit(source[at + i])) size = size * 8 + source[at + i] - '0';
    if (source[at + 345] != 0) {
      add_field(at + 345, 155);
      add_character('/');
    }
    add_field(at, 100);
    new_file(new_name(), at + 512, at + 512 + size);
    at = at + 512 + (size + 511) / 512 * 512;
  }
}
