# Fetches fortseed at a fixed commit and uses its rules. Until C1 exists, any C compiler builds C2 first.
#   make -j4 test                 ARCH=riscv64 or ARCH=aarch64 for another processor, with qemu-user
FORTSEED_COMMIT := 26e8f61a768097996fe94612adc010698dc2f32d
FORTSEED ?= build/fortseed-$(FORTSEED_COMMIT)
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
