# From GCC 4.0.4 to GCC 16.2 with C++, on x86-64: 4.0.4 translates 4.7.4, whose C++ translates 10.5, and this 16.2.
# They need make, a shell and other programs, which are built first. All of it runs in a folder that holds nothing but what grew from the seed,
# entered with unshare, which needs no rights of root. The script of the build is linux/build.sh of linuxseed
X := build/c++
R := $X/root
GNU := make-4.4.1.tar.gz m4-1.4.19.tar.xz bash-5.2.21.tar.gz binutils-2.30.tar.xz bison-3.8.2.tar.xz gmp-6.1.0.tar.xz mpfr-3.1.4.tar.xz mpc-1.0.3.tar.gz
GCCS := gcc-4.7.4.tar.bz2 gcc-10.5.0.tar.xz gcc-16.2.0.tar.xz
SOURCES_OF_GXX := $(GNU) $(GCCS) flex-2.6.4.tar.gz busybox-1.36.1.tar.bz2
JOBS ?= $(shell nproc)

$(GNU:%=$X/sources/%): FROM = $(FROM_GNU)
$(GCCS:%=$X/sources/%): FROM = $(FROM_GNU)/$(basename $(basename $(@F)))
$X/sources/flex-2.6.4.tar.gz: FROM = https://github.com/westes/flex/releases/download/v2.6.4
$X/sources/busybox-1.36.1.tar.bz2: FROM = https://busybox.net/downloads
$(SOURCES_OF_GXX:%=$X/sources/%): $(LINUXSEED)/steps.sh
	@mkdir -p $(@D)
	curl -fsSL --retry 5 --retry-all-errors -o $@.new $(FROM)/$(@F)
	cat gcc/sha256 $(LINUXSEED)/linux/sources.sha256 | grep ' $(@F)$$' | sed 's|  .*|  $@.new|' | sha256sum -c -
	mv $@.new $@

# BusyBox: shell, tar, sed and the other small programs
$W/new/busybox: $W/made $X/sources/busybox-1.36.1.tar.bz2
	tar -xf $X/sources/busybox-1.36.1.tar.bz2 -C $W
	cp -r $(LINUXSEED)/busybox-1.36.1/. $W/busybox-1.36.1
	mkdir -p $W/lists/busybox-1.36.1 && mv $W/busybox-1.36.1/steps $W/lists/busybox-1.36.1
	{ sed -n '/^share/p; /^linux/p' $(LINUXSEED)/steps | sort -u; echo do busybox-1.36.1; } > $W/lists/small
	cd $W && sh $(abspath $(LINUXSEED))/steps.sh lists/small

FIRST_GCC := $R/usr/lib/gcc/x86_64-unknown-linux-gnu/4.0.4
$X/made: $W/new/busybox $G/bin/gcc $(SOURCES_OF_GXX:%=$X/sources/%)
	rm -rf $R && mkdir -p $(FIRST_GCC) $R/usr/bin $R/sources $R/dev $R/proc
	cp $G/programs/cc1 $G/lib/crtbegin*.o $G/lib/crtend.o $G/lib/libgcc.a $(FIRST_GCC)
	cp -r $W/gcc-4.0.4/gcc/ginclude $(FIRST_GCC)/include
	cp $(addprefix $G/programs/,gcc as ld ar) $W/new/busybox $R/usr/bin
	cp $G/lib/libc.a $G/lib/crt[1in].o $R/usr/lib
	cp -r $W/musl/include $R/usr
	cp -r $(addprefix $W/musl/,arch/generic/bits arch/x86_64/bits generated/bits) $R/usr/include
	cp $(LINUXSEED)/linux/init $(LINUXSEED)/linux/build.sh $R
	chmod +x $R/usr/bin/* $(FIRST_GCC)/cc1 $R/init $R/build.sh
	ln $(filter-out %/busybox-1.36.1.tar.bz2,$(SOURCES_OF_GXX:%=$X/sources/%)) $R/sources
	unshare --user --map-root-user --mount --pid --fork sh -c 'mount --rbind /dev $R/dev && mount -t proc proc $R/proc && \
		exec chroot $R /usr/bin/busybox env -i JOBS=$(JOBS) /init make m4 bash binutils flex bison gmp mpfr mpc gcc4 gcc10 gcc16' < /dev/null
	touch $@

$X/bin/g++: $X/made gcc/gxx.sh
	mkdir -p $(@D)
	cp gcc/gxx.sh $@
	cp gcc/gxx.sh $(@D)/gcc
	chmod +x $@ $(@D)/gcc
.PHONY: c++ may-enter
may-enter:
	@unshare --user --map-root-user --mount --pid --fork true || { echo "This system does not allow unshare for users. On Ubuntu this allows it until the next start:"; \
		echo "    sudo sysctl kernel.apparmor_restrict_unprivileged_userns=0"; exit 1; }
c++: may-enter $X/bin/g++
	cd $X && sha256sum --quiet -c $(abspath gcc/sha256-c++)
	$X/bin/g++ -std=c++23 -O2 -o $X/hello gcc/hello.cpp
	$X/hello | cmp - gcc/hello.cpp.expected
	@echo "GCC 16.2 with C++, grown from the seed. It is $X/bin/g++ and gcc"
