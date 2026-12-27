! C1: translates to A2 the part of C in which c2.c is written. Written in the Fortran of F0, on top of first_stage.f90.
!
! In this C, char, int and long have 64 bits each, which the C standard allows. So a value has no type here, sizeof counts the characters
! of a text, and an array needs 8 bytes for each element. It has functions, single variables, arrays outside of functions, arrays as
! arguments with their length before them, constants in enum, if, while, for, return, and assignments as statements only.
! Everything else is rejected. Every index, every division and every shift is checked while the program runs.
!
! Arguments are pushed from left to right. An array is pushed as its address, then its real length.
program c1
  use first_stage
  implicit none

  ! The words of the language, in the order of enter_words. 4 is int
  integer, parameter :: w_enum = 1, w_void = 2, w_char = 3, w_long = 5, w_if = 6, w_else = 7, w_while = 8, w_for = 9
  integer, parameter :: w_return = 10, w_sizeof = 11

  ! What a name means outside of functions, and in the present function, where 0 means nothing
  integer, parameter :: c_constant = 1, c_variable = 2, c_array = 3, c_function = 4
  integer :: class(name_limit)                   ! 0 for an unknown name
  integer :: place(name_limit)                   ! distance from t6, or value of a constant, or 1 for a function with a result
  integer :: size(name_limit)                    ! elements of an array, or the arguments of a function, see signature
  integer :: has_body(name_limit)                ! 1: the function is declared, 2: defined
  integer :: local_place(name_limit)             ! distance from t7
  logical :: local_array(name_limit)             ! its length stands at local_place - 8

  integer :: globals, frame, i
  logical :: is_array                            ! the expression is an array: address in t0, length in t1

  call begin()
  call enter_words('enum void char int long if else while for return sizeof ')
  call read_tokens()
  do i = 1, names
    class(i) = 0
    has_body(i) = 0
    local_place(i) = 0
  end do
  globals = 512                                  ! table of operations and memory of the runtime
  call go_to(1)
  call out_line('jump memory')
  call out_line(':start')
  call out_line('call f_main')
  call out_line('load64 t1 t6 0')
  call out_line('load64 t1 t1 20')
  call out_line('call_address t1')
  do while (kind /= k_end)
    call outside()
  end do
  call out_end(globals)

