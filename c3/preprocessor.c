/* Tokens and preprocessor. A token is the number of its spelling. F_...: what else is known about it.
   Three stores: the tokens of all files, w_: the text that replaces macros, r_: arguments after replacement.
   The result, the tokens of one translated file, goes to p_. */

enum { TOKENS = 20000000, WORK = 4000000, PARSED = 4000000, BODIES = 4000000, MACROS = 200000, ARGUMENTS = 10000, LEVELS = 1000 };
enum { F_BLANK = 1, F_FIRST = 2, F_FIXED = 4 };        /* blank before it, first of its line, not to be replaced */

int tokens, t_name[TOKENS], t_flags[TOKENS], t_line[TOKENS];
int at, at_end, line_shift;            /* reading place in the present file */
int includes, i_file[LEVELS], i_at[LEVELS], i_end[LEVELS], i_shift[LEVELS], i_conditions[LEVELS];
int conditions, condition_done[LEVELS];     /* 1 if a part of this #if was or is taken */

int macros, m_name[MACROS], m_first[MACROS], m_end[MACROS], m_parameters[MACROS], m_rest[MACROS], m_active[MACROS];
int bodies, b_name[BODIES], b_flags[BODIES];           /* name < 0: parameter with the number -name */

int work, w_name[WORK], w_flags[WORK], results, r_name[WORK], r_flags[WORK];
int levels, l_at[LEVELS], l_end[LEVELS], l_macro[LEVELS];   /* texts that are read now. l_macro = -1: the end is not passed */
int arguments, a_first[ARGUMENTS], a_type[ARGUMENTS], a_end[ARGUMENTS], a_result[ARGUMENTS], a_result_end[ARGUMENTS];

int got, got_flags;                    /* present token */
int checked;                           /* #pragma checked: every index of an array with a known length is checked */
int is_runtime;                        /* "#pragma runtime": functions for the runtime, without the beginning of a program */
int parsed, p_name[PARSED], p_line[PARSED], p_file[PARSED];

/* ------ Tokens of a file */

int join_lines(int place, int end)     /* removes \ at the end of a line. The number of lines stays. Returns the new end */
{
  int to, open;
  to = place;
  open = 0;
  while (place < end) {
    if (source[place] == '\\' && source[place + 1] == 10) {
      open = open + 1;
      place = place + 2;
    } else {
      source[to] = source[place];
      to = to + 1;
      place = place + 1;
      if (source[to - 1] == 10) {
        while (open > 0) {
          source[to] = 10;
          to = to + 1;
          open = open - 1;
        }
      }
    }
  }
  return to;
}

int quoted(int place, int end)         /* returns the place behind the closing quote, or behind the first one if it stands alone */
{
  int i, quote;
  quote = source[place];
  i = place + 1;
  while (i < end && source[i] != quote && source[i] != 10) {
    if (source[i] == '\\') i = i + 1;
    i = i + 1;
  }
  if (i >= end || source[i] == 10) i = place;
  while (place <= i) {
    add_character(source[place]);
    place = place + 1;
  }
  return place;
}

int one_token(int i, int end)          /* to spell, returns the place behind it */
{
  int c, before;
  c = source[i];
  if (c == '"' || c == '\'') return quoted(i, end);
  if (c == 'L' && i + 1 < end && (source[i + 1] == '"' || source[i + 1] == '\'')) {
    add_character(c);
    return quoted(i + 1, end);
  }
  if (is_letter(c)) {
    while (i < end && (is_letter(source[i]) || is_digit(source[i]))) {
      add_character(source[i]);
      i = i + 1;
    }
    return i;
  }
  if (is_digit(c) || c == '.' && i + 1 < end && is_digit(source[i + 1])) {
    before = 0;
    while (i < end && (is_letter(source[i]) || is_digit(source[i]) || source[i] == '.'
           || (source[i] == '+' || source[i] == '-') && (before == 'e' || before == 'E' || before == 'p' || before == 'P'))) {
      before = source[i];
      add_character(before);
      i = i + 1;
    }
    return i;
  }
  for (c = 0; c < 3 && i + c < end; c = c + 1) add_character(source[i + c]);
  while (spell_length > 1 && (name_of_spell(0) == 0 || name_of_spell(0) > W_ASSIGN_OR)) spell_length = spell_length - 1;
  return i + spell_length;
}

