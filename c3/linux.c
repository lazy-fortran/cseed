/* The operations of a program under Linux on x86-64, for programs that TinyCC translates. A program reads an archive from the
   standard input and writes one, as everywhere else. setjmp keeps no registers, because TinyCC does not use them across a call */

static long linux(long number, long a, long b, long c, long d, long e, long f)
{
  long answer;
  __asm__ volatile("movq %5, %%r10\n\tmovq %6, %%r8\n\tmovq %7, %%r9\n\tsyscall"
                   : "=a" (answer) : "0" (number), "D" (a), "S" (b), "d" (c), "g" (d), "g" (e), "g" (f)
                   : "rcx", "r8", "r9", "r10", "r11", "memory");
  return answer;
}

__asm__(".text\n.globl _start\n_start:\n\tandq $-16, %rsp\n\tcall _ffc_start\n\thlt\n"
        ".globl _ffc_save_place\n_ffc_save_place:\n"
        "\tmovq (%rsp), %rax\n\tmovq %rax, 8(%rdi)\n\tleaq 8(%rsp), %rax\n\tmovq %rax, 16(%rdi)\n\tmovq %rbp, (%rdi)\n"
        "\txorl %eax, %eax\n\tret\n"
        ".globl _ffc_restore_place\n_ffc_restore_place:\n"
        "\tmovq %rsi, %rax\n\tmovq (%rdi), %rbp\n\tmovq 16(%rdi), %rsp\n\tjmp *8(%rdi)\n");

static char input[65536], output[65536];
static long input_at, input_end, output_end;

static void write_all(int number, const char *bytes, long count)
{
  long written;
  for (; count > 0; bytes += written, count -= written)
    if ((written = linux(1, number, (long)bytes, count, 0, 0, 0)) <= 0) linux(231, 1, 0, 0, 0, 0, 0);
}

int _ffc_read_byte(void)
{
  if (input_at == input_end) {
    input_at = 0;
    input_end = linux(0, 0, (long)input, sizeof input, 0, 0, 0);
    if (input_end <= 0) return input_end = 0, -1;
  }
  return input[input_at++] & 255;
}

void _ffc_write_byte(int byte)
{
  output[output_end++] = byte;
  if (output_end < sizeof output) return;
  write_all(1, output, output_end);
  output_end = 0;
}

void _ffc_write_error_byte(int byte)
{
  char one = byte;
  write_all(2, &one, 1);
}

void *_ffc_get_memory(long bytes)
{
  long place = linux(9, 0, bytes, 3, 34, -1, 0);
  if (place < 0 && place > -4096) linux(231, 1, 0, 0, 0, 0, 0);
  return (void *)place;
}

void _ffc_stop_program(int status)
{
  write_all(1, output, output_end);
  linux(231, status, 0, 0, 0, 0, 0);
}
