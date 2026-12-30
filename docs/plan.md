# Plan

The next version of linuxseed already has `library/time.c` in its lists. The line in `gcc/by_c3.sh` that adds it goes when the commit of linuxseed in `fpm.toml` is raised.

## `cc`, a complete C compiler

Aim: all of C23 with preprocessor and library, written in C in this repository. Today C3 knows C90 and what GCC 4.0.4 and TinyCC use of C99 and GNU C.

1. C3 grows by files until it knows C23: compound literals, complex numbers, `_Generic`, `_BitInt`, `constexpr`, `typeof`, `auto`, attributes, atomic access, threads, `long double` with its real precision.
2. The extensions of GNU C that large programs use: statements as expressions, labels as values, assembly.
3. Output of the [intermediate language of ffc](https://github.com/lazy-fortran/ffc/blob/main/docs/ir.md) for the [common optimiser](https://github.com/lazy-fortran/fortseed/blob/main/docs/plan.md#common-optimiser). A2 stays as the simple output, so that `cc` can be built without it.
4. Programs for Linux and FortOS without a linker of others, and a list `steps` for FortOS.
5. Tests: public test programs for C, downloaded with a hash, and large programs such as Lua and CPython.

What `cc` needs from the intermediate language goes into an issue in ffc: `volatile`, atomic access, bit-fields, variable arguments, computed jumps, `setjmp`.