void read_tokens(int number)
{
  int i, end, c, flags, row;
  i = f_place[number];
  end = join_lines(i, f_end[number]);
  f_token[number] = tokens;
  flags = F_FIRST;
  row = 1;
  while (i < end) {
    c = source[i];
    if (c == 10) {
      row = row + 1;
      flags = F_FIRST;
      i = i + 1;
    } else if (is_blank(c)) {
      flags = flags | F_BLANK;
      i = i + 1;
    } else if (c == '/' && i + 1 < end && source[i + 1] == '/') {
      while (i < end && source[i] != 10) i = i + 1;
    } else if (c == '/' && i + 1 < end && source[i + 1] == '*') {
      flags = flags | F_BLANK;
      i = i + 2;
      while (i + 1 < end && (source[i] != '*' || source[i + 1] != '/')) {
        if (source[i] == 10) row = row + 1;
        i = i + 1;
      }
      i = i + 2;
    } else {
      i = one_token(i, end);
      limit(tokens, TOKENS);
      t_line[tokens] = row;
      t_flags[tokens] = flags;
      t_name[tokens] = new_name();
      tokens = tokens + 1;
      flags = 0;
    }
  }
  f_token_end[number] = tokens;
}

void open_file(int number)
{
  if (f_token_end[number] == 0) read_tokens(number);
  if (includes > 0) {
    i_at[includes] = at;
    i_end[includes] = at_end;
    i_shift[includes] = line_shift;
  }
  includes = includes + 1;
  limit(includes, LEVELS);
  i_file[includes] = number;
  i_conditions[includes] = conditions;
  file = number;
  at = f_token[number];
  at_end = f_token_end[number];
  line_shift = 0;
}

int close_file()                       /* 0 if there is no other one */
{
  if (conditions != i_conditions[includes]) error(sizeof("#endif missing"), "#endif missing");
  if (includes == 1) return 0;
  includes = includes - 1;
  file = i_file[includes];
  at = i_at[includes];
  at_end = i_end[includes];
  line_shift = i_shift[includes];
  return 1;
}

/* ------ Reading with replacement of macros */

void directive();

void put_work(int name, int flags)
{
  limit(work, WORK);
  w_name[work] = name;
  w_flags[work] = flags;
  work = work + 1;
}

void read_level(int first, int macro)  /* what stands in work from there on is read next */
{
  levels = levels + 1;
  limit(levels, LEVELS);
  l_at[levels] = first;
  l_end[levels] = work;
  l_macro[levels] = macro;
}

void get()                             /* the next token without replacement, 0 at the end */
{
  while (levels > 0) {
    if (l_at[levels] < l_end[levels]) {
      got = w_name[l_at[levels]];
      got_flags = w_flags[l_at[levels]];
      l_at[levels] = l_at[levels] + 1;
      return;
    }
    got = 0;
    if (l_macro[levels] < 0) return;
    m_active[l_macro[levels]] = 0;
    levels = levels - 1;
  }
  while (1) {
    if (at < at_end) {
      line = t_line[at] + line_shift;
      got = t_name[at];
      got_flags = t_flags[at];
      if (got != W_HASH || (got_flags & F_FIRST) == 0) {
        at = at + 1;
        return;
      }
      directive();
    } else if (!close_file()) {
      got = 0;
      return;
    }
  }
}

void put_got()
{
  put_work(got, got_flags & F_FIXED | (got_flags & 3) != 0);
}

