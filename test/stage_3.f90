! C3 translates itself to the same bytes, also when the usual C compiler has built it, and test programs in tests/c3 that use the C library:
!   NAME.c            has to give NAME.expected, which ends with the status
!   rejected_NAME.c   has to be rejected with status 1 and a message
!   stopped_NAME.c    has to stop with status 2 and a message
program stage_3
  use archives, only: library_files, sources, translate_archive
  use fortseed_language, only: needs, place
  use fortseed_tools, only: build, fail, newline, next_processor, number_text, output_of, processor, read_file, run, starter, work, write_file
  implicit none
  character(len=:), allocatable :: names
  logical :: has_usual
  integer :: count, length

  has_usual = needs('cc')
  if (has_usual) call run('mkdir -p build && cat '//sources//' > build/c3.c && cc -O2 -w -fwrapv -o build/host-c3 build/c3.c host.c')
  do while (next_processor())
    call run('cat '//sources//' | '//starter//build//'/c3 | cmp - '//build//'/c3.a2')
    if (has_usual) call run('cat '//sources//' | build/host-c3 | cmp - '//build//'/c3.a2')
    names = output_of('ls tests/c3/*.c')
    count = 0
    do while (len(names) > 0)
      length = index(names, newline)
      call test(names(len('tests/c3/') + 1:length - 3))
      names = names(length + 1:)
      count = count + 1
    end do
    write (*, '(a)') number_text(count)//' programs passed with c3 on '//processor
  end do

contains

  subroutine test(name)
    character(len=*), intent(in) :: name
    character(len=:), allocatable :: message, output, expected
    integer :: status

    if (index(name, 'rejected_') == 1) then
      message = output_of(starter//build//'/c3 < tests/c3/'//name//'.c 2>&1 > /dev/null', status)
      if (status /= 1 .or. len(message) == 0) call fail(name//': status '//number_text(status)//' instead of 1', message)
    else if (index(name, 'stopped_') == 1) then
      call run(starter//build//'/c3 < tests/c3/'//name//'.c > '//work//'/text')
      call run('cat '//work//'/text '//place('fortseed')//'/runtime.a2 c3/runtime.a2 '//build//'/numbers.a2 | '//starter//build// &
               '/a2 > '//work//'/program')
      message = output_of('timeout 20 '//starter//work//'/program < /dev/null 2>&1 > /dev/null', status)
      if (status /= 2 .or. len(message) == 0) call fail(name//': status '//number_text(status)//' instead of 2', message)
    else
      call run('rm -rf '//work//'/files && mkdir '//work//'/files && cp tests/c3/'//name//'.c '//work//'/files')
      call translate_archive(work//'/files', '-I library/include '//name//'.c '//library_files, work//'/program')
      call write_file(work//'/program.arguments', 'program')
      call run('cd '//work//' && tar --format=ustar -cf arguments.tar program.arguments')
      output = output_of('timeout 60 '//starter//work//'/program < '//work//'/arguments.tar > '//work//'/result; status=$?; '// &
                         '{ tar -xOf '//work//'/result ./- 2> /dev/null || tar -xOf '//work//'/result -- -; }; echo "status $status"')
      expected = read_file('tests/c3/'//name//'.expected')
      if (len(output) /= len(expected) .or. output /= expected) call fail(name//': other output', output)
    end if
  end subroutine test
end program stage_3
