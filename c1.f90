! C1: translates to A2 the part of C in which c2.c is written. Written in the Fortran of F0.
!
! In this C, char, int and long have 64 bits each, which the C standard allows. So a value has no type here, sizeof counts the characters
! of a text, and an array needs 8 bytes for each element. It has functions, single variables, arrays outside of functions, arrays as
! arguments with their length before them, constants in enum, if, while, for, return, and assignments as statements only.
! Everything else is rejected. Every index and every division is checked while the program runs.
!
! The translated program: t6 = variables outside of functions, t7 = frame, values in t0, right side of an operator in t1.
! Arguments are pushed from left to right. An array is pushed as its address, then its real length.
program c1
  implicit none
  external :: get_byte, put_byte, put_error_byte

  ! Characters and tokens
  integer, parameter :: line_end = 10, quote = 39
  integer :: next_byte, line
  integer, parameter :: k_end = 0, k_number = 1, k_name = 2, k_text = 3    ! or the character c + 256, two: c + 256 + 256*d
  integer :: kind, value                         ! the present token. value: number, number of the name, length of the text
  integer :: taken                               ! result of take
  integer, parameter :: text_limit = 1000
  integer :: text(text_limit)

  ! Names. The first ones are the words of the language, in the order of enter_words. 4 is int
  integer, parameter :: name_limit = 2000, letter_limit = 40000
  integer, parameter :: w_enum = 1, w_void = 2, w_char = 3, w_long = 5, w_if = 6, w_else = 7, w_while = 8, w_for = 9
  integer, parameter :: w_return = 10, w_sizeof = 11
  integer :: names, name_first(name_limit), name_length(name_limit), letters, letter(letter_limit)

  ! What a name means outside of functions, and in the present function, where 0 means nothing
  integer, parameter :: c_constant = 1, c_variable = 2, c_array = 3, c_function = 4
  integer :: class(name_limit)                   ! 0 for an unknown name
  integer :: place(name_limit)                   ! distance from t6, or value of a constant, or 1 for a function with a result
  integer :: size(name_limit)                    ! elements of an array, or the arguments of a function, see signature
  integer :: has_body(name_limit)
  integer :: local_place(name_limit)             ! distance from t7
  integer :: local_array(name_limit)             ! 1 for an array, its length then stands at local_place - 8

  integer :: globals, frame, labels
  integer :: is_array                            ! 1 if the expression is an array: address in t0, length in t1
  integer, parameter :: line_limit = 20000
  integer :: line_checked(line_limit)            ! 1 if a check of this line can stop the program

  names = 0
  letters = 0
  labels = 0
  globals = 512                                  ! table of operations and memory of the runtime
  line = 1
  call enter_words('enum void char int long if else while for return sizeof ')
  call get_byte(next_byte)
  call next_token()
  call out_line('jump memory')
  call out_line(':start')
  call out_line('call f_main')
  call out_line('load64 t1 t6 0')
  call out_line('load64 t1 t1 20')
  call out_line('call_address t1')
  do while (kind /= k_end)
    call outside()
  end do
  call out_line(':memory')
  call out_line('copy t5 t0')
  call out_number('set t0 ', globals)
  call out_line('load64 t1 t5 18')
  call out_line('call_address t1')
  call out_line('copy t6 t0')
  call out_line('store64 t5 t6 0')
  call out_line('jump start')
  call write_checks()

