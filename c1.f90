! C1: translates to A2 the part of C in which c2.c is written. Written in the Fortran of F0, on top of first_stage.f90 and
! small_language.f90.
!
! In this C, char, int and long have 64 bits each, which the C standard allows. So a value has no type here, sizeof counts the
! characters of a text, and an array needs 8 bytes for each element. It has functions, single variables, arrays outside of functions, arrays as
! arguments with their length before them, constants in enum, if, while, for, return, and assignments as statements only.
! Everything else is rejected. Every index, every division and every shift is checked while the program runs.
program c1
  use first_stage
  use small_language
  implicit none

  ! The words of the language, in the order of enter_words. 4 is int
  integer, parameter :: w_enum = 1, w_void = 2, w_char = 3, w_long = 5, w_if = 6, w_else = 7, w_while = 8, w_for = 9
  integer, parameter :: w_return = 10, w_sizeof = 11

  integer :: has_body(name_limit)                ! 1: the function is defined
  integer :: i

  call begin()
  call enter_words('enum void char int long if else while for return sizeof ')
  call read_tokens()
  do i = 1, names
    has_body(i) = 0
  end do
  call begin_program(w_sizeof, t_number)         ! only a number can be true or false
  do while (kind /= k_end)
    call outside()
  end do
  call out_end(globals)

