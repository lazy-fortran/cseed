#!/bin/sh
# C1, C2 and C3 from the seed, into build/ARCH, without another compiler. It needs a shell with the usual tools, and git unless the sources of
# the dependencies are here.
#   sh bootstrap.sh            for this processor
#   sh bootstrap.sh riscv64    or aarch64, x86_64: for another one, with qemu-user
#   sh bootstrap.sh gcc        on Linux with x86-64: GCC 4.0.4 for C, build/gcc/bin/gcc
#   sh bootstrap.sh c++        GCC 16.2 for C and C++, build/c++/bin/gcc and g++. JOBS=8 limits the number of programs at the same time
#   sh bootstrap.sh lua        and python: the usual ones, by this GCC
#   sh bootstrap.sh shell      a shell with nothing but programs from the seed
#   sh bootstrap.sh c2         only C1 and C2
#   sh bootstrap.sh archive    the archive of a release, build/cseed-VERSION.tar.gz
set -eu
cd "$(dirname "$0")"
# fortseed stands in a folder here, as in the archive of a release, where FORTSEED says, or is fetched at the commit in fpm.toml
fortseed=${FORTSEED:-fortseed}
if [ ! -d "$fortseed" ]; then
  fortseed=build/dependencies/fortseed
  revision=$(sed -n 's/^fortseed = .*rev = "\([0-9a-f]*\)".*/\1/p' fpm.toml)
  if [ "$(git -C $fortseed rev-parse HEAD 2> /dev/null)" != "$revision" ]; then
    git init -q $fortseed
    git -C $fortseed fetch -q --depth 1 https://github.com/lazy-fortran/fortseed "$revision"
    git -C $fortseed -c advice.detachedHead=false checkout -qf FETCH_HEAD
  fi
fi
. "$fortseed/language.sh"
scripts="bootstrap.sh gcc/by_c3.sh gcc/cxx.sh gcc/more.sh"
[ $# -gt 0 ] || set -- c3

# By C2 or C3, with the runtime of C3
c_program() {                                        # RESULT COMPILER SOURCES
  result=$1 compiler=$2
  shift 2
  cat "$@" | $run "$compiler" > "${result%.new}.a2"
  assemble "$result" "${result%.new}.a2" "$fortseed/runtime.a2" c3/runtime.a2
}
numbers() { cat "$3" "$4" | $run "$2" > "$1"; }

c3() {
  fortrt=$(place_of fortrt)
  sources="c3/text.c c3/numbers.c c3/preprocessor.c c3/types.c c3/output.c c3/expressions.c c3/declarations.c c3/statements.c c3/main.c"
  behind=c3/runtime.a2
  build c3-by-c2 c_program $b/c2 $sources
  build c3 c_program $b/c3-by-c2 $sources
  behind=
  # Real numbers, for the runtime of all programs but C3, which has these functions itself
  build numbers.a2 numbers $b/c3 c3/runtime.c c3/numbers.c
}

# One file with the sources of this repository, of fortseed and of the C library of fortrt, and the lists of linuxseed. Texts only
archive() {
  fortrt=$(place_of fortrt) linuxseed=$(place_of linuxseed)
  version=$(sed -n 's/^version = "\(.*\)"/\1/p' fpm.toml)
  tar --format=ustar --mode='u=rwX,go=rX' --exclude=.git --exclude=.github --exclude=.gitignore --exclude="$fortseed/build" --sort=name \
    --owner=0 --group=0 --numeric-owner --mtime='2026-12-28 00:00Z' \
    --transform="s,^$fortseed,fortseed,;s,^$fortrt,fortrt,;s,^$linuxseed,linuxseed,;s,^,cseed-$version/," \
    -cf - $(git ls-files) "$fortseed" "$fortrt/c" "$fortrt/LICENSE" \
    $(for one in README.md LICENSE steps steps.sh gcc-4.0.4 binutils-2.17 musl-1.2.5 busybox-1.36.1 linux/init linux/build.sh linux/sources.sha256; do
      echo "$linuxseed/$one"; done) | gzip -n9 > "build/cseed-$version.tar.gz"
  (cd build && sha256sum "cseed-$version.tar.gz" | tee "cseed-$version.tar.gz.sha256")
}

build_stage c1 c2 c2.c
for target in "$@"; do
  case $target in
    c2) ;;
    c3 | archive) $target ;;
    gcc | c++ | lua | python | shell)
      [ "$arch $(uname -sm)" = "x86_64 Linux x86_64" ] || { echo "$target is for Linux on x86-64" >&2; exit 1; }
      c3
      . gcc/by_c3.sh
      [ "$target" = gcc ] || . gcc/cxx.sh
      case $target in lua | python | shell) . gcc/more.sh; "$target" ;; esac ;;
    *) echo "unknown: $target, see the first lines of bootstrap.sh" >&2; exit 1 ;;
  esac
done
