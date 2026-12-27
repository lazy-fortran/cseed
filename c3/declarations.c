/* Declarations, initial values, functions */

enum { IMAGE = 64000000, ADDRESSES = 2000000 };

char image[IMAGE];                     /* first content of the global variables */
int image_end;
int addresses, a_place[ADDRESSES], a_base[ADDRESSES], a_object[ADDRESSES];     /* addresses in the image */
long a_value[ADDRESSES];

int storage;                           /* W_TYPEDEF, W_EXTERN, W_STATIC, W_INLINE for extern inline, or 0 of the last declaration */
int declared;                          /* name in the last declarator, 0 if it has none */
int in_static;                         /* initial values go to the image */

int declarator(int type);
int specifiers();

int starts_type(int name)
{
  int s;
  if (name >= W_TYPEDEF && name <= W_ENUM || name == W_LIST) return 1;
  s = n_symbol[name];
  return s != 0 && s_class[s] == S_TYPE;
}

int type_name()                        /* a type without name, as in a cast */
{
  return declarator(specifiers());
}

/* ------ struct, union and enum */

void struct_members(int type)          /* behind { */
{
  long bits, unit, end, width;
  int base, last, m, member_type, align, more;
  bits = 0;
  end = 0;
  last = 0;
  align = 1;
  while (!take(W_END)) {
    base = specifiers();
    more = token != W_SEMICOLON || is_struct(base);
    while (more) {
      declared = 0;
      member_type = base;
      if (token != W_COLON && token != W_SEMICOLON) member_type = declarator(base);
      if (t_kind[type] == UNION) bits = 0;
      m = new_member(declared, member_type);
      if (last == 0) t_first[type] = m; else m_next[last] = m;
      last = m;
      if (t_kind[member_type] == ARRAY && t_count[member_type] < 0 && p_name[t_first[member_type]] == W_INDEX_END) unit = 0; else unit = 8 * size_of(member_type);
      if (take(W_COLON)) {
        width = constant();
        m_width[m] = width;
        if (width == 0 || bits / unit != (bits + width - 1) / unit) bits = round_up(bits, unit);
        m_place[m] = bits / unit * unit / 8;
        m_bit[m] = bits % unit;
        unit = width;
        if (width == 0) m_type[m] = INT;
      } else {
        bits = round_up(bits, 8 * t_align[member_type]);
        m_place[m] = bits / 8;
      }
      if (t_align[member_type] > align && (declared || is_struct(member_type))) align = t_align[member_type];
      bits = bits + unit;
      if (bits > end) end = bits;
      more = take(W_COMMA);
    }
    expect(W_SEMICOLON);
  }
  t_align[type] = align;
  t_size[type] = round_up(end, 8 * align) / 8;
}

int struct_type(int kind)              /* behind struct or union */
{
  int name, s, type;
  name = 0;
  if (token != W_BEGIN) name = take_name();
  s = n_tag[name];
  type = 0;
  if (s != 0) type = s_type[s];
  if (type == 0 || token == W_BEGIN && (name == 0 || t_size[type] >= 0)) {
    type = new_type(kind, 0, 0 - 1, 1);
    if (name != 0) new_tag(name, type);
  }
  if (take(W_BEGIN)) struct_members(type);
  return type;
}

int enum_type()                        /* behind enum */
{
  int name, s, type;
  long n;
  name = 0;
  if (token != W_BEGIN) name = take_name();
  if (!take(W_BEGIN)) {
    s = n_tag[name];
    if (s == 0) return UNSIGNED;
    return s_type[s];
  }
  n = 0;
  type = UNSIGNED;
  while (!take(W_END)) {
    s = new_symbol(take_name(), S_CONSTANT, INT, 0);
    if (take(W_ASSIGN)) n = constant();
    s_value[s] = n;
    if (n < 0) type = INT;
    n = n + 1;
    if (token != W_END) expect(W_COMMA);
  }
  if (name != 0) new_tag(name, type);
  return type;
}