contains

  ! ====== Tokens ======

  subroutine skip_comment()
    at = at + 2
    do while (source(at) /= ichar('*') .or. source(at + 1) /= ichar('/'))
      if (source(at) < 0) call error('comment without end')
      if (source(at) == line_end) line = line + 1
      at = at + 1
    end do
    at = at + 2
  end subroutine skip_comment

  subroutine read_tokens()
    integer :: c
    call read_source()
    c = source(at)
    do while (c >= 0)
      if (c == ichar(' ') .or. c == line_end) then
        if (c == line_end) line = line + 1
        at = at + 1
      else if (is_digit(c)) then
        call read_number()
      else if (is_letter(c)) then
        call read_name()
      else if (c == quote) then
        call read_character()
      else if (c == ichar('"')) then
        call read_text(.true.)
      else if (c == ichar('/') .and. source(at + 1) == ichar('*')) then
        call skip_comment()
      else
        call read_symbol('== != <= >= && || << >> ')
      end if
      c = source(at)
    end do
    call add_token(k_end, 0)
  end subroutine read_tokens

  ! ====== Expressions ======

  recursive subroutine expression()
    call binary(1)
    call to_value(t_number)
  end subroutine expression

  recursive subroutine arguments(name)           ! of a call
    integer, intent(in) :: name
    integer :: signature, pushed
    signature = 1
    pushed = 0
    call expect('(')
    taken = .not. is(')')
    do while (taken)
      call binary(1)
      call push_argument()
      signature = signature_with(signature, x_type)
      pushed = pushed + bytes(x_type)
      call take(',')
    end do
    call expect(')')
    call end_call(name, signature, pushed)
  end subroutine arguments

  recursive subroutine named(name)               ! a call, name[index], a variable, a constant or an array
    integer, intent(in) :: name
    if (is('(')) then
      call arguments(name)
    else if (is('[')) then
      call next_token()
      call expression()
      call expect(']')
      if (local_place(name) /= 0) then
        call argument_element(name, 3)
        call set_place(t_number, 0, 0)
      else
        if (class(name) /= c_array) call error('no array')
        call element(t_number, place(name), size(name))
      end if
    else if (local_place(name) == 0 .and. class(name) == c_array) then
      call out_line('copy t0 t6')
      call out_number('add_number t0 ', place(name))
      call out_number('set t1 ', size(name))
      call set_value(t_array)
    else
      call variable(name)
    end if
  end subroutine named

  recursive subroutine primary()
    integer :: name
    if (kind == k_number) then
      call set_number(value)
      call next_token()
    else if (kind == k_text) then
      call out_text(value, ' 00 00 00 00 00 00 00')
      call set_value(t_array)
      call next_token()
    else if (is('(')) then
      call next_token()
      call expression()
      call expect(')')
    else if (is_word(w_sizeof)) then
      call next_token()
      call expect('(')
      if (kind /= k_text) call error('text expected')
      call set_number(name_length(value))
      call next_token()
      call expect(')')
    else
      call take_name(name)
      call named(name)
    end if
  end subroutine primary

  recursive subroutine unary()
    if (is('-')) then
      call next_token()
      call unary()
      call negate()
    else if (is('!')) then
      call next_token()
      call unary()
      call invert()
    else
      call primary()
    end if
  end subroutine unary

  pure function level() result(r)            ! of the operator that stands here, 0 if there is none
    integer :: r
    r = 0
    if (is('||')) r = 1
    if (is('&&')) r = 2
    if (is('&')) r = 3
    if (is('==') .or. is('!=')) r = 4
    if (is('<') .or. is('>') .or. is('<=') .or. is('>=')) r = 5
    if (is('<<') .or. is('>>')) r = 6
    if (is('+') .or. is('-')) r = 7
    if (is('*') .or. is('/') .or. is('%')) r = 8
  end function level

  recursive subroutine binary(least)             ! operators of this level and higher ones
    integer, intent(in) :: least
    integer :: operator, present, label
    call unary()
    present = level()
    do while (present >= least)
      operator = kind
      call left_side(present, label)
      call binary(present + 1)
      call right_side(present, label, operator)
      present = level()
    end do
  end subroutine binary

  ! ====== Statements ======

  recursive subroutine simple_statement()        ! a call or an assignment
    integer :: name, base, distance
    call take_name(name)
    if (is('(')) then
      call arguments(name)
    else
      call named(name)
      base = x_base
      distance = x_distance
      call push_place()
      call expect('=')
      call expression()
      call store(base, distance)
    end if
  end subroutine simple_statement

  recursive subroutine condition(label)          ! jumps if it is false
    integer, intent(in) :: label
    call expression()
    call out_number('jump_is t0 0 l', label)
  end subroutine condition

  recursive subroutine if_statement()
    integer :: other, behind
    call new_label(other)
    call expect('(')
    call condition(other)
    call expect(')')
    call statement()
    call take_word(w_else)
    if (taken) then
      call new_label(behind)
      call out_number('jump l', behind)
      call out_number(':l', other)
      call statement()
      call out_number(':l', behind)
    else
      call out_number(':l', other)
    end if
  end subroutine if_statement

  recursive subroutine while_statement()
    integer :: top, behind
    call new_label(top)
    call new_label(behind)
    call expect('(')
    call out_number(':l', top)
    call condition(behind)
    call expect(')')
    call statement()
    call out_number('jump l', top)
    call out_number(':l', behind)
  end subroutine while_statement

  recursive subroutine for_statement()           ! the last part stands before the statement and is reached by a jump
    integer :: top, step, body, behind
    call new_label(top)
    call new_label(step)
    call new_label(body)
    call new_label(behind)
    call expect('(')
    call simple_statement()
    call expect(';')
    call out_number(':l', top)
    call condition(behind)
    call expect(';')
    call out_number('jump l', body)
    call out_number(':l', step)
    call simple_statement()
    call expect(')')
    call out_number('jump l', top)
    call out_number(':l', body)
    call statement()
    call out_number('jump l', step)
    call out_number(':l', behind)
  end subroutine for_statement

  recursive subroutine statement()
    integer :: word
    word = 0
    if (kind == k_name .and. value <= w_sizeof) word = value
    if (word /= 0) call next_token()
    if (word == w_if) then
      call if_statement()
    else if (word == w_while) then
      call while_statement()
    else if (word == w_for) then
      call for_statement()
    else if (word == w_return) then
      if (.not. is(';')) call expression()
      call expect(';')
      call out_leave()
    else if (word /= 0) then
      call error('statement expected')
    else if (is('{')) then
      call next_token()
      call block()
    else
      call simple_statement()
      call expect(';')
    end if
  end subroutine statement

  recursive subroutine block()                   ! statements up to the brace
    call take('}')
    do while (.not. taken)
      call statement()
      call take('}')
    end do
  end subroutine block

  ! ====== Declarations ======

  pure function is_type() result(yes)
    logical :: yes
    yes = kind == k_name .and. value >= w_char .and. value <= w_long
  end function is_type

  subroutine constants()                         ! enum { A, B = 5 };
    integer :: name, n
    n = 0
    call expect('{')
    call take('}')
    do while (.not. taken)
      call take_name(name)
      call take('=')
      if (taken) call constant(n)
      call new_global(name, c_constant, n)
      n = n + 1
      call take_end('}')
    end do
    call expect(';')
  end subroutine constants

  subroutine variables(first)                    ! outside of functions: a, b[5]; after the first name
    integer, intent(in) :: first
    integer :: name, elements
    name = first
    taken = .true.
    do while (taken)
      elements = 0
      call take('[')
      if (taken) then
        call constant(elements)
        call expect(']')
        if (elements == 0) call error('unknown length')
      end if
      call new_variable(name, t_number, elements)
      call take(',')
      if (taken) call take_name(name)
    end do
    call expect(';')
  end subroutine variables

  subroutine dummy_arguments(signature)          ! int n, char s[n]
    integer, intent(out) :: signature
    integer :: name, before, t
    signature = 1
    before = 0
    call expect('(')
    taken = .not. is(')')
    do while (taken)
      if (.not. is_type()) call error('type expected')
      call next_token()
      call take_name(name)
      t = t_number
      call take('[')
      if (taken) then
        call expect_word(before)
        call expect(']')
        t = t_array
      end if
      call new_argument(name, t)
      signature = signature_with(signature, t)
      before = name
      call take(',')
    end do
    call expect(')')
    if (signature == 0) call error('too many arguments')
  end subroutine dummy_arguments

  subroutine local_variables()
    integer :: name
    do while (is_type())
      call next_token()
      taken = .true.
      do while (taken)
        call take_name(name)
        frame = frame + 8
        call new_local(name, -frame, t_number)
        call take(',')
      end do
      call expect(';')
    end do
  end subroutine local_variables

  subroutine function_unit(name, its_result)
    integer, intent(in) :: name, its_result
    integer :: signature, label
    call dummy_arguments(signature)
    if (class(name) == 0) call new_function(name, signature, its_result)
    if (class(name) /= c_function) call error('name used twice')
    if (type(name) /= its_result .or. size(name) /= signature) call error('declared in another way than before')
    if (is(';')) then
      call next_token()
      call leave_scope(0)
    else
      if (has_body(name) /= 0) call error('name used twice')
      has_body(name) = 1
      call expect('{')
      call begin_body(label)
      call local_variables()
      call block()
      call end_body(name, label)
    end if
  end subroutine function_unit

  subroutine outside()                           ! one declaration outside of functions
    integer :: name, its_result
    call take_word(w_enum)
    if (taken) then
      call constants()
      return
    end if
    its_result = t_none
    if (is_type()) its_result = t_number
    if (its_result == t_none .and. .not. is_word(w_void)) call error('declaration expected')
    call next_token()
    call take_name(name)
    if (is('(')) then
      call function_unit(name, its_result)
    else
      if (its_result == t_none) call error('a variable without a type')
      call variables(name)
    end if
  end subroutine outside

end program c1
