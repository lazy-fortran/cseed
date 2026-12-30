! C3 reads one file or an archive, whose first file holds its commands. The programs it makes read their arguments and files that way, too
module archives
  use fortseed_language, only: place
  use fortseed_tools, only: build, output_line, quoted, run, starter, write_file
  implicit none
  private
  public :: translate_archive, library_files

  character(len=*), parameter, public :: sources = 'c3/text.c c3/numbers.c c3/preprocessor.c c3/types.c c3/output.c c3/expressions.c '// &
                                         'c3/declarations.c c3/statements.c c3/main.c'
  character(len=*), parameter :: library_files = 'library/start.c library/files.c library/memory.c library/sort.c library/text.c '// &
                                 'library/numbers.c library/math.c library/time.c'

contains

  ! PROGRAM from the archive of a folder: C3 follows the file `commands` in it. The C library of fortrt is there too
  subroutine translate_archive(folder, commands, program)
    character(len=*), intent(in) :: folder, commands, program

    call write_file(folder//'/commands', commands)
    call run('ln -sfn '//quoted(output_line('realpath '//place('fortrt')//'/c'))//' '//folder//'/library')
    call run('cd '//folder//' && tar --format=ustar --owner=0 --group=0 --mtime=@0 -chf '//program//'.tar commands $(ls | grep -vx commands)')
    call run(starter//build//'/c3 < '//program//'.tar > '//program//'.a2')
    call run('cat '//program//'.a2 '//place('fortseed')//'/runtime.a2 c3/runtime.a2 '//build//'/numbers.a2 | '// &
             starter//build//'/a2 > '//program)
  end subroutine translate_archive
end module archives