/* ------ Types in declarations */

int specifiers()                       /* the type before the first declarator, also sets storage */
{
  int type, longs, sign, word, own_storage;
  type = 0;
  longs = 0;
  sign = 0;
  own_storage = 0;
  while (1) {
    word = token;
    if (word == W_INLINE && own_storage == W_EXTERN) {
      own_storage = W_INLINE;
      next();
    } else if (word >= W_TYPEDEF && word <= W_STATIC) {
      own_storage = word;
      next();
    } else if (word >= W_AUTO && word <= W_RESTRICT) {
      next();
    } else if (word == W_LONG || word == W_SHORT) {
      longs = longs + 1;
      if (word == W_SHORT) longs = 0 - 1;
      next();
    } else if (word == W_SIGNED || word == W_UNSIGNED) {
      sign = word;
      next();
    } else if (word == W_STRUCT || word == W_UNION) {
      next();
      type = struct_type(STRUCT + (word == W_UNION));
    } else if (word == W_ENUM) {
      next();
      type = enum_type();
    } else if (word >= W_VOID && word <= W_DOUBLE || word == W_LIST) {
      next();
      if (word == W_VOID) type = VOID;
      if (word == W_BOOL) type = BOOL;
      if (word == W_CHAR) type = CHAR;
      if (word == W_INT) type = INT;
      if (word == W_FLOAT) type = FLOAT;
      if (word == W_DOUBLE) type = DOUBLE;
      if (word == W_LIST) type = pointer_to(CHAR);
    } else if (type == 0 && longs == 0 && sign == 0 && word != 0 && starts_type(word)) {
      type = s_type[n_symbol[word]];
      next();
    } else {
      storage = own_storage;
      if (type == 0 && longs == 0 && sign == 0) {
        if (storage == 0 && here > 0 && p_name[here - 1] != W_CONST && n_kind[word] != K_NAME) error_at_name(sizeof("type expected instead of"), "type expected instead of", word);
        return INT;                    /* C90 */
      }
      if (type == 0 || type == INT) {
        type = INT;
        if (longs > 0) type = LONG;
        if (longs < 0) type = SHORT;
      }
      if (type == DOUBLE && longs > 0) type = LONG_DOUBLE;
      return type + (sign == W_UNSIGNED);
    }
  }
}

int new_function(int result, int kind)
{
  int type;
  type = new_type(FUNCTION, result, 1, 1);
  t_count[type] = kind;
  return type;
}

int function_type(int result)          /* behind ( */
{
  int type, last, m, argument, old_storage, old_declared, count;
  count = symbols;
  type = new_function(result, ARGUMENTS_KNOWN);
  old_storage = storage;
  old_declared = declared;
  last = 0;
  if (token == W_CLOSE || !starts_type(token)) t_count[type] = ARGUMENTS_OLD;
  if (token == W_VOID && p_name[here + 1] == W_CLOSE) next();
  while (token != W_CLOSE) {
    if (take(W_MORE)) {
      t_count[type] = ARGUMENTS_MORE;
    } else {
      declared = 0;
      if (t_count[type] == ARGUMENTS_OLD) {
        declared = take_name();
        argument = INT;
      } else {
        argument = declarator(specifiers());
      }
      if (t_kind[argument] == ARRAY) argument = pointer_to(t_base[argument]);
      if (t_kind[argument] == FUNCTION) argument = pointer_to(argument);
      m = new_member(declared, argument);
      if (declared) new_symbol(declared, S_LOCAL, argument, 0);
      if (last == 0) t_first[type] = m; else m_next[last] = m;
      last = m;
    }
    if (token != W_CLOSE) expect(W_COMMA);
  }
  next();
  leave_scope(count);
  storage = old_storage;
  declared = old_declared;
  return type;
}

