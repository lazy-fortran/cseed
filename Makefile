# Fetches fortseed at a fixed commit and uses its rules. C2 is built from the seed. Another C compiler builds it for comparison only.
#   make -j4 test                 ARCH=riscv64 or ARCH=aarch64 for another processor, with qemu-user
FORTSEED_COMMIT := 87eb15e18eb1d1776961c16da395f44a25553b8d
# The archive of a release contains it already, as it does fortrt and linuxseed
FORTSEED ?= $(if $(wildcard fortseed/stage.mk),fortseed,build/fortseed-$(FORTSEED_COMMIT))
FIRST := c1
STAGE := c2
SOURCES := c2.c
SUFFIX := c
include $(FORTSEED)/stage.mk

build/fortseed-$(FORTSEED_COMMIT)/stage.mk:
	@mkdir -p $(@D)
	git -C $(@D) init -q
	git -C $(@D) fetch -q --depth 1 https://github.com/lazy-fortran/fortseed $(FORTSEED_COMMIT)
	git -C $(@D) -c advice.detachedHead=false checkout -q FETCH_HEAD

build/host: c2.c host.c
	@mkdir -p build
	$(CC) -O2 -w -o $@ $^

include c3.mk tinycc.mk gcc.mk gxx.mk more.mk