contains

  ! ====== Output ======

  subroutine out(s)
    character(len=*), intent(in) :: s
    integer :: i
    do i = 1, len(s)
      call put_byte(ichar(s(i:i)))
    end do
  end subroutine out

  subroutine out_line(s)
    character(len=*), intent(in) :: s
    call out(s)
    call put_byte(line_end)
  end subroutine out_line

  recursive subroutine out_hex(n)                ! 0 or more
    integer, intent(in) :: n
    integer :: digit
    if (n > 15) call out_hex(n/16)
    digit = mod(n, 16)
    if (digit < 10) then
      call put_byte(ichar('0') + digit)
    else
      call put_byte(ichar('a') + digit - 10)
    end if
  end subroutine out_hex

  subroutine out_number(s, n)                    ! an instruction with a number at its end
    character(len=*), intent(in) :: s
    integer, intent(in) :: n
    call out(s)
    call out_hex(n)
    call put_byte(line_end)
  end subroutine out_number

  subroutine out_frame(s, distance)              ! an instruction with a distance from t7, which may be negative
    character(len=*), intent(in) :: s
    integer, intent(in) :: distance
    integer :: shift
    call out(s)
    do shift = 28, 0, -4
      call out_hex(iand(ishft(distance, -shift), 15))
    end do
    call put_byte(line_end)
  end subroutine out_frame

  subroutine out_name(s, name)
    character(len=*), intent(in) :: s
    integer, intent(in) :: name
    integer :: i
    call out(s)
    do i = 1, name_length(name)
      call put_byte(letter(name_first(name) + i))
    end do
    call put_byte(line_end)
  end subroutine out_name

  subroutine out_check(s)                        ! a jump out of the program, which then shows the line
    character(len=*), intent(in) :: s
    call out_number(s, line)
    line_checked(line) = 1
  end subroutine out_check

  subroutine write_checks()
    integer :: i
    do i = 1, line
      if (line_checked(i) == 1) then
        call out_number(':c', i)
        call out_number('set t3 ', i)
        call out_line('call x_outside')
      end if
    end do
  end subroutine write_checks

  ! ====== Errors ======

  subroutine error(reason)
    character(len=*), intent(in) :: reason
    integer :: i
    call error_text('line ')
    call error_number(line)
    call error_text(': ')
    call error_text(reason)
    if (kind == k_name) then
      call error_text(', near: ')
      do i = 1, name_length(value)
        call put_error_byte(letter(name_first(value) + i))
      end do
    end if
    call put_error_byte(line_end)
    stop 1
  end subroutine error

  subroutine error_text(s)
    character(len=*), intent(in) :: s
    integer :: i
    do i = 1, len(s)
      call put_error_byte(ichar(s(i:i)))
    end do
  end subroutine error_text

  recursive subroutine error_number(n)
    integer, intent(in) :: n
    if (n > 9) call error_number(n/10)
    call put_error_byte(ichar('0') + mod(n, 10))
  end subroutine error_number

  subroutine limit(n, most)
    integer, intent(in) :: n, most
    if (n > most) call error('program too large')
  end subroutine limit

  ! ====== Tokens ======

  subroutine advance()                           ! to the next character
    if (next_byte == line_end) then
      line = line + 1
      call limit(line, line_limit)
    end if
    call get_byte(next_byte)
  end subroutine advance

  function is_digit(c) result(r)
    integer, intent(in) :: c
    integer :: r
    r = 0
    if (c >= ichar('0') .and. c <= ichar('9')) r = 1
  end function is_digit

  function is_letter(c) result(r)
    integer, intent(in) :: c
    integer :: r
    r = 0
    if (c >= ichar('a') .and. c <= ichar('z') .or. c >= ichar('A') .and. c <= ichar('Z') .or. c == ichar('_')) r = 1
  end function is_letter

  subroutine find_name()                         ! value = number of the name behind the last letters, a new one if unknown
    integer :: length, i
    length = letters - name_first(names + 1)
    value = 1
    do while (value <= names)
      if (name_length(value) == length) then
        do i = 1, length
          if (letter(name_first(value) + i) /= letter(name_first(names + 1) + i)) exit
        end do
        if (i > length) then
          letters = name_first(names + 1)
          return
        end if
      end if
      value = value + 1
    end do
    names = names + 1
    call limit(names, name_limit - 1)
    name_length(names) = length
    name_first(names + 1) = letters
    class(names) = 0
    has_body(names) = 0
    local_place(names) = 0
  end subroutine find_name

  subroutine add_letter(c)
    integer, intent(in) :: c
    letters = letters + 1
    call limit(letters, letter_limit)
    letter(letters) = c
  end subroutine add_letter

  subroutine enter_words(s)                      ! in the order of w_..., a blank behind each
    character(len=*), intent(in) :: s
    integer :: i
    name_first(1) = 0
    do i = 1, len(s)
      if (s(i:i) == ' ') then
        call find_name()
      else
        call add_letter(ichar(s(i:i)))
      end if
    end do
  end subroutine enter_words

  subroutine character_in_quotes(c)
    integer, intent(out) :: c
    c = next_byte
    if (c < 0 .or. c == line_end) call error('quote missing')
    call advance()
    if (c /= ichar('\')) return
    c = next_byte
    call advance()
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

  subroutine comment()                           ! the present character is the star behind the slash
    integer :: before
    before = 0
    call advance()
    do while (before /= ichar('*') .or. next_byte /= ichar('/'))
      if (next_byte < 0) call error('comment without end')
      before = next_byte
      call advance()
    end do
    call advance()
  end subroutine comment

  recursive subroutine next_token()
    integer :: c, d
    value = 0
    do while (next_byte == ichar(' ') .or. next_byte == line_end)
      call advance()
    end do
    c = next_byte
    kind = k_end
    if (c < 0) return
    if (is_digit(c) == 1) then
      kind = k_number
      do while (is_digit(next_byte) == 1)
        if (value > (2147483647 - (next_byte - ichar('0')))/10) call error('number too large')
        value = 10*value + (next_byte - ichar('0'))
        call advance()
      end do
      if (is_letter(next_byte) == 1) call error('unknown number')
      return
    end if
    if (is_letter(c) == 1) then
      kind = k_name
      do while (is_letter(next_byte) == 1 .or. is_digit(next_byte) == 1)
        call add_letter(next_byte)
        call advance()
      end do
      call find_name()
      return
    end if
    call advance()
    if (c == quote) then
      kind = k_number
      call character_in_quotes(value)
      if (next_byte /= quote) call error('quote missing')
      call advance()
    else if (c == ichar('"')) then
      kind = k_text
      do while (next_byte /= ichar('"'))
        value = value + 1
        call limit(value, text_limit - 1)
        call character_in_quotes(d)
        text(value) = d
      end do
      value = value + 1
      text(value) = 0
      call advance()
    else if (c == ichar('/') .and. next_byte == ichar('*')) then
      call comment()
      call next_token()
    else
      kind = c + 256
      d = next_byte
      if (d == ichar('=') .and. (c == ichar('=') .or. c == ichar('!') .or. c == ichar('<') .or. c == ichar('>')) &
        .or. d == c .and. (c == ichar('&') .or. c == ichar('|') .or. c == ichar('<') .or. c == ichar('>'))) then
        kind = kind + 256*d
        call advance()
      end if
    end if
  end subroutine next_token

  function is(s) result(r)                       ! 1 if this symbol of one or two characters stands here
    character(len=*), intent(in) :: s
    integer :: r, wanted
    wanted = ichar(s(1:1)) + 256
    if (len(s) == 2) wanted = wanted + 256*ichar(s(len(s):len(s)))
    r = 0
    if (kind == wanted) r = 1
  end function is

  function is_word(word) result(r)
    integer, intent(in) :: word
    integer :: r
    r = 0
    if (kind == k_name .and. value == word) r = 1
  end function is_word

  subroutine take(s)                             ! taken = 1 if this symbol stood here
    character(len=*), intent(in) :: s
    taken = is(s)
    if (taken == 1) call next_token()
  end subroutine take

  subroutine expect(s)
    character(len=*), intent(in) :: s
    call take(s)
    if (taken == 1) return
    call error_text('missing: ')
    call error_text(s)
    call error_text('  ')
    call error('syntax')
  end subroutine expect

  subroutine take_name(name)                     ! a name that is no word of the language
    integer, intent(out) :: name
    if (kind /= k_name .or. value <= w_sizeof) call error('name expected')
    name = value
    call next_token()
  end subroutine take_name

  subroutine take_word(word)                     ! taken = 1 if this word of the language stood here
    integer, intent(in) :: word
    taken = is_word(word)
    if (taken == 1) call next_token()
  end subroutine take_word

  ! ====== Expressions ======

  subroutine new_label(label)
    integer, intent(out) :: label
    labels = labels + 1
    label = labels
  end subroutine new_label

  subroutine single()                            ! the expression has to be a single value
    if (is_array == 1) call error('a single value expected')
  end subroutine single

  recursive subroutine expression()
    call binary(1)
    call single()
  end subroutine expression

  subroutine text_constant()                     ! its bytes stand between the instructions
    integer :: label, i
    call new_label(label)
    call out_number('jump l', label)
    call out_number(':d', label)
    do i = 1, value
      call out_hex(text(i)/16)
      call out_hex(mod(text(i), 16))
      call out_line(' 00 00 00 00 00 00 00')
    end do
    call out_number(':l', label)
    call out_number('address t0 d', label)
    call out_number('set t1 ', value)
    is_array = 1
    call next_token()
  end subroutine text_constant

  recursive subroutine element(name)             ! the address of name[index] in t0, behind the bracket
    integer, intent(in) :: name
    call expression()
    call expect(']')
    if (local_place(name) /= 0) then
      if (local_array(name) == 0) call error('no array')
      call out_frame('load64 t1 t7 ', local_place(name) - 8)
      call out_check('jump_outside t0 t1 c')
      call out_frame('load64 t2 t7 ', local_place(name))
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
    do while (taken == 0)
      if (signature > 500000000) call error('too many arguments')
      call binary(1)
      call out_line('push t0')
      if (is_array == 1) call out_line('push t1')
      signature = 2*signature + is_array
      bytes = bytes + 8 + 8*is_array
      if (is(')') == 0) call expect(',')
      call take(')')
    end do
    if (class(name) /= c_function) call error('no function')
    if (signature /= size(name)) call error('wrong arguments')
    call out_name('call f_', name)
    call out_number('drop ', bytes)
    is_array = 0
  end subroutine arguments

  recursive subroutine variable(name)            ! a value or an array
    integer, intent(in) :: name
    if (local_place(name) /= 0) then
      call out_frame('load64 t0 t7 ', local_place(name))
      is_array = local_array(name)
      if (is_array == 1) call out_frame('load64 t1 t7 ', local_place(name) - 8)
    else if (class(name) == c_constant) then
      call out_number('set t0 ', place(name))
    else if (class(name) == c_variable) then
      call out_number('load64 t0 t6 ', place(name))
    else if (class(name) == c_array) then
      call out_line('copy t0 t6')
      call out_number('add_number t0 ', place(name))
      call out_number('set t1 ', size(name))
      is_array = 1
    else
      call error('unknown name')
    end if
  end subroutine variable

  recursive subroutine primary()
    integer :: name
    is_array = 0
    if (kind == k_number) then
      call out_number('set t0 ', value)
      call next_token()
    else if (kind == k_text) then
      call text_constant()
    else if (is('(') == 1) then
      call next_token()
      call expression()
      call expect(')')
    else if (is_word(w_sizeof) == 1) then
      call next_token()
      call expect('(')
      if (kind /= k_text) call error('text expected')
      call out_number('set t0 ', value)
      call next_token()
      call expect(')')
    else
      call take_name(name)
      if (is('(') == 1) then
        call next_token()
        call arguments(name)
        if (place(name) == 0) call error('a function without a result')
      else if (is('[') == 1) then
        call next_token()
        call element(name)
        call out_line('load64 t0 t0 0')
      else
        call variable(name)
      end if
    end if
  end subroutine primary

  subroutine equals_zero()                       ! 1 for 0, 0 for everything else
    call out_line('set t1 0')
    call out_line('equal t0 t1')
  end subroutine equals_zero

  recursive subroutine unary()
    if (is('-') == 1) then
      call next_token()
      call unary()
      call single()
      call out_line('copy t1 t0')
      call out_line('set t0 0')
      call out_line('subtract t0 t1')
    else if (is('!') == 1) then
      call next_token()
      call unary()
      call single()
      call equals_zero()
    else
      call primary()
    end if
  end subroutine unary

  function level() result(r)                     ! of the operator that stands here, 0 if there is none
    integer :: r
    r = 0
    if (is('||') == 1) r = 1
    if (is('&&') == 1) r = 2
    if (is('&') == 1) r = 3
    if (is('==') == 1 .or. is('!=') == 1) r = 4
    if (is('<') == 1 .or. is('>') == 1 .or. is('<=') == 1 .or. is('>=') == 1) r = 5
    if (is('<<') == 1 .or. is('>>') == 1) r = 6
    if (is('+') == 1 .or. is('-') == 1) r = 7
    if (is('*') == 1 .or. is('/') == 1 .or. is('%') == 1) r = 8
  end function level

  subroutine operation(operator)                 ! t0 = t0 operator t1
    integer, intent(in) :: operator
    integer :: c, d
    c = mod(operator, 256)
    d = operator/256 - 1                         ! the second character, 0 if there is none
    if (c == ichar('/') .or. c == ichar('%')) call out_check('jump_is t1 0 c')
    if (c == ichar('*')) call out_line('multiply t0 t1')
    if (c == ichar('/')) call out_line('divide t0 t1')
    if (c == ichar('%')) call out_line('remainder t0 t1')
    if (c == ichar('+')) call out_line('add t0 t1')
    if (c == ichar('-')) call out_line('subtract t0 t1')
    if (c == ichar('&')) call out_line('and t0 t1')
    if (c == ichar('<') .and. d == c) call out_line('shift_left t0 t1')
    if (c == ichar('>') .and. d == c) call out_line('shift_right t0 t1')
    if (c == ichar('=') .or. c == ichar('!')) call out_line('equal t0 t1')
    if (c == ichar('!') .or. c == ichar('>') .and. d == ichar('=')) then
      if (c == ichar('>')) call out_line('less t0 t1')
      call equals_zero()
    end if
    if (c == ichar('<') .and. d == 0) call out_line('less t0 t1')
    if (c == ichar('<') .and. d == ichar('=')) call out_line('less_equal t0 t1')
    if (c == ichar('>') .and. d == 0) then
      call out_line('less_equal t0 t1')
      call equals_zero()
    end if
  end subroutine operation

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
        call equals_zero()
        call out_line('equal t0 t1')
      else
        call out_line('push t0')
        call binary(present + 1)
        call single()
        call out_line('copy t1 t0')
        call out_line('pop t0')
        call operation(operator)
      end if
      present = level()
      if (present == 0) return
    end do
  end subroutine binary

  ! ====== Statements ======

  recursive subroutine simple_statement()        ! a call or an assignment
    integer :: name
    call take_name(name)
    if (is('(') == 1) then
      call next_token()
      call arguments(name)
    else if (is('[') == 1) then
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
      if (local_place(name) /= 0 .and. local_array(name) == 0) then
        call out_frame('store64 t0 t7 ', local_place(name))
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
    if (taken == 1) then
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

  subroutine leave()                             ! the present function
    call out_line('stack_from t7')
    call out_line('pop t7')
    call out_line('return')
  end subroutine leave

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
      if (is(';') == 0) call expression()
      call expect(';')
      call leave()
    else if (word /= 0) then
      call error('statement expected')
    else if (is('{') == 1) then
      call next_token()
      call block()
    else
      call simple_statement()
      call expect(';')
    end if
  end subroutine statement

  recursive subroutine block()                   ! statements up to the brace
    call take('}')
    do while (taken == 0)
      call statement()
      call take('}')
    end do
  end subroutine block

  ! ====== Declarations ======

  function is_type() result(r)
    integer :: r
    r = 0
    if (kind == k_name .and. value >= w_char .and. value <= w_long) r = 1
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
    do while (taken == 0)
      call take_name(name)
      call take('=')
      if (taken == 1) call constant(n)
      call new_global(name, c_constant, n)
      n = n + 1
      if (is('}') == 0) call expect(',')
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
      if (taken == 1) then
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
      if (is(';') == 0) then
        call expect(',')
        call take_name(name)
      end if
    end do
    call expect(';')
  end subroutine variables

  subroutine new_local(name, its_place, its_array)
    integer, intent(in) :: name, its_place, its_array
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
    do while (taken == 0)
      if (signature > 500000000) call error('too many arguments')
      if (is_type() == 0) call error('type expected')
      call next_token()
      call take_name(name)
      do i = 1, names                            ! the arguments before this one stand higher
        if (local_place(i) /= 0) local_place(i) = local_place(i) + 8
      end do
      call new_local(name, distance, 0)
      call take('[')
      if (taken == 1) then
        if (before == 0 .or. is_word(before) == 0) call error('the length stands before the array')
        call next_token()
        call expect(']')
        local_array(name) = 1
        do i = 1, names
          if (local_place(i) /= 0) local_place(i) = local_place(i) + 8
        end do
      end if
      signature = 2*signature + local_array(name)
      before = name
      if (is(')') == 0) call expect(',')
      call take(')')
    end do
  end subroutine dummy_arguments

  subroutine local_variables()
    integer :: name
    do while (is_type() == 1)
      call next_token()
      taken = 1
      do while (taken == 1)
        call take_name(name)
        frame = frame + 8
        call new_local(name, -frame, 0)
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
    if (is(';') == 1) then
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
      call leave()
    end if
    do i = 1, names
      local_place(i) = 0
    end do
  end subroutine function_unit

  subroutine outside()                           ! one declaration outside of functions
    integer :: name, has_result
    call take_word(w_enum)
    if (taken == 1) then
      call constants()
      return
    end if
    has_result = is_type()
    if (has_result == 0 .and. is_word(w_void) == 0) call error('declaration expected')
    call next_token()
    call take_name(name)
    call take('(')
    if (taken == 1) then
      call function_unit(name, has_result)
    else
      if (has_result == 0) call error('a variable without a type')
      call variables(name)
    end if
  end subroutine outside
end program c1
