# cseed

GCC for C and C++, built from a few bytes. No other compiler is needed.

```sh
sh bootstrap.sh gcc    # Linux on x86-64: GCC 4.0.4 for C, build/gcc/bin/gcc
sh bootstrap.sh c++    # and on to GCC 16.2 for C and C++, build/c++/bin/gcc and g++
```

`sh bootstrap.sh c++` takes 20 minutes with 16 cores and needs up to 4 GB on the disk. `JOBS=8` limits the number of programs that run at the same time.

| Step | Written in | Translates | State |
|---|---|---|---|
| [fortseed](https://github.com/lazy-fortran/fortseed): seed, A1, A2, F0 | bytes, assembly | the Fortran of F0 | runs on three processors |
| C1, [c1.f90](c1.f90) | Fortran of F0, 2,300 tokens and the common 5,200 | the C of `c2.c` | runs, builds C2 |
| C2, [c2.c](c2.c) | C, 9,300 tokens | a subset of C, itself | runs, translates itself |
| C3, [c3/](c3) | C, 4,400 lines | C as GCC 4.0.4 and TinyCC use it, itself | runs, translates itself |
| GCC 4.0.4, downloaded | C | C | builds itself, with the bytes of the way through ffc |
| GCC 4.7.4, 10.5, 16.2, downloaded | C, then C++ | C and C++ | 16.2 builds itself, to the same bytes |

[ffc](https://github.com/lazy-fortran/ffc) goes from Fortran to GCC 4.0.4. cseed does the same with C alone, so each way checks the other. Both were run inside FortOS from the seed on,
with the lists of [linuxseed](https://github.com/lazy-fortran/linuxseed): GCC 4.0.4, binutils 2.17 and musl 1.2.5, then the same programs translated by this GCC, then once more by the result. All programs and libraries
are the same byte for byte, on both ways. From there linuxseed goes on to Linux.

## C1

It knows only what `c2.c` uses: functions, single variables, arrays outside of functions and as arguments, constants in `enum`, `if`, `while`, `for`, `return`, and assignments as statements. `char`, `int` and `long` all have
64 bits, which the C standard allows, so C1 has no types. Every index and every division is checked while the program runs, and the arguments of a call are compared with the function.

## C2

It knows `int`, `long`, `char`, pointers, arrays, `struct`, `enum`, functions, `if`, `while`, `for`, `switch` and `sizeof`, and compares arguments with the function. With `#pragma checked` in the first line
every index is checked and arithmetic with pointers is rejected. It has no preprocessor.

## C3

It knows C90 and what the two programs use of C99 and GNU C: `long long`, `inline`, arrays with a length that the program calculates, `__attribute__` as a word without effect. The files stand in the order `text`, `numbers`,
`preprocessor`, `types`, `output`, `expressions`, `declarations`, `statements`, `main` and are one text for C2.

- Input is one C file, or a `tar` archive. Its first file then holds the commands: `-I FOLDER`, `-D NAME=VALUE`, names of C files, `-N` to forget folders and definitions, `-E` for the tokens behind the preprocessor. Output is A2.
- [steps](steps) builds C3 from the seed inside FortOS, where it can translate GCC in the place of ffc.
- The C library is that of [fortrt](https://github.com/lazy-fortran/fortrt), downloaded at a fixed commit.
- A2 has no real numbers, so `numbers.c` calculates them with whole numbers. It is a part of C3, and `#pragma runtime` makes it a part of the runtime of all other programs. `long double` takes 16 bytes as usual, but is calculated with 53 bits instead of 64.
- `#pragma checked` checks the index of arrays whose length is known, not of arrays that are arguments.
- Rejected are functions inside of functions, statements as expressions, compound literals, complex numbers and vectors.

## GCC

[gcc/by_c3.sh](gcc/by_c3.sh) downloads GCC 4.0.4, binutils 2.17 and the C library musl 1.2.5 and compares them with [gcc/sha256](gcc/sha256). C3 translates GCC and binutils. These translate musl and themselves,
and the result does so again, to the same bytes. The steps are lists in [linuxseed](https://github.com/lazy-fortran/linuxseed). `cc1`, the compiler proper of GCC, has the same bytes as the one
built in FortOS. `build/gcc/bin/gcc` finds its headers and its library itself and makes static programs.

## C++

GCC 4.0.4 is written in C, newer versions in C++. [gcc/cxx.sh](gcc/cxx.sh) goes the usual way between them: 4.0.4 translates 4.7.4, the last series in C, whose C++ compiler translates 10.5, and this 16.2.
C++ thus has no compiler of its own here, it grows from C.

## Lua, Python and other programs in C

```sh
sh bootstrap.sh lua       # Lua 5.5.1, build/lua/bin/lua
sh bootstrap.sh python    # CPython 3.15.3, build/python/bin/python3
sh bootstrap.sh shell     # a shell with gcc, g++, make and the other programs from the seed, and nothing else, for your own builds
```

[gcc/more.sh](gcc/more.sh) builds both the usual way, with GCC 16.2 and the programs of its folder, in one or two minutes. They are static programs. This Python has no `pip`, `ssl` and `ctypes`, because these need OpenSSL or
libraries that are loaded at run time. A Lua in Lua and a Python in Python, without C, are the aim of [luaseed](https://github.com/lazy-fortran/luaseed) and [pyseed](https://github.com/lazy-fortran/pyseed).

These versions need `make`, a shell, `sed`, bison and more. GCC 4.0.4 builds them first. Everything then runs in a folder that holds only programs grown from the seed, so no program of your computer takes part, only its kernel.
`unshare` enters the folder without the rights of root. Ubuntu forbids that from version 23.10 on, until `sudo sysctl kernel.apparmor_restrict_unprivileged_userns=0`.

## Sources

Every compiler, assembler, linker and library in the result is translated here from source. This remains:

- The kernel and, up to GCC 4.0.4, the shell, `tar`, `sed` and `curl` are those of your computer. They translate nothing.
- The archives of GNU contain C files that other programs have written, for example the parser of GCC 4.0.4 by bison, and the scripts `configure`. They are texts that one can read and they are used as they are.
- Some archives contain translated files as data for tests of languages that are not built here. No step reads them.

## TinyCC as a test

TinyCC 0.9.27 is a large program that GCC does not need, but that shows errors within seconds. The test [test/tinycc.f90](test/tinycc.f90) downloads it and repairs two places of its linker with `sed`. C3 translates it, this TinyCC translates itself,
and the result does so once more. Both object files are equal, on every processor, and on x86-64 equal to that of a TinyCC built by the usual compiler.

## Run it

```sh
sh bootstrap.sh            # C1, C2 and C3 for this computer: x86-64, ARM64 (aarch64) or RISC-V (riscv64), into build/x86_64
sh bootstrap.sh riscv64    # for another processor, with qemu-user
fo test                    # tests this processor and all others that qemu-user runs here
```

`bootstrap.sh` downloads [fortseed](https://github.com/lazy-fortran/fortseed) at the commit in `fpm.toml` and builds C1, C2, C3, and the last two again with themselves. The test also builds C2 and C3 with the usual C compiler. These have to write the same
bytes, so a hidden error in one of the two ways would show. `tests/`
holds programs, in `tests/c1/` those for C1, whose output comes from the usual compiler (`NAME.expected`), and programs that must be rejected or stopped. The tests are written in Fortran and run with [fo](https://github.com/lazy-fortran/fo) or fpm.

The [plan](docs/plan.md) has the next release and `cc`, a complete C compiler of our own.

Rules that all languages share: [fortseed](https://github.com/lazy-fortran/fortseed#rules-for-all-of-them).

Licensed under [MIT](LICENSE-MIT) or the [GPL](LICENSE-GPL-3) from version 3 on, the licence of GCC, as you like (`MIT OR GPL-3.0-or-later`). MIT applies unless you choose the other one.

## Origin

Everything here was written for this project, by Christopher Albert with the help of AI programs. No code was copied or translated from another compiler. [Origin, prior art and licences](https://github.com/lazy-fortran/fortseed/blob/main/docs/origin.md) names the projects that built compilers from a few bytes before, above all [stage0](https://github.com/oriansj/stage0-posix), [GNU Mes](https://www.gnu.org/software/mes/) and [live-bootstrap](https://github.com/fosslinux/live-bootstrap), and the ideas that come from them. The order of the versions of GCC follows live-bootstrap. The programs that are downloaded keep their licences, also in what is built from them: GCC, binutils and the other programs of GNU (GPL or LGPL), BusyBox (GPL 2 only), TinyCC (LGPL), musl and Lua (MIT), CPython (PSF).
Programs that you translate with GCC are yours: the licence of its library has an exception for them. Whoever passes on the built programs has to follow their licences, for GCC and BusyBox also with their sources.

## No warranty, no liability

This applies whichever licence you choose, and in addition to its own terms:

- Everything here is provided free of charge and as it is, without warranty of any kind, whether express or implied. That includes fitness for a purpose, freedom from errors, security and the rights of others.
- As far as the law permits, the authors and contributors are not liable for any damage, direct or indirect, that arises from this software, from its use, from programs made with it, or from the fact that it
  cannot be used. That includes lost data, lost profit, interrupted work, damaged devices and gaps in security.
- Nobody is obliged to give support, corrections or updates.
- You use it at your own risk and check yourself whether it suits your purpose. It is not made for uses where an error could endanger people, property or the environment.
