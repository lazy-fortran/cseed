# From C3 to GCC 4.0.4, on x86-64. C3 translates GCC and binutils 2.17, these translate the C library musl 1.2.5 and themselves, and the result
# does so once more, to the same bytes. linuxseed has the lists of steps and the program that runs them, under the GPL
LINUXSEED_COMMIT := 4611e884055f563ed8aa5e5ac66042a89c6388a6
LINUXSEED ?= $(if $(wildcard linuxseed/steps.sh),linuxseed,build/linuxseed-$(LINUXSEED_COMMIT))
G := build/gcc
W := $G/work
SOURCES_OF_GCC := gcc-4.0.4.tar.bz2 binutils-2.17.tar.bz2 musl-1.2.5.tar.gz
FROM_GNU = https://ftpmirror.gnu.org/$(firstword $(subst -, ,$(@F)))

build/linuxseed-$(LINUXSEED_COMMIT)/steps.sh:
	@mkdir -p $(@D)
	git -C $(@D) init -q
	git -C $(@D) fetch -q --depth 1 https://github.com/lazy-fortran/linuxseed $(LINUXSEED_COMMIT)
	git -C $(@D) -c advice.detachedHead=false checkout -q FETCH_HEAD

$G/gcc-4.0.4.tar.bz2: FROM = $(FROM_GNU)/gcc-4.0.4
$G/binutils-2.17.tar.bz2: FROM = $(FROM_GNU)
$G/musl-1.2.5.tar.gz: FROM = https://musl.libc.org/releases
$(SOURCES_OF_GCC:%=$G/%):
	@mkdir -p $(@D)
	curl -fsSL --retry 5 --retry-all-errors -o $@.new $(FROM)/$(@F)
	grep ' $(@F)$$' gcc/sha256 | sed 's|  .*|  $@.new|' | sha256sum -c -
	mv $@.new $@

# The folder in which the steps run: programs of the chain in bin, the first C library, the sources and what linuxseed adds to them
$W/ready: $(SOURCES_OF_GCC:%=$G/%) $(LINUXSEED)/steps.sh $(B)/c3 $(B)/numbers.a2 $(FORTRT)/c/start.c
	rm -rf $W && mkdir -p $W/bin $W/new $W/lib $W/lists
	for one in $(SOURCES_OF_GCC); do tar -xf $G/$$one -C $W --exclude='*/testsuite' --exclude='*/doc' --exclude='*/po' || exit 1; done
	mv $W/musl-1.2.5 $W/musl
	cp -r $(FORTRT)/c $W/library
	cp $(S)/starter $(S)/a2 $W/bin
	cp $(B)/c3 $W/bin/c_to_a2
	cat c3/start.a2 $(RUNTIME) $(B)/numbers.a2 > $W/bin/program_start.a2
	for one in gcc-4.0.4:gcc-4.0.4 binutils-2.17:binutils-2.17 musl-1.2.5:musl; do \
		cp -r $(LINUXSEED)/$${one%:*}/. $W/$${one#*:} && mkdir $W/lists/$${one#*:} || exit 1; \
		for list in steps driver libgcc; do [ ! -f $W/$${one#*:}/$$list ] || mv $W/$${one#*:}/$$list $W/lists/$${one#*:}; done; done
	sed -i 's|^set library .*|& library/time.c|' $W/lists/*/steps
	{ sed -n '/^share/p; /^do gcc/,/driver$$/p' $(LINUXSEED)/steps; } > $W/lists/all
	touch $@
$W/made: $W/ready
	cd $W && sh $(abspath $(LINUXSEED))/steps.sh lists/all
	touch $@

# The compiler with its library in one folder
$G/bin/gcc: $W/made gcc/gcc.sh
	mkdir -p $G/bin $G/lib $G/programs $G/include
	cp $(addprefix $W/new/,gcc cc1 as ld ar) $G/programs
	chmod +x $G/programs/*
	cp $W/lib/* $G/lib
	cp -r $W/musl/include/. $(addprefix $W/musl/,arch/generic/bits arch/x86_64/bits generated/bits) $W/gcc-4.0.4/gcc/ginclude/. $G/include
	cp gcc/gcc.sh $@
	chmod +x $@
.PHONY: gcc
gcc: $G/bin/gcc
	cd $G && grep '  [pl][a-z]*/' $(abspath gcc/sha256) | sha256sum -c -
	$G/bin/gcc -O2 -o $G/hello gcc/hello.c
	$G/hello | cmp - gcc/hello.expected
	@echo "GCC 4.0.4, grown from the seed, translates itself to the same bytes. It is $G/bin/gcc"

# One file with the sources of this repository, of fortseed and of the C library of fortrt, and the lists of linuxseed. Texts only
RELEASE := 1.1.3
.PHONY: archive
archive: $(FORTSEED)/stage.mk $(FORTRT)/c/start.c $(LINUXSEED)/steps.sh
	tar --format=ustar --mode='u=rwX,go=rX' --exclude=.git --exclude=.github --exclude=.gitignore --exclude=$(FORTSEED)/build --sort=name \
		--owner=0 --group=0 --numeric-owner --mtime='2026-12-28 00:00Z' \
		--transform='s,^$(FORTSEED),fortseed,;s,^$(FORTRT),fortrt,;s,^$(LINUXSEED),linuxseed,;s,^,cseed-$(RELEASE)/,' \
		-cf - $$(git ls-files) $(FORTSEED) $(addprefix $(FORTRT)/,c LICENSE) \
		$(addprefix $(LINUXSEED)/,README.md LICENSE steps steps.sh gcc-4.0.4 binutils-2.17 musl-1.2.5 busybox-1.36.1 linux/init linux/build.sh linux/sources.sha256) | gzip -n9 > build/cseed-$(RELEASE).tar.gz
	cd build && sha256sum cseed-$(RELEASE).tar.gz | tee cseed-$(RELEASE).tar.gz.sha256