void read_arguments(int m)             /* behind the opening parenthesis */
{
  int depth, first;
  first = arguments;
  a_first[arguments] = work;
  depth = 0;
  get();
  while (depth > 0 || got != W_CLOSE) {
    if (got == 0) error_at_name(sizeof("arguments of a macro without end"), "arguments of a macro without end", m_name[m]);
    if (got == W_OPEN) depth = depth + 1;
    if (got == W_CLOSE) depth = depth - 1;
    if (got == W_COMMA && depth == 0 && !(m_rest[m] && arguments - first == m_parameters[m] - 1)) {
      a_end[arguments] = work;
      arguments = arguments + 1;
      limit(arguments + 2, ARGUMENTS);
      a_first[arguments] = work;
    } else {
      put_got();
    }
    get();
  }
  a_end[arguments] = work;
  if (arguments > first || m_parameters[m] > 0 || work > a_first[arguments]) arguments = arguments + 1;
  if (m_rest[m] && arguments - first == m_parameters[m] - 1) {
    a_first[arguments] = work;
    a_end[arguments] = work;
    arguments = arguments + 1;
  }
  if (arguments - first != m_parameters[m]) error_at_name(sizeof("number of arguments of a macro"), "number of arguments of a macro", m_name[m]);
}

void next_replaced();

int is_replaced(int m, int parameter)  /* it stands in the text of the macro without # and ## */
{
  int i;
  for (i = m_first[m]; i < m_end[m]; i = i + 1) {
    if (b_name[i] == 0 - parameter) {
      if (m_rest[m] && parameter == m_parameters[m]) return 1;
      if (!(i > m_first[m] && (b_name[i - 1] == W_PASTE || b_name[i - 1] == W_HASH)) && !(i + 1 < m_end[m] && b_name[i + 1] == W_PASTE)) return 1;
    }
  }
  return 0;
}

void replace_argument(int a)
{
  int i;
  a_result[a] = results;
  levels = levels + 1;
  limit(levels, LEVELS);
  l_at[levels] = a_first[a];
  l_end[levels] = a_end[a];
  l_macro[levels] = 0 - 1;
  next_replaced();
  while (got != 0) {
    limit(results, WORK);
    i = results;
    results = results + 1;
    r_name[i] = got;
    r_flags[i] = got_flags;
    next_replaced();
  }
  levels = levels - 1;
  a_result_end[a] = results;
}

int text_of(int first, int end)        /* the operator # */
{
  int i, j, c, name, is_text;
  add_character('"');
  for (i = first; i < end; i = i + 1) {
    if (i > first && (w_flags[i] & F_BLANK)) add_character(' ');
    name = w_name[i];
    is_text = n_kind[name] == K_TEXT || n_kind[name] == K_CHARACTER;
    for (j = 0; j < n_length[name]; j = j + 1) {
      c = characters[n_place[name] + j];
      if (c == '"' || c == '\\' && is_text) add_character('\\');
      add_character(c);
    }
  }
  add_character('"');
  return new_name();
}

void add_to_text(int name, int flags, int pasted)      /* pasted: the operator ## stands between the last token and this one */
{
  if (!pasted) {
    put_work(name, flags);
    return;
  }
  add_name(w_name[work - 1]);
  add_name(name);
  w_name[work - 1] = new_name();
  w_flags[work - 1] = w_flags[work - 1] & F_BLANK;
}

