/* Statements */

enum { CASES = 100000 };
int cases, c_label[CASES], default_label, switch_type;
long c_value[CASES];
int gotos, g_name[CASES];              /* names of labels in this function */

int label_named(int name)
{
  if (n_label[name] == 0) {
    n_label[name] = new_label();
    g_name[gotos] = name;
    gotos = gotos + 1;
    limit(gotos, CASES);
  }
  return n_label[name];
}

void statement();

void condition_jump(int is_true, int label)
{
  expect(W_OPEN);
  expression();
  expect(W_CLOSE);
  truth();
  jump_if(is_true, label);
  top = top - 1;
}

void if_statement()
{
  int behind, other;
  other = new_label();
  condition_jump(0, other);
  statement();
  if (take(W_ELSE)) {
    behind = new_label();
    jump(behind);
    put_label(other);
    statement();
    put_label(behind);
  } else {
    put_label(other);
  }
}

void loop_body(int behind, int again)
{
  int old_break, old_continue;
  old_break = break_label;
  old_continue = continue_label;
  break_label = behind;
  continue_label = again;
  statement();
  break_label = old_break;
  continue_label = old_continue;
}

void while_statement()
{
  int start, behind;
  start = new_label();
  behind = new_label();
  put_label(start);
  condition_jump(0, behind);
  loop_body(behind, start);
  jump(start);
  put_label(behind);
}

void do_statement()
{
  int start, test, behind;
  start = new_label();
  test = new_label();
  behind = new_label();
  put_label(start);
  loop_body(behind, test);
  put_label(test);
  expect(W_WHILE);
  condition_jump(1, start);
  put_label(behind);
  expect(W_SEMICOLON);
}

void for_statement()                   /* the third part is translated behind the body, although it stands before it */
{
  int start, step, behind, count, third, end;
  count = symbols;
  start = new_label();
  step = new_label();
  behind = new_label();
  expect(W_OPEN);
  if (starts_type(token)) {
    declaration(1);
  } else {
    if (token != W_SEMICOLON) expression();
    expect(W_SEMICOLON);
  }
  top = 0;
  put_label(start);
  if (token != W_SEMICOLON) {
    expression();
    truth();
    jump_if(0, behind);
    top = 0;
  }
  expect(W_SEMICOLON);
  third = here;
  quiet = quiet + 1;
  if (token != W_CLOSE) expression();
  quiet = quiet - 1;
  expect(W_CLOSE);
  loop_body(behind, step);
  put_label(step);
  end = here;
  go_to(third);
  if (token != W_CLOSE) expression();
  go_to(end);
  jump(start);
  put_label(behind);
  leave_scope(count);
}

void switch_statement()                /* the comparisons stand behind the body */
{
  int slot, first, i, dispatch, behind, old_break, old_default, old_type;
  old_break = break_label;
  old_default = default_label;
  old_type = switch_type;
  first = cases;
  expect(W_OPEN);
  expression();
  expect(W_CLOSE);
  decay();
  convert(promoted(e_type[top]));
  switch_type = e_type[top];
  value();
  slot = new_slot(8);
  emit(I_STORE64, 0, 7, slot);
  top = 0;
  dispatch = new_label();
  behind = new_label();
  break_label = behind;
  default_label = behind;
  jump(dispatch);
  statement();
  jump(behind);
  put_label(dispatch);
  emit(I_LOAD64, 0, 7, slot);
  for (i = first; i < cases; i = i + 1) {
    set(1, c_value[i]);
    emit(I_EQUAL, 0, 1, 0);
    jump_if(1, c_label[i]);
  }
  jump(default_label);
  put_label(behind);
  cases = first;
  break_label = old_break;
  default_label = old_default;
  switch_type = old_type;
}

void case_statement()
{
  limit(cases, CASES);
  if (break_label == 0) error(sizeof("case outside of switch"), "case outside of switch");
  c_value[cases] = cut_number(constant(), switch_type);
  c_label[cases] = new_label();
  put_label(c_label[cases]);
  cases = cases + 1;
  expect(W_COLON);
}

void return_statement()
{
  if (token != W_SEMICOLON) {
    if (is_struct(result_type)) {
      push_operand(pointer_to(result_type), 1, B_FRAME, 16);
      follow();
      push_base();
    }
    expression();
    convert(result_type);
    if (is_struct(result_type)) store();
    if (result_type != VOID) value();
  }
  jump(return_label);
}

void block()                           /* behind { */
{
  int count, old_frame;
  count = symbols;
  old_frame = frame;
  while (!take(W_END)) {
    if (starts_type(token) && p_name[here + 1] != W_COLON) declaration(1); else statement();
    top = 0;
  }
  leave_scope(count);
  frame = old_frame;
}

void statement()
{
  int word, old_frame, label;
  word = token;
  old_frame = frame;
  top = 0;
  if (token == 0) error(sizeof("end of the file in a function"), "end of the file in a function");
  if (n_kind[word] == K_NAME && word > W_DISTANCE && p_name[here + 1] == W_COLON) {
    next();
    next();
    put_label(label_named(word));
    if (token != W_END) statement();
    return;
  }
  if (take(W_BEGIN)) {
    block();
  } else if (word >= W_IF && word <= W_GOTO) {
    next();
    if (word == W_IF) if_statement();
    if (word == W_WHILE) while_statement();
    if (word == W_DO) do_statement();
    if (word == W_FOR) for_statement();
    if (word == W_SWITCH) switch_statement();
    if (word == W_CASE) case_statement();
    if (word == W_DEFAULT) {
      default_label = new_label();
      put_label(default_label);
      expect(W_COLON);
    }
    if (word == W_CASE || word == W_DEFAULT) {
      if (token != W_END) statement();
      return;
    }
    if (word == W_BREAK || word == W_CONTINUE) {
      if (word == W_BREAK) label = break_label; else label = continue_label;
      if (label == 0) error(sizeof("break or continue outside of a loop"), "break or continue outside of a loop");
      jump(label);
      expect(W_SEMICOLON);
    }
    if (word == W_RETURN) {
      return_statement();
      expect(W_SEMICOLON);
    }
    if (word == W_GOTO) {
      jump(label_named(take_name()));
      expect(W_SEMICOLON);
    }
  } else if (!take(W_SEMICOLON)) {
    expression();
    expect(W_SEMICOLON);
  }
  top = 0;
  frame = old_frame;
}