contains

  ! ====== Tokens ======

  subroutine character_in_quotes(c)
    integer, intent(out) :: c
    c = source(at)
    if (c < 0 .or. c == line_end) call error('quote missing')
    at = at + 1
    if (c /= ichar('\')) return
    c = source(at)
    at = at + 1
    if (c == ichar('n')) then
      c = line_end
    else if (c == ichar('t')) then
      c = 9
    else if (c == ichar('0')) then
      c = 0
    else if (c /= ichar('\') .and. c /= quote .and. c /= ichar('"')) then
      call error('unknown character')
    end if
  end subroutine character_in_quotes

  subroutine read_character()
    integer :: c
    at = at + 1
    call character_in_quotes(c)
    if (source(at) /= quote) call error('quote missing')
    at = at + 1
    call add_token(k_number, c)
  end subroutine read_character

  subroutine read_text()                         ! its characters without \ replace it in the source, with a 0 at the end
    integer :: first, last, c, name
    at = at + 1
    first = at
    last = at
    do while (source(at) /= ichar('"'))
      call character_in_quotes(c)
      source(last) = c
      last = last + 1
    end do
    at = at + 1
    source(last) = 0
    call keep(first, last, name)
    call add_token(k_text, name)
  end subroutine read_text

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
        call read_text()
      else if (c == ichar('/') .and. source(at + 1) == ichar('*')) then
        call skip_comment()
      else
        call read_symbol('== != <= >= && || << >> ')
      end if
      c = source(at)
    end do
    call add_token(k_end, 0)
  end subroutine read_tokens

  subroutine take_name(name)                     ! a name that is no word of the language
    integer, intent(out) :: name
    if (kind /= k_name .or. value <= w_sizeof) call error('name expected')
    name = value
    call next_token()
  end subroutine take_name

  ! ====== Expressions ======

  subroutine single()                            ! the expression has to be a single value
    if (is_array) call error('a single value expected')
  end subroutine single

  recursive subroutine expression()
    call binary(1)
    call single()
  end subroutine expression

  recursive subroutine element(name)             ! the address of name[index] in t0, behind the bracket
    integer, intent(in) :: name
    call expression()
    call expect(']')
    if (local_place(name) /= 0) then
      if (.not. local_array(name)) call error('no array')
      call out_signed('load64 t1 t7 ', local_place(name) - 8)
      call out_check('jump_outside t0 t1 c')
      call out_signed('load64 t2 t7 ', local_place(name))
    else
      if (class(name) /= c_array) call error('no array')
      call out_number('set t1 ', size(name))
      call out_check('jump_outside t0 t1 c')
      call out_line('copy t2 t6')
      call out_number('add_number t2 ', place(name))
    end if
    call out_line('set t1 3')
    call out_line('shift_left t0 t1')
    call out_line('add t0 t2')
  end subroutine element

  recursive subroutine arguments(name)           ! of a call, behind the parenthesis
    integer, intent(in) :: name
    integer :: signature, bytes
    signature = 1                                ! one binary digit for each argument, 1 for an array
    bytes = 0
    call take(')')
    do while (.not. taken)
      if (signature > 500000000) call error('too many arguments')
      call binary(1)
      call out_line('push t0')
      signature = 2*signature
      bytes = bytes + 8
      if (is_array) then
        call out_line('push t1')
        signature = signature + 1
        bytes = bytes + 8
      end if
      if (.not. is(')')) call expect(',')
      call take(')')
    end do
    if (class(name) /= c_function) call error('no function')
    if (signature /= size(name)) call error('wrong arguments')
    call out_name('call f_', name)
    call out_number('drop ', bytes)
    is_array = .false.
  end subroutine arguments

  recursive subroutine variable(name)            ! a value or an array
    integer, intent(in) :: name
    if (local_place(name) /= 0) then
      call out_signed('load64 t0 t7 ', local_place(name))
      is_array = local_array(name)
      if (is_array) call out_signed('load64 t1 t7 ', local_place(name) - 8)
    else if (class(name) == c_constant) then
      call out_number('set t0 ', place(name))
    else if (class(name) == c_variable) then
      call out_number('load64 t0 t6 ', place(name))
    else if (class(name) == c_array) then
      call out_line('copy t0 t6')
      call out_number('add_number t0 ', place(name))
      call out_number('set t1 ', size(name))
      is_array = .true.
    else
      call error('unknown name')
    end if
  end subroutine variable

  recursive subroutine primary()
    integer :: name
    is_array = .false.
    if (kind == k_number) then
      call out_number('set t0 ', value)
      call next_token()
    else if (kind == k_text) then
      call out_text(value, ' 00 00 00 00 00 00 00')
      is_array = .true.
      call next_token()
    else if (is('(')) then
      call next_token()
      call expression()
      call expect(')')
    else if (is_word(w_sizeof)) then
      call next_token()
      call expect('(')
      if (kind /= k_text) call error('text expected')
      call out_number('set t0 ', name_length(value))
      call next_token()
      call expect(')')
    else
      call take_name(name)
      if (is('(')) then
        call next_token()
        call arguments(name)
        if (place(name) == 0) call error('a function without a result')
      else if (is('[')) then
        call next_token()
        call element(name)
        call out_line('load64 t0 t0 0')
      else
        call variable(name)
      end if
    end if
  end subroutine primary

  recursive subroutine unary()
    if (is('-')) then
      call next_token()
      call unary()
      call single()
      call out_line('copy t1 t0')
      call out_line('set t0 0')
      call out_line('subtract t0 t1')
    else if (is('!')) then
      call next_token()
      call unary()
      call single()
      call out_zero()
    else
      call primary()
    end if
  end subroutine unary

  pure function level() result(r)                     ! of the operator that stands here, 0 if there is none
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
      call single()
      operator = kind
      call next_token()
      if (present <= 2) then                     ! && and ||: the right side only if the left one does not decide
        call new_label(label)
        if (present == 1) call out('jump_is_not')
        if (present == 2) call out('jump_is')
        call out_number(' t0 0 l', label)
        call binary(present + 1)
        call single()
        call out_number(':l', label)
        call out_zero()
        call out_line('equal t0 t1')
      else
        call out_line('push t0')
        call binary(present + 1)
        call single()
        call out_line('copy t1 t0')
        call out_line('pop t0')
        call out_operator(operator)
      end if
      present = level()
      if (present == 0) return
    end do
  end subroutine binary

  ! ====== Statements ======

  recursive subroutine simple_statement()        ! a call or an assignment
    integer :: name
    call take_name(name)
    if (is('(')) then
      call next_token()
      call arguments(name)
    else if (is('[')) then
      call next_token()
      call element(name)
      call expect('=')
      call out_line('push t0')
      call expression()
      call out_line('pop t1')
      call out_line('store64 t0 t1 0')
    else
      call expect('=')
      call expression()
      if (local_place(name) /= 0 .and. .not. local_array(name)) then
        call out_signed('store64 t0 t7 ', local_place(name))
      else if (local_place(name) == 0 .and. class(name) == c_variable) then
        call out_number('store64 t0 t6 ', place(name))
      else
        call error('no variable on the left')
      end if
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

  subroutine constant(n)
    integer, intent(out) :: n
    n = value
    if (kind == k_name) then
      if (class(value) /= c_constant) call error('constant expected')
      n = place(value)
    else if (kind /= k_number) then
      call error('constant expected')
    end if
    call next_token()
  end subroutine constant

  subroutine new_global(name, its_class, its_place)
    integer, intent(in) :: name, its_class, its_place
    if (class(name) /= 0) call error('name used twice')
    class(name) = its_class
    place(name) = its_place
  end subroutine new_global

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
      if (.not. is('}')) call expect(',')
      call take('}')
    end do
    call expect(';')
  end subroutine constants

  subroutine variables(first)                    ! outside of functions. The first name was read
    integer, intent(in) :: first
    integer :: name
    name = first
    do while (name /= 0)
      call new_global(name, c_variable, globals)
      call take('[')
      if (taken) then
        class(name) = c_array
        call constant(size(name))
        call expect(']')
        if (size(name) > 50000000) call error('array too large')
        globals = globals + 8*size(name)
      else
        globals = globals + 8
      end if
      if (globals > 1000000000) call error('too many bytes of variables')
      name = 0
      if (.not. is(';')) then
        call expect(',')
        call take_name(name)
      end if
    end do
    call expect(';')
  end subroutine variables

  subroutine new_local(name, its_place, its_array)
    integer, intent(in) :: name, its_place
    logical, intent(in) :: its_array
    if (local_place(name) /= 0) call error('name used twice')
    local_place(name) = its_place
    local_array(name) = its_array
  end subroutine new_local

  subroutine dummy_arguments(signature)          ! int n, char s[n]
    integer, intent(out) :: signature
    integer :: name, before, distance, i
    signature = 1
    distance = 16
    before = 0
    call take(')')
    do while (.not. taken)
      if (signature > 500000000) call error('too many arguments')
      if (.not. is_type()) call error('type expected')
      call next_token()
      call take_name(name)
      do i = 1, names                            ! the arguments before this one stand higher
        if (local_place(i) /= 0) local_place(i) = local_place(i) + 8
      end do
      call new_local(name, distance, .false.)
      call take('[')
      if (taken) then
        if (before == 0 .or. .not. is_word(before)) call error('the length stands before the array')
        call next_token()
        call expect(']')
        local_array(name) = .true.
        do i = 1, names
          if (local_place(i) /= 0) local_place(i) = local_place(i) + 8
        end do
      end if
      signature = 2*signature
      if (local_array(name)) signature = signature + 1
      before = name
      if (.not. is(')')) call expect(',')
      call take(')')
    end do
  end subroutine dummy_arguments

  subroutine local_variables()
    integer :: name
    do while (is_type())
      call next_token()
      taken = .true.
      do while (taken)
        call take_name(name)
        frame = frame + 8
        call new_local(name, -frame, .false.)
        call take(',')
      end do
      call expect(';')
    end do
  end subroutine local_variables

  subroutine function_unit(name, has_result)
    integer, intent(in) :: name, has_result
    integer :: signature, i
    if (class(name) == 0) call new_global(name, c_function, has_result)
    if (class(name) /= c_function .or. place(name) /= has_result) call error('name used twice')
    signature = size(name)
    call dummy_arguments(size(name))
    if (has_body(name) /= 0 .and. signature /= size(name)) call error('other arguments than before')
    if (has_body(name) == 0) has_body(name) = 1  ! 1: declared, 2: defined
    if (is(';')) then
      call next_token()
    else
      if (has_body(name) == 2) call error('name used twice')
      has_body(name) = 2
      call expect('{')
      frame = 0
      call local_variables()
      call out_name(':f_', name)
      call out_line('push t7')
      call out_line('stack_to t7')
      call out_number('reserve ', frame)
      call block()
      call out_leave()
    end if
    do i = 1, names
      local_place(i) = 0
    end do
  end subroutine function_unit

  subroutine outside()                           ! one declaration outside of functions
    integer :: name, has_result
    call take_word(w_enum)
    if (taken) then
      call constants()
      return
    end if
    has_result = 0
    if (is_type()) has_result = 1
    if (has_result == 0 .and. .not. is_word(w_void)) call error('declaration expected')
    call next_token()
    call take_name(name)
    call take('(')
    if (taken) then
      call function_unit(name, has_result)
    else
      if (has_result == 0) call error('a variable without a type')
      call variables(name)
    end if
  end subroutine outside
end program c1