int behind_name(int type)              /* [ ] and ( ) of a declarator */
{
  int count, start;
  if (take(W_INDEX)) {
    count = 0 - 1;
    start = here;
    if (token != W_INDEX_END) {
      quiet = quiet + 1;
      conditional();
      quiet = quiet - 1;
      if (is_number(top)) count = e_value[top];
      top = top - 1;
    }
    expect(W_INDEX_END);
    type = array_of(behind_name(type), count);
    if (count < 0) t_first[type] = start;
    return type;
  }
  if (take(W_OPEN)) {
    count = function_type(type);
    t_base[count] = behind_name(type);
    return count;
  }
  return type;
}

int declarator(int type)               /* returns the type, the name is in declared */
{
  int inside, behind;
  while (1) {
    if (take(W_MULTIPLY)) type = pointer_to(type);
    else if (token >= W_CONST && token <= W_RESTRICT) next();
    else {
      if (token == W_OPEN && p_name[here + 1] != W_CLOSE && !starts_type(p_name[here + 1])) {
        inside = here + 1;             /* the part behind the parentheses comes first */
        skip_to_end(W_OPEN, W_CLOSE);
        type = behind_name(type);
        behind = here;
        go_to(inside);
        type = declarator(type);
        expect(W_CLOSE);
        go_to(behind);
        return type;
      }
      if (n_kind[token] == K_NAME && (token > W_DISTANCE || token == 0)) declared = take_name();
      return behind_name(type);
    }
  }
}

/* ------ Initial values */

void put_image(int place, int size, long n)
{
  int i;
  limit(place + size, IMAGE);
  for (i = 0; i < size; i = i + 1) {
    image[place + i] = (n >> 8 * i) & 255;
  }
  if (place + size > image_end) image_end = place + size;
}

void initial_static(int type, int place, int bit, int width)      /* the last operand */
{
  int i;
  long old;
  if (e_place[top] || e_base[top] == B_VALUE || e_base[top] == B_FRAME || is_struct(type)) error(sizeof("no constant"), "no constant");
  if (e_base[top] == B_NUMBER) {
    if (width > 0) {
      old = 0;
      for (i = 7; i >= 0; i = i - 1) if (i < size_of(type)) old = old * 256 + (image[place + i] & 255);
      e_value[top] = old | (e_value[top] & (__bit(width - 1) * 2 - 1)) << bit;
    }
    if (t_kind[type] == FLOAT) e_value[top] = __real_to_single(e_value[top]);
    if (t_kind[type] == LONG_DOUBLE) {
      put_image(place, 8, __real_to_long(e_value[top]));
      put_image(place + 8, 8, __real_to_long_high(e_value[top]));
    } else {
      put_image(place, size_of(type), e_value[top]);
    }
  } else {
    if (size_of(type) != 8) error(sizeof("no constant"), "no constant");
    limit(addresses, ADDRESSES);
    a_place[addresses] = place;
    a_base[addresses] = e_base[top];
    a_object[addresses] = e_object[top];
    a_value[addresses] = e_value[top];
    addresses = addresses + 1;
    o_used[e_object[top]] = 1;
    if (e_base[top] == B_NAMED) o_by_name[e_object[top]] = 1;
  }
}

void initial_value(int type, long place, int bit, int width)      /* one value without { */
{
  if (in_static) {
    quiet = quiet + 1;
    assignment();
    convert(type);
    quiet = quiet - 1;
    if (!quiet) initial_static(type, place, bit, width);
  } else {
    push_operand(type, 1, B_FRAME, place);
    e_bit[top] = bit;
    e_width[top] = width;
    assignment();
    convert(type);
    store();
  }
  top = top - 1;
}