void insert_macro(int m, int first)    /* its text with the arguments from first on */
{
  int start, i, j, a, name, pasted, joined;
  start = work;
  joined = 0;                          /* the left side of ## has a token */
  for (i = m_first[m]; i < m_end[m]; i = i + 1) {
    name = b_name[i];
    pasted = i > m_first[m] && b_name[i - 1] == W_PASTE;
    if (!pasted && name != W_PASTE) joined = 0;
    if (name == W_HASH && m_parameters[m] >= 0 && i + 1 < m_end[m] && b_name[i + 1] < 0) {
      a = first - b_name[i + 1] - 1;
      add_to_text(text_of(a_first[a], a_end[a]), b_flags[i], joined);
      joined = 1;
      i = i + 1;
    } else if (name > 0 && name != W_PASTE) {
      add_to_text(name, b_flags[i], joined);
      joined = 1;
    } else if (name < 0) {
      a = first - name - 1;
      if (joined && m_rest[m] && 0 - name == m_parameters[m] && w_name[work - 1] == W_COMMA) {
        pasted = 0;                    /* , ## __VA_ARGS__: without arguments also without comma */
        if (a_first[a] == a_end[a]) work = work - 1;
      } else if (pasted || i + 1 < m_end[m] && b_name[i + 1] == W_PASTE) {
        for (j = a_first[a]; j < a_end[a]; j = j + 1) {
          add_to_text(w_name[j], w_flags[j], joined && j == a_first[a]);
          joined = 1;
        }
        name = 0;
      }
      for (j = a_result[a]; name != 0 && j < a_result_end[a]; j = j + 1) {
        if (j == a_result[a]) put_work(r_name[j], r_flags[j] & F_FIXED | b_flags[i]); else put_work(r_name[j], r_flags[j]);
      }
    }
  }
  if (work > start) w_flags[start] = w_flags[start] & F_FIXED | got_flags & F_BLANK;
  read_level(start, m);
  m_active[m] = 1;
}

void next_replaced()                   /* the next token after replacement of macros */
{
  int m, name, flags, first, k, old_results, row;
  while (1) {
    if (levels == 0) work = 0;
    get();
    m = n_macro[got];
    if (got == 0 || m == 0 && got != W_THIS_LINE && got != W_THIS_FILE || (got_flags & F_FIXED)) return;
    if (got == W_THIS_LINE) {
      add_number(line);
      got = new_name();
      return;
    }
    if (got == W_THIS_FILE) {
      add_character('"');
      add_name(f_name[file]);
      add_character('"');
      got = new_name();
      return;
    }
    if (m_active[m]) {
      got_flags = got_flags | F_FIXED;
      return;
    }
    first = arguments;
    old_results = results;
    if (m_parameters[m] >= 0) {
      name = got;
      flags = got_flags;
      get();
      if (got != W_OPEN) {             /* the name alone is no call */
        if (got != 0) {
          k = work;
          put_work(got, got_flags);
          read_level(k, 0);
        }
        got = name;
        got_flags = flags;
        return;
      }
      row = line;
      read_arguments(m);
      line = row;                      /* that of the name */
      for (k = first; k < arguments; k = k + 1) if (is_replaced(m, k - first + 1)) replace_argument(k);
      got_flags = flags;
    }
    insert_macro(m, first);
    arguments = first;
    results = old_results;
  }
}

/* ------ Lines with # */

int on_line()                          /* a token of the present line follows */
{
  return at < at_end && (t_flags[at] & F_FIRST) == 0;
}

int word_of_line()
{
  if (!on_line()) error(sizeof("name missing"), "name missing");
  at = at + 1;
  return t_name[at - 1];
}

void end_line()
{
  while (on_line()) at = at + 1;
}

void add_body(int name, int flags)
{
  limit(bodies, BODIES);
  b_name[bodies] = name;
  b_flags[bodies] = flags & F_BLANK;
  bodies = bodies + 1;
}

