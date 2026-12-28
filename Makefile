# Fetches fortseed at a fixed commit and uses its rules. C2 is built from the seed. Another C compiler builds it for comparison only.
#   make -j4 test                 ARCH=riscv64 or ARCH=aarch64 for another processor, with qemu-user
FORTSEED_COMMIT := bda801289e04bc26ec42a81315dd6a8e7e0e1541
FORTSEED ?= build/fortseed-$(FORTSEED_COMMIT)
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

include c3.mk tinycc.mk