int initial_text(int type, long place)      /* an array of characters. Returns their number */
{
  int o, i, count;
  o = text_object();
  if (character_size != size_of(t_base[type])) error(sizeof("size of the characters"), "size of the characters");
  count = o_size[o];
  if (t_count[type] >= 0 && t_size[type] < count) count = t_size[type];
  if (quiet) return o_size[o] / character_size;
  if (in_static) {
    for (i = 0; i < count; i = i + 1) put_image(place + i, 1, text[o_place[o] + i]);
  } else {
    o_used[o] = 1;
    emit(I_ADDRESS, 0, 0, o);
    emit(I_COPY, 1, 7, 0);
    add_to(1, place);
    set(2, count);
    plain(sizeof("call x_copy\n"), "call x_copy\n");
  }
  return count / character_size;
}

int is_struct_value()                  /* the next expression is a struct */
{
  int start, type;
  start = here;
  quiet = quiet + 1;
  assignment();
  quiet = quiet - 1;
  type = e_type[top];
  top = top - 1;
  go_to(start);
  return is_struct(type);
}

int initial(int type, long place, int bit, int width);

int designated(int type, long place)    /* .name or [n] and what follows. Returns the number of the element or member */
{
  int position, element, bit, width, m;
  position = 0;
  bit = 0;
  width = 0;
  while (token == W_POINT || token == W_INDEX) {
    if (take(W_INDEX)) {
      if (t_kind[type] != ARRAY) error(sizeof("no array"), "no array");
      element = constant();
      if (position == 0) position = element + 1;
      expect(W_INDEX_END);
      type = t_base[type];
      place = place + element * size_of(type);
    } else {
      next();
      m = t_first[type];
      while (m != 0 && m_member[m] != token) m = m_next[m];
      if (m == 0) error_at_name(sizeof("unknown member"), "unknown member", token);
      if (position == 0) position = m;
      next();
      type = m_type[m];
      place = place + m_place[m];
      bit = m_bit[m];
      width = m_width[m];
    }
  }
  take(W_ASSIGN);
  initial(type, place, bit, width);
  return position;
}

int goes_on(int braces, int is_full)   /* behind an element: 1 if another one follows here */
{
  if (token != W_COMMA) return 0;
  if (!braces && is_full) return 0;
  if (p_name[here + 1] == W_END) {
    if (braces) next();
    return 0;
  }
  if (!braces && (p_name[here + 1] == W_POINT || p_name[here + 1] == W_INDEX)) return 0;
  next();
  return 1;
}

int initial_array(int type, long place)     /* returns the number of elements */
{
  int braces, i, most, count, size;
  count = t_count[type];
  size = size_of(t_base[type]);
  braces = take(W_BEGIN);
  i = 0;
  most = 0;
  if (braces && take(W_END)) return 0;
  while (1) {
    if (token == W_INDEX && braces) i = designated(type, place);
    else {
      if (count >= 0 && i >= count) error(sizeof("too many initial values"), "too many initial values");
      initial(t_base[type], place + i * size, 0, 0);
      i = i + 1;
    }
    if (i > most) most = i;
    if (!goes_on(braces, count >= 0 && i >= count)) {
      if (braces) expect(W_END);
      return most;
    }
  }
}

void initial_struct(int type, long place)
{
  int braces, m;
  braces = take(W_BEGIN);
  m = t_first[type];
  if (braces && take(W_END)) return;
  while (1) {
    if (token == W_POINT && braces) {
      m = designated(type, place);
    } else {
      while (m != 0 && m_member[m] == 0 && !is_struct(m_type[m])) m = m_next[m];
      if (m == 0) error(sizeof("too many initial values"), "too many initial values");
      initial(m_type[m], place + m_place[m], m_bit[m], m_width[m]);
    }
    m = m_next[m];
    if (t_kind[type] == UNION) m = 0;
    if (!goes_on(braces, m == 0)) {
      if (braces) expect(W_END);
      return;
    }
  }
}