void define()
{
  int m, name, first, i, parameter;
  macros = macros + 1;
  m = macros;
  limit(m, MACROS);
  m_name[m] = word_of_line();
  m_parameters[m] = 0 - 1;
  m_rest[m] = 0;
  m_active[m] = 0;
  first = at;
  if (on_line() && t_name[at] == W_OPEN && (t_flags[at] & F_BLANK) == 0) {
    m_parameters[m] = 0;
    name = word_of_line();
    first = at;
    while (name != W_CLOSE) {
      name = word_of_line();
      if (name == W_MORE) m_rest[m] = 1;
      if (name != W_CLOSE && name != W_COMMA && !(name == W_MORE && n_kind[t_name[at - 2]] == K_NAME)) m_parameters[m] = m_parameters[m] + 1;
    }
  }
  m_first[m] = bodies;
  while (on_line()) {
    name = word_of_line();
    parameter = 0;
    if (n_kind[name] == K_NAME && m_parameters[m] > 0) {
      for (i = first; t_name[i] != W_CLOSE; i = i + 1) {
        if (t_name[i] != W_COMMA && !(t_name[i] == W_MORE && n_kind[t_name[i - 1]] == K_NAME)) {
          parameter = parameter + 1;
          if (t_name[i] == name || t_name[i] == W_MORE && name == W_REST) {
            name = 0 - parameter;
          }
        }
      }
    }
    add_body(name, t_flags[at - 1]);
  }
  m_end[m] = bodies;
  n_macro[m_name[m]] = m;
}

void replace_line(int with_defined)    /* the rest of the line after replacement goes behind the parsed tokens */
{
  int old_work, first, name, open, count;
  old_work = work;
  while (on_line()) {
    name = word_of_line();
    if (with_defined && name == W_DEFINED) {
      open = word_of_line();
      name = open;
      if (open == W_OPEN) {
        name = word_of_line();
        word_of_line();
      }
      if (n_macro[name] != 0) name = W_ONE; else name = W_ZERO;
      put_work(name, F_BLANK);
    } else {
      put_work(name, t_flags[at - 1]);
    }
  }
  first = old_work;
  read_level(first, 0 - 1);
  count = parsed;
  next_replaced();
  while (got != 0) {
    limit(count + 1, PARSED);
    p_name[count] = got;
    p_line[count] = got_flags;
    count = count + 1;
    next_replaced();
  }
  p_name[count] = 0;
  levels = levels - 1;
  work = old_work;
}

long line_value();                     /* expressions.c: the value of the tokens from parsed on */

int condition()
{
  replace_line(1);
  return line_value() != 0;
}

void skip_part()                       /* to the #else, #elif or #endif that belongs to the present #if */
{
  int depth, word;
  depth = 0;
  while (1) {
    if (at >= at_end) error(sizeof("#endif missing"), "#endif missing");
    line = t_line[at] + line_shift;
    word = 0;
    if (t_name[at] == W_HASH && (t_flags[at] & F_FIRST)) {
      at = at + 1;
      if (on_line()) word = word_of_line();
      if (word == W_IF || word == W_IFDEF || word == W_IFNDEF) depth = depth + 1;
      if (word == W_ENDIF) depth = depth - 1;
      if (depth < 0) {
        conditions = conditions - 1;
        end_line();
        return;
      }
      if (depth == 0 && !condition_done[conditions]) {
        if (word == W_ELSE) condition_done[conditions] = 1;
        if (word == W_ELIF) condition_done[conditions] = condition();
        if (condition_done[conditions]) {
          end_line();
          return;
        }
      }
      end_line();
    } else {
      at = at + 1;
    }
  }
}

void remove_from_spell(int from, int to)
{
  while (to < spell_length) {
    spell[from] = spell[to];
    from = from + 1;
    to = to + 1;
  }
  spell_length = from;
}

int file_of_spell()                    /* the file with this path, 0 = there is none */
{
  int i, start, name;
  i = 0;
  while (i + 1 < spell_length) {       /* ./ and FOLDER/../ say nothing */
    if (spell[i] == '.' && spell[i + 1] == '/' && (i == 0 || spell[i - 1] == '/')) {
      remove_from_spell(i, i + 2);
    } else if (i + 3 < spell_length && spell[i] == '/' && spell[i + 1] == '.' && spell[i + 2] == '.' && spell[i + 3] == '/') {
      start = i;
      while (start > 0 && spell[start - 1] != '/') start = start - 1;
      remove_from_spell(start, i + 4);
      i = 0;
    } else {
      i = i + 1;
    }
  }
  name = name_of_spell(0);
  spell_length = 0;
  return n_file[name];
}

