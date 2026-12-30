! C1 and C2. The usual C compiler builds C2 too, and both have to write the same
program stage_2
  use fortseed_language, only: needs, test_stage
  use fortseed_tools, only: next_processor, run
  implicit none
  character(len=:), allocatable :: usual

  usual = ''
  if (needs('cc')) then
    call run('mkdir -p build && cc -O2 -w -o build/host-c2 c2.c host.c')
    usual = 'build/host-c2'
  end if
  do while (next_processor())
    call test_stage('c1', 'c2', 'c2.c', 'c', usual)
  end do
end program stage_2