int initial(int type, long place, int bit, int width)  /* returns the number of elements of an array */
{
  int kind, braces, count;
  kind = t_kind[type];
  if (kind == ARRAY) {
    braces = token == W_BEGIN && n_kind[p_name[here + 1]] == K_TEXT;
    if (t_kind[t_base[type]] <= INT && (braces || n_kind[token] == K_TEXT)) {
      if (braces) next();
      count = initial_text(type, place);
      if (braces) {
        take(W_COMMA);
        expect(W_END);
      }
      return count;
    }
    return initial_array(type, place);
  }
  if (kind >= STRUCT && (token == W_BEGIN || in_static || !is_struct_value())) {
    initial_struct(type, place);
    return 0;
  }
  braces = take(W_BEGIN);
  initial_value(type, place, bit, width);
  if (braces) {
    take(W_COMMA);
    expect(W_END);
  }
  return 0;
}

int with_length(int type)              /* the type of an array whose length follows from its initial values, at token */
{
  int start, count;
  if (t_kind[type] != ARRAY || t_count[type] >= 0) return type;
  start = here;
  quiet = quiet + 1;
  count = initial(type, 0, 0, 0);
  quiet = quiet - 1;
  go_to(start);
  return array_of(t_base[type], count);
}

/* ------ Functions */

int return_label, break_label, continue_label;
int result_type;

void block();

void old_arguments(int type)           /* their types stand between ) and { */
{
  int m, base, argument;
  while (token != W_BEGIN) {
    base = specifiers();
    while (token != W_SEMICOLON) {
      argument = declarator(base);
      if (t_kind[argument] == ARRAY) argument = pointer_to(t_base[argument]);
      if (t_kind[argument] == FUNCTION) argument = pointer_to(argument);
      m = t_first[type];
      while (m != 0 && m_member[m] != declared) m = m_next[m];
      if (m == 0) error_at_name(sizeof("no argument"), "no argument", declared);
      m_type[m] = argument;
      take(W_COMMA);
    }
    next();
  }
}

void function(int o, int type)         /* the body follows. Its head is written behind it, when the size of the frame is known */
{
  int m, count, body, place, argument;
  count = symbols;
  frame = 0;
  frame_most = 0;
  top = 0;
  function_name = o_name[o];
  if (o_defined[o]) error_at_name(sizeof("second definition of"), "second definition of", o_name[o]);
  o_defined[o] = 1;
  result_type = t_base[type];
  place = 16;                          /* the first argument stands above t7 and the return address */
  if (is_struct(result_type)) place = 24;
  body = new_label();
  return_label = new_label();
  break_label = 0;
  continue_label = 0;
  put_label(body);
  for (m = t_first[type]; m != 0; m = m_next[m]) {
    if (m_member[m] == 0) error(sizeof("argument without name"), "argument without name");
    argument = m_type[m];
    if (is_real(argument)) {           /* arrives as double */
      push_operand(argument, 1, B_FRAME, new_slot(size_of(argument)));
      push_operand(DOUBLE, 1, B_FRAME, place);
      new_symbol(m_member[m], S_LOCAL, argument, e_value[1]);
      store();
      top = 0;
    } else {
      new_symbol(m_member[m], S_LOCAL, argument, place);
    }
    place = place + size_as_argument(argument);
  }
  more_arguments = place;
  expect(W_BEGIN);
  block();
  if (o_name[o] == W_MAIN) set(0, 0);
  put_label(return_label);
  plain(sizeof("stack_from t7\npop t7\nreturn\n:"), "stack_from t7\npop t7\nreturn\n:");
  out_object(o);
  plain(sizeof("\npush t7\nstack_to t7\n"), "\npush t7\nstack_to t7\n");
  emit(I_RESERVE, 0, 0, frame_most);
  jump(body);
  while (checks > 0) {
    checks = checks - 1;
    put_label(check_label[checks]);
    set(3, check_line[checks]);
    plain(sizeof("jump x_outside\n"), "jump x_outside\n");
  }
  leave_scope(count);
}

/* ------ Declarations */