int find_file(int name, int quoted_name)
{
  int i, found;
  spell_length = 0;
  if (quoted_name) {                   /* first in the folder of the present file */
    add_name(f_name[file]);
    while (spell_length > 0 && spell[spell_length - 1] != '/') spell_length = spell_length - 1;
    add_name(name);
    found = file_of_spell();
    if (found) return found;
  }
  for (i = 0; i < folders; i = i + 1) {
    add_name(folder[i]);
    add_character('/');
    add_name(name);
    found = file_of_spell();
    if (found) return found;
  }
  return 0;
}

int without_quotes(int name)
{
  int i;
  for (i = 1; i < n_length[name] - 1; i = i + 1) add_character(characters[n_place[name] + i]);
  return new_name();
}

void include()
{
  int i, name, found, is_quoted;
  replace_line(0);
  is_quoted = n_kind[p_name[parsed]] == K_TEXT;
  if (is_quoted) {
    name = without_quotes(p_name[parsed]);
  } else {
    for (i = parsed + 1; p_name[i] != 0 && p_name[i] != W_GREATER; i = i + 1) add_name(p_name[i]);
    name = new_name();
  }
  found = find_file(name, is_quoted);
  if (!found) error_at_name(sizeof("file not found"), "file not found", name);
  open_file(found);
}

int value_of_digits(int name)
{
  int i, n;
  n = 0;
  for (i = 0; i < n_length[name]; i = i + 1) n = n * 10 + characters[n_place[name] + i] - '0';
  return n;
}

void directive()                       /* at stands on the # */
{
  int word, taken;
  line = t_line[at] + line_shift;
  at = at + 1;
  if (!on_line()) return;
  word = word_of_line();
  if (word == W_DEFINE) {
    define();
  } else if (word == W_UNDEF) {
    n_macro[word_of_line()] = 0;
  } else if (word == W_INCLUDE) {
    include();
    return;
  } else if (word == W_IF || word == W_IFDEF || word == W_IFNDEF) {
    if (word == W_IF) taken = condition();
    else taken = (n_macro[word_of_line()] != 0) == (word == W_IFDEF);
    end_line();
    conditions = conditions + 1;
    limit(conditions, LEVELS);
    condition_done[conditions] = taken;
    if (!taken) skip_part();
    return;
  } else if (word == W_ELIF || word == W_ELSE || word == W_ENDIF) {
    if (conditions == i_conditions[includes]) error(sizeof("no #if"), "no #if");
    end_line();
    if (word == W_ENDIF) conditions = conditions - 1; else skip_part();
    return;
  } else if (word == W_LINE) {
    replace_line(0);
    line_shift = value_of_digits(p_name[parsed]) - t_line[at - 1] - 1;
    if (n_kind[p_name[parsed + 1]] == K_TEXT) {
      word = without_quotes(p_name[parsed + 1]);
      if (n_file[word] == 0) new_file(word, 0, 0);
      file = n_file[word];
    }
  } else if (word == W_PRAGMA) {
    if (on_line()) {
      word = word_of_line();
      if (word == W_CHECKED) checked = 1;
      if (word == W_RUNTIME) is_runtime = 1;
    }
  } else if (word == W_ERROR) {
    error(sizeof("#error"), "#error");
  }
  end_line();
}

/* The tokens of the present file and of all that it includes. The text before it, file number 0, defines the first macros */
void preprocess(int number)
{
  int i;
  for (i = 1; i <= macros; i = i + 1) n_macro[m_name[i]] = 0;
  macros = 0;
  bodies = 0;
  parsed = 0;
  checked = 0;
  open_file(number);
  open_file(0);
  next_replaced();
  while (got != 0) {
    limit(parsed + 2, PARSED);
    p_name[parsed] = got;
    p_line[parsed] = line;
    p_file[parsed] = file;
    parsed = parsed + 1;
    next_replaced();
  }
  p_name[parsed] = 0;
  p_line[parsed] = line;
  p_file[parsed] = file;
  includes = 0;
}
