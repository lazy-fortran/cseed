# From GCC 4.0.4 to GCC 16.2 with C++, on x86-64: 4.0.4 translates 4.7.4, whose C++ translates 10.5, and this 16.2.
# They need make, a shell and other programs, which are built first. All of it runs in a folder that holds nothing but what grew from the seed,
# entered with unshare, which needs no rights of root. The script of the build is linux/build.sh of linuxseed. Read by bootstrap.sh
x=build/c++
r=$x/root
unshare --user --map-root-user --mount --pid --fork true || {
  echo "This system does not allow unshare for users. On Ubuntu this allows it until the next start:"
  echo "    sudo sysctl kernel.apparmor_restrict_unprivileged_userns=0"
  exit 1
}
for one in make/make-4.4.1.tar.gz m4/m4-1.4.19.tar.xz bash/bash-5.2.21.tar.gz binutils/binutils-2.30.tar.xz bison/bison-3.8.2.tar.xz \
  gmp/gmp-6.1.0.tar.xz mpfr/mpfr-3.1.4.tar.xz mpc/mpc-1.0.3.tar.gz \
  gcc/gcc-4.7.4/gcc-4.7.4.tar.bz2 gcc/gcc-10.5.0/gcc-10.5.0.tar.xz gcc/gcc-16.2.0/gcc-16.2.0.tar.xz; do
  fetch $x/sources $gnu/$one
done
fetch $x/sources https://github.com/westes/flex/releases/download/v2.6.4/flex-2.6.4.tar.gz
fetch $x/sources https://busybox.net/downloads/busybox-1.36.1.tar.bz2

# BusyBox: shell, tar, sed and the other small programs
small_programs() {
  rm -rf $w/busybox-1.36.1 $w/lists/busybox-1.36.1
  tar -xf $x/sources/busybox-1.36.1.tar.bz2 -C $w
  cp -r "$linuxseed/busybox-1.36.1/." $w/busybox-1.36.1
  mkdir -p $w/lists/busybox-1.36.1
  mv $w/busybox-1.36.1/steps $w/lists/busybox-1.36.1
  { sed -n '/^share/p; /^linux/p' "$linuxseed/steps" | sort -u; echo do busybox-1.36.1; } > $w/lists/small
  (cd $w && sh "$(cd "$here" && realpath "$linuxseed")/steps.sh" lists/small)
  touch "$1"
}
newer_gcc() {
  first=$r/usr/lib/gcc/x86_64-unknown-linux-gnu/4.0.4
  rm -rf $r
  mkdir -p $first $r/usr/bin $r/sources $r/dev $r/proc
  cp $g/programs/cc1 $g/lib/crtbegin*.o $g/lib/crtend.o $g/lib/libgcc.a $first
  cp -r $w/gcc-4.0.4/gcc/ginclude $first/include
  for one in gcc as ld ar; do cp $g/programs/$one $r/usr/bin; done
  cp $w/new/busybox $r/usr/bin
  cp $g/lib/libc.a $g/lib/crt[1in].o $r/usr/lib
  cp -r $w/musl/include $r/usr
  cp -r $w/musl/arch/generic/bits $w/musl/arch/x86_64/bits $w/musl/generated/bits $r/usr/include
  cp "$linuxseed/linux/init" "$linuxseed/linux/build.sh" $r
  chmod +x $r/usr/bin/* $first/cc1 $r/init $r/build.sh
  for one in $x/sources/*.tar.*; do case $one in */busybox*) ;; *) ln $one $r/sources ;; esac; done
  unshare --user --map-root-user --mount --pid --fork sh -c "mount --rbind /dev $r/dev && mount -t proc proc $r/proc && \
    exec chroot $r /usr/bin/busybox env -i JOBS=$jobs_limit /init make m4 bash binutils flex bison gmp mpfr mpc gcc4 gcc10 gcc16" < /dev/null
  touch "$1"
}
behind=$(find "$linuxseed/busybox-1.36.1" -type f | LC_ALL=C sort)
build ../c++/small small_programs $g/made.state "$linuxseed/steps"
behind=
build ../c++/made newer_gcc $x/small.state $g/folder.state "$linuxseed/linux/init" "$linuxseed/linux/build.sh" "$linuxseed/linux/sources.sha256" gcc/sha256
mkdir -p $x/bin
for one in g++ gcc; do cp gcc/gxx.sh $x/bin/$one; chmod +x $x/bin/$one; done
(cd $x && sha256sum --quiet -c "$here/gcc/sha256-c++")
$x/bin/g++ -std=c++23 -O2 -o $x/hello gcc/hello.cpp
$x/hello | cmp - gcc/hello.cpp.expected
echo "GCC 16.2 with C++, grown from the seed. It is $x/bin/g++ and gcc"
