! TinyCC 0.9.27, a large program for C3, the source as published but for two repairs of programs without shared libraries: calls of functions
! in the same program need no table, and the headers are sorted after the last change. C3 translates it, this TinyCC translates itself, and
! the result does so once more, to the same bytes
program tinycc
  use archives, only: library_files
  use fortseed_language, only: needs, place
  use fortseed_tools, only: build, newline, next_processor, output_line, processor, quoted, run, runs, starter, work, write_file
  implicit none
  character(len=*), parameter :: hash = 'de23af78fca90ce32dff2dd45b3432b2334740bb9bb7b05bf60fdbfc396ceb9c'
  character(len=*), parameter :: names = '-DONE_SOURCE=1 -DTCC_TARGET_X86_64 -DCONFIG_TCC_STATIC -DCONFIG_TCCBOOT -DCONFIG_TCCDIR="/lib/tcc"'
  character(len=*), parameter :: folders = '-nostdinc -I lib/tcc/include -I library/include'
  character(len=*), parameter :: t = 'build/tinycc'
  character(len=:), allocatable :: tree, here
  logical :: is_ready

  here = output_line('pwd')
  is_ready = .false.
  do while (next_processor())
    if (.not. is_ready) call get_source()
    is_ready = .true.
    call test()
    write (*, '(a)') 'TinyCC, built by C3, translates itself to the same bytes on '//processor
  end do

contains

  subroutine get_source()
    if (.not. runs('test -f '//t//'.tar.bz2')) then
      call run('for place in https://mirror.netcologne.de/savannah https://download-mirror.savannah.gnu.org/releases '// &
               'https://ftp.cc.uoc.gr/mirrors/nongnu.org https://download.savannah.gnu.org/releases; do '// &
               'curl -fsSL --retry 2 --retry-all-errors -m 60 -o '//t//'.new $place/tinycc/tcc-0.9.27.tar.bz2 && exit; done; exit 1')
      call run('echo "'//hash//'  '//t//'.new" | sha256sum -c - && mv '//t//'.new '//t//'.tar.bz2')
    end if
    tree = here//'/'//t
    call run('rm -rf '//t//' && mkdir -p '//t//'/lib/tcc && tar -xjf '//t//'.tar.bz2 -C '//t//' --strip-components=1')
    call run('cd '//t//" && sed -i '/^int gotplt_entry_type/,/^}/{/case R_X86_64_PLT32:/d;"// &
             "s/case R_X86_64_PC32:/& case R_X86_64_PLT32:/}' x86_64-link.c")
    call run('cd '//t//" && sed -i '/^\ttidy_section_headers(s1, sec_order);/d;"// &
             's|^    /\* Create the ELF file with name .filename. \*/|'// &
             "    if (file_type != TCC_OUTPUT_OBJ) tidy_section_headers(s1, sec_order);|' tccelf.c")
    call write_file(t//'/config.h', '#define TCC_VERSION "0.9.27"'//newline)
    call run('cd '//t//' && ln -sfn ../../include lib/tcc/include && ln -sfn '//here//'/c3 c3 && ln -sfn '// &
             quoted(output_line('realpath '//place('fortrt')//'/c'))//' library')
  end subroutine get_source

  subroutine test()
    character(len=:), allocatable :: files

    files = ' $(cd '//t//' && ls *.c *.h *.def) lib library c3'
    ! TinyCC translated by C3
    call write_file(work//'/commands', '-I library/include -D__linux__ -D__x86_64__ '//names//' tcc.c -N -I library/include '//library_files)
    call run('tar --format=ustar -chf '//work//'/tcc.tar -C '//work//' commands -C '//tree//files)
    call run(starter//build//'/c3 < '//work//'/tcc.tar > '//work//'/tcc.a2')
    call run('cat '//work//'/tcc.a2 '//place('fortseed')//'/runtime.a2 c3/runtime.a2 '//build//'/numbers.a2 | '//starter//build// &
             '/a2 > '//work//'/tcc')
    ! translates itself to an object file,
    call write_file(work//'/arguments', 'tcc '//folders//' '//names//' -c tcc.c -o tcc.o')
    call run('tar --format=ustar -chf '//work//'/object.tar -C '//work//' arguments -C '//tree//files)
    call run(starter//work//'/tcc < '//work//'/object.tar > '//work//'/out && tar -xOf '//work//'/out tcc.o > '//work//'/tcc.o')
    ! links it with the library to a program for Linux on x86-64,
    call write_file(work//'/arguments', 'tcc -static -nostdlib '//folders//' '//names// &
                    ' -o tcc2 tcc.o c3/linux.c lib/libtcc1.c lib/va_list.c '//library_files)
    call run('tar --format=ustar -chf '//work//'/link.tar -C '//work//' arguments tcc.o -C '//tree//' lib library c3')
    call run(starter//work//'/tcc < '//work//'/link.tar > '//work//'/out && tar -xOf '//work//'/out tcc2 > '//work//'/tcc2')
    call run('chmod +x '//work//'/tcc2')
    ! and this program writes the same object file
    call run('$(test "$(uname -m)" = x86_64 || echo qemu-x86_64) '//work//'/tcc2 < '//work//'/object.tar > '//work//'/out')
    call run('tar -xOf '//work//'/out tcc.o | cmp - '//work//'/tcc.o')
    ! So does the TinyCC that the usual compiler has built. On x86-64 only, because TinyCC copies the bytes of a long double, and ARM has
    ! another format
    if (output_line('uname -m') /= 'x86_64') return
    if (.not. needs('cc')) return
    call run("cc -O2 -w -o "//work//"/usual -I "//t//" "//escaped(names)//" "//t//"/tcc.c -lm")
    call run('cd '//t//' && '//work//'/usual '//folders//' '//escaped(names)//' -c tcc.c -o '//work//'/usual.o')
    call run('cmp '//work//'/usual.o '//work//'/tcc.o')
  end subroutine test

  ! The quotes of a definition for the shell
  function escaped(words) result(text)
    character(len=*), intent(in) :: words
    character(len=:), allocatable :: text
    integer :: i

    text = ''
    do i = 1, len(words)
      if (words(i:i) == '"') text = text//'\'
      text = text//words(i:i)
    end do
  end function escaped
end program tinycc
