# From C3 to GCC 4.0.4, on x86-64. C3 translates GCC and binutils 2.17, these translate the C library musl 1.2.5 and themselves, and the result
# does so once more, to the same bytes. linuxseed has the lists of steps and the program that runs them, under the GPL. Read by bootstrap.sh
linuxseed=$(place_of linuxseed)
g=build/gcc
w=$g/work
here=$PWD
gnu=https://ftpmirror.gnu.org
hash_of() { cat gcc/sha256 "$linuxseed/linux/sources.sha256" | sed -n "s/  *$1\$//p" | head -n 1; }
fetch() { download "$1/${2##*/}" "$2" "$(hash_of "${2##*/}")"; }      # FOLDER URL

fetch $g $gnu/gcc/gcc-4.0.4/gcc-4.0.4.tar.bz2
fetch $g $gnu/binutils/binutils-2.17.tar.bz2
fetch $g https://musl.libc.org/releases/musl-1.2.5.tar.gz

# The folder in which the steps run: programs of the chain in bin, the first C library, the sources and what linuxseed adds to them
gcc_by_c3() {
  rm -rf $w
  mkdir -p $w/bin $w/new $w/lib $w/lists
  for one in gcc-4.0.4.tar.bz2 binutils-2.17.tar.bz2 musl-1.2.5.tar.gz; do
    tar -xf $g/$one -C $w --exclude='*/testsuite' --exclude='*/doc' --exclude='*/po'
  done
  mv $w/musl-1.2.5 $w/musl
  cp -r "$fortrt/c" $w/library
  cp "$seed/starter" "$seed/a2" $w/bin
  cp $b/c3 $w/bin/c_to_a2
  cat c3/start.a2 "$fortseed/runtime.a2" c3/runtime.a2 $b/numbers.a2 > $w/bin/program_start.a2
  for one in gcc-4.0.4:gcc-4.0.4 binutils-2.17:binutils-2.17 musl-1.2.5:musl; do
    to=${one#*:}
    cp -r "$linuxseed/${one%:*}/." $w/$to
    mkdir $w/lists/$to
    for list in steps driver libgcc; do [ ! -f $w/$to/$list ] || mv $w/$to/$list $w/lists/$to; done
  done
  sed -i 's|^set library .*|& library/time.c|' $w/lists/*/steps
  sed -n '/^share/p; /^do gcc/,/driver$/p' "$linuxseed/steps" > $w/lists/all
  (cd $w && sh "$(cd "$here" && realpath "$linuxseed")/steps.sh" lists/all)
  touch "$1"
}
# The compiler with its library in one folder
gcc_folder() {
  mkdir -p $g/bin $g/lib $g/programs $g/include
  for one in gcc cc1 as ld ar; do cp $w/new/$one $g/programs; done
  chmod +x $g/programs/*
  cp $w/lib/* $g/lib
  cp -r $w/musl/include/. $w/musl/arch/generic/bits $w/musl/arch/x86_64/bits $w/musl/generated/bits $w/gcc-4.0.4/gcc/ginclude/. $g/include
  cp gcc/gcc.sh $g/bin/gcc
  chmod +x $g/bin/gcc
  touch "$1"
}
behind="$b/a2 $b/numbers.a2 c3/start.a2 c3/runtime.a2 $(find "$fortrt/c" "$linuxseed/gcc-4.0.4" "$linuxseed/binutils-2.17" "$linuxseed/musl-1.2.5" \
  -type f | LC_ALL=C sort)"
build ../gcc/made gcc_by_c3 $b/c3 "$linuxseed/steps" "$linuxseed/steps.sh" gcc/sha256
behind=
build ../gcc/folder gcc_folder gcc/gcc.sh $g/made.state
(cd $g && grep '  [pl][a-z]*/' "$here/gcc/sha256" | sha256sum -c -)
$g/bin/gcc -O2 -o $g/hello gcc/hello.c
$g/hello | cmp - gcc/hello.expected
echo "GCC 4.0.4, grown from the seed, translates itself to the same bytes. It is $g/bin/gcc"
