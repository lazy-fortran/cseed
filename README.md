# cseed

A C compiler that builds itself from a few bytes, on the way to TinyCC and GCC. No other C compiler is needed.

| Step | Written in | Translates | State |
|---|---|---|---|
| [fortseed](https://github.com/lazy-fortran/fortseed): seed, A1, A2, F0 | bytes, assembly | the Fortran of F0 | runs on three processors |
| C1, [c1.f90](c1.f90) | Fortran of F0, 2,300 tokens and the common 5,200 | the C of `c2.c` | runs, builds C2 |
| C2, [c2.c](c2.c) | C, 9,300 tokens | a subset of C, itself | runs, translates itself |
| C3 … | C | what TinyCC needs | open |
| TinyCC 0.9.27, downloaded | C, 133,600 tokens for x86 | C | |
| GCC 4.0.4, downloaded, then newer ones | C | C and C++ | |

[ffc](https://github.com/lazy-fortran/ffc) already goes from Fortran to GCC 4.0.4. cseed shows the same for C alone, and gives the languages that need C a start without ffc.

## C1

It knows only what `c2.c` uses: functions, single variables, arrays outside of functions and as arguments, constants in `enum`, `if`, `while`, `for`, `return`, and assignments as statements. `char`, `int` and `long` all have
64 bits, which the C standard allows, so C1 has no types. Every index and every division is checked while the program runs, and the arguments of a call are compared with the function.

## C2

It knows `int`, `long`, `char`, pointers, arrays, `struct`, `enum`, functions, `if`, `while`, `for`, `switch` and `sizeof`, and compares arguments with the function. With `#pragma checked` in the first line
every index is checked and arithmetic with pointers is rejected. It has no preprocessor.

## What TinyCC needs in addition

Counted in the source of version 0.9.27: a preprocessor, function pointers, `static`, `typedef`, unsigned types, `union` (22 lines), bit fields (3), functions with variable arguments (14), `long double` (16), and a small C library.

## Run it

```sh
make -j4 test                 # for this computer: x86-64, ARM64 (aarch64) or RISC-V (riscv64)
make -j4 test ARCH=riscv64    # for another processor, with qemu-user
```

The Makefile downloads [fortseed](https://github.com/lazy-fortran/fortseed) at a fixed commit and builds C1, C2 and C2 with itself. The test also builds C2 with the usual C compiler. That one has to write the same
bytes, so a hidden error in one of the two ways would show. `tests/`
holds programs, in `tests/c1/` those for C1, whose output comes from the usual compiler (`NAME.expected`), and programs that must be rejected or stopped.

## Plan

1. C2 grows by files for the list above until it translates TinyCC. Another stage is added only if it saves more lines than it costs.
2. TinyCC translates itself, then GCC 4.0.4, and the result is compared with that of ffc.

Open: `long double` without real numbers in A2, checked C as the language of the later files, our own C library or that of ffc, TinyCC on RISC-V and ARM64.

Rules that all languages share: [fortseed](https://github.com/lazy-fortran/fortseed#rules-for-all-of-them). MIT licence.