int object_declared(int type, int is_local)     /* the object that belongs to declared */
{
  int s, kind;
  kind = O_VARIABLE;
  if (t_kind[type] == FUNCTION) kind = O_FUNCTION;
  s = n_symbol[declared];
  if (s != 0 && s_class[s] == S_OBJECT && o_static[s_value[s]] && !(is_local && storage == W_STATIC)) return s_value[s];
  if (storage != W_STATIC) return object_named(declared, kind);
  s = new_object(declared, kind);
  o_static[s] = 1;
  return s;
}

void dynamic_array(int type)           /* its memory is on the stack until the function returns, its address in the frame */
{
  int behind, place;
  behind = here;
  place = new_slot(8);
  go_to(t_first[type]);
  expression();
  go_to(behind);
  convert(LONG);
  value();
  multiply_register(0, size_of(t_base[type]));
  add_to(0, 15);
  with_number(I_AND, 0, 0 - 16);
  plain(sizeof("stack_to t1\nsubtract t1 t0\nstack_from t1\n"), "stack_to t1\nsubtract t1 t0\nstack_from t1\n");
  emit(I_STORE64, 1, 7, place);
  new_symbol(declared, S_DYNAMIC, type, place);
}

void local_variable(int type)
{
  int place;
  place = 0;
  if (token == W_ASSIGN) {
    next();
    in_static = 0;
    new_symbol(declared, S_LOCAL, type, 0);       /* the name is known in its own initial value */
    type = with_length(type);
    place = new_slot(size_of(type));
    s_type[symbols] = type;
    s_value[symbols] = place;
    if (t_kind[type] == ARRAY || is_struct(type) && token == W_BEGIN) {
      emit(I_COPY, 1, 7, 0);
      add_to(1, place);
      set(2, size_of(type));
      plain(sizeof("call x_clear\n"), "call x_clear\n");
    }
    initial(type, place, 0, 0);
  } else if (t_kind[type] == ARRAY && t_count[type] < 0 && p_name[t_first[type]] != W_INDEX_END) {
    dynamic_array(type);
  } else {
    new_symbol(declared, S_LOCAL, type, new_slot(size_of(type)));
  }
}

int declaration(int is_local)          /* returns 1 if it was a function with its body */
{
  int base, type, o, kept;
  base = specifiers();
  kept = storage;
  while (token != W_SEMICOLON) {
    storage = kept;
    declared = 0;
    type = declarator(base);
    storage = kept;
    if (declared == 0) error_at_name(sizeof("name expected instead of"), "name expected instead of", token);
    if (storage == W_TYPEDEF) {
      new_symbol(declared, S_TYPE, type, 0);
    } else if (is_local && storage == 0 && t_kind[type] != FUNCTION) {
      local_variable(type);
    } else {
      o = object_declared(type, is_local);
      new_symbol(declared, S_OBJECT, type, o);
      if (t_kind[type] == FUNCTION) {
        if (!is_local && token != W_SEMICOLON && token != W_COMMA) {
          if (storage == W_INLINE) {   /* another file has the function */
            skip_to_end(W_BEGIN, W_END);
            return 0;
          }
          old_arguments(type);
          function(o, type);
          return 1;
        }
      } else if (take(W_ASSIGN)) {
        in_static = 1;
        type = with_length(type);
        s_type[symbols] = type;
        if (o_place[o] == 0) place_object(o, type);
        if (o_defined[o] == 2) error_at_name(sizeof("second definition of"), "second definition of", o_name[o]);
        o_defined[o] = 2;
        initial(type, o_place[o], 0, 0);
        if (image_end > globals) globals = image_end;     /* an array without length at the end of a struct */
      } else if (storage != W_EXTERN) {
        if (o_defined[o] == 0) o_defined[o] = 1;
        if (o_place[o] == 0 && t_size[type] >= 0) place_object(o, type);
      }
    }
    if (token != W_SEMICOLON) expect(W_COMMA);
  }
  next();
  return 0;
}
