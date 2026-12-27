/* Types and names in scope. The basic types have the numbers of their kinds, in the order of the usual conversions. */

enum { TYPES = 400000, SYMBOLS = 200000, MEMBERS = 400000, OBJECTS = 1000000 };
enum { VOID = 1, BOOL, CHAR, UNSIGNED_CHAR, SHORT, UNSIGNED_SHORT, INT, UNSIGNED, LONG, UNSIGNED_LONG, FLOAT, DOUBLE, LONG_DOUBLE, POINTER, ARRAY, FUNCTION, STRUCT, UNION };
enum { ARGUMENTS_KNOWN = 0, ARGUMENTS_OLD, ARGUMENTS_MORE };       /* t_count of a function */
enum { S_TYPE = 1, S_CONSTANT, S_LOCAL, S_DYNAMIC, S_OBJECT };     /* dynamic: a local array whose length the program calculates */
enum { O_FUNCTION = 1, O_VARIABLE, O_TEXT };

int types, t_kind[TYPES], t_base[TYPES], t_align[TYPES], t_pointer[TYPES];
long t_size[TYPES];                    /* -1 if it is not known */
int t_count[TYPES];                    /* elements of an array */
int t_first[TYPES];                    /* first member or argument. Array without known length: place of the expression in its [ ] */

int members, m_member[MEMBERS], m_type[MEMBERS], m_next[MEMBERS], m_place[MEMBERS], m_bit[MEMBERS], m_width[MEMBERS];

int symbols, s_name[SYMBOLS], s_class[SYMBOLS], s_type[SYMBOLS], s_before[SYMBOLS], s_is_tag[SYMBOLS];
long s_value[SYMBOLS];                 /* number, place in the frame, or object */

/* What lives as long as the program: functions, variables, texts */
int objects, o_name[OBJECTS], o_kind[OBJECTS], o_static[OBJECTS], o_defined[OBJECTS], o_used[OBJECTS];
int o_place[OBJECTS];                  /* variable: distance in the global variables, 0 = not known. Text: first character */
int o_size[OBJECTS], o_by_name[OBJECTS];    /* o_by_name: used before the place was known */
int globals;

int token, here;                       /* present token of p_name */
int in_condition;                      /* of #if */

/* ------ Tokens */

void next()
{
  here = here + 1;
  token = p_name[here];
  if (!in_condition) {
    line = p_line[here];
    file = p_file[here];
  }
}

void go_to(int place)
{
  here = place - 1;
  next();
}

int take(int name)
{
  if (token != name) return 0;
  next();
  return 1;
}

void expect(int name)
{
  if (!take(name)) error_at_name(sizeof("missing"), "missing", name);
}

int take_name()
{
  int name;
  name = token;
  if (name == 0 || n_kind[name] != K_NAME || name <= W_DISTANCE) error_at_name(sizeof("name expected instead of"), "name expected instead of", name);
  next();
  return name;
}

void skip_to_end(int open, int close)  /* the present token is the opening one */
{
  int depth;
  depth = 0;
  while (1) {
    if (token == 0) error_at_name(sizeof("missing"), "missing", close);
    if (token == open) depth = depth + 1;
    if (token == close) depth = depth - 1;
    next();
    if (depth == 0) return;
  }
}

/* ------ Types */

int new_type(int kind, int base, long size, int align)
{
  types = types + 1;
  limit(types, TYPES);
  t_kind[types] = kind;
  t_base[types] = base;
  t_size[types] = size;
  t_align[types] = align;
  t_count[types] = 0;
  t_first[types] = 0;
  t_pointer[types] = 0;
  return types;
}

void basic_types()                     /* those of the last file are forgotten */
{
  int kind, size;
  types = 0;
  members = 0;
  for (kind = VOID; kind <= LONG_DOUBLE; kind = kind + 1) {
    size = 8;
    if (kind <= UNSIGNED_CHAR) size = 1;
    if (kind == SHORT || kind == UNSIGNED_SHORT) size = 2;
    if (kind == INT || kind == UNSIGNED || kind == FLOAT) size = 4;
    if (kind == LONG_DOUBLE) size = 16;
    new_type(kind, 0, size, size);
  }
}

int pointer_to(int type)
{
  if (t_pointer[type] == 0) t_pointer[type] = new_type(POINTER, type, 8, 8);
  return t_pointer[type];
}

long size_of(int type)
{
  if (t_size[type] < 0) error(sizeof("the size of this type is not known"), "the size of this type is not known");
  return t_size[type];
}

int array_of(int type, int count)      /* count < 0: not known */
{
  int array;
  array = new_type(ARRAY, type, count * size_of(type), t_align[type]);
  if (count < 0) t_size[array] = 0 - 1;
  t_count[array] = count;
  return array;
}

int is_struct(int type)
{
  return t_kind[type] >= STRUCT;
}

int is_real(int type)
{
  return t_kind[type] >= FLOAT && t_kind[type] <= LONG_DOUBLE;
}

int is_unsigned(int type)
{
  return t_kind[type] >= POINTER || t_kind[type] % 2 == 0;
}

int promoted(int type)
{
  if (t_kind[type] < INT) return INT;
  return type;
}

int size_as_argument(int type)
{
  if (is_struct(type)) return (size_of(type) + 7) / 8 * 8;
  return 8;
}

long round_up(long n, long part)
{
  return (n + part - 1) / part * part;
}

int new_member(int name, int type)
{
  members = members + 1;
  limit(members, MEMBERS);
  m_member[members] = name;
  m_type[members] = type;
  m_next[members] = 0;
  m_place[members] = 0;
  m_bit[members] = 0;
  m_width[members] = 0;
  return members;
}

/* ------ Names in scope */

int new_symbol(int name, int class, int type, long value)
{
  symbols = symbols + 1;
  limit(symbols, SYMBOLS);
  s_name[symbols] = name;
  s_class[symbols] = class;
  s_type[symbols] = type;
  s_value[symbols] = value;
  s_is_tag[symbols] = 0;
  s_before[symbols] = n_symbol[name];
  n_symbol[name] = symbols;
  return symbols;
}

int new_tag(int name, int type)
{
  int s;
  s = new_symbol(name, S_TYPE, type, 0);
  n_symbol[name] = s_before[s];
  s_is_tag[s] = 1;
  s_before[s] = n_tag[name];
  n_tag[name] = s;
  return s;
}

void leave_scope(int count)            /* the symbols behind this number are no longer known */
{
  int name;
  while (symbols > count) {
    name = s_name[symbols];
    if (s_is_tag[symbols]) n_tag[name] = s_before[symbols]; else n_symbol[name] = s_before[symbols];
    symbols = symbols - 1;
  }
}

/* ------ Objects */

int new_object(int name, int kind)
{
  objects = objects + 1;
  limit(objects, OBJECTS);
  o_name[objects] = name;
  o_kind[objects] = kind;
  return objects;
}

int object_named(int name, int kind)   /* the same one in all files */
{
  if (n_object[name] == 0) n_object[name] = new_object(name, kind);
  return n_object[name];
}

void place_object(int object, int type)
{
  int align;
  align = t_align[type];
  if (t_size[type] >= 16) align = 16;
  limit(globals + size_of(type), 1000000000);
  globals = round_up(globals, align);
  o_place[object] = globals;
  globals = globals + size_of(type);
}
