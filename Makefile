# Fetches fortseed at a fixed commit and uses its rules. Until C1 exists, any C compiler builds C2 first.
#   make -j4 test                 ARCH=riscv64 or ARCH=aarch64 for another processor, with qemu-user
FORTSEED_COMMIT := a898eb7fabbc8325330391a6ff8b192e96d638fa
FORTSEED ?= build/fortseed
STAGE := c2
SOURCES := c2.c
SUFFIX := c
include $(FORTSEED)/stage.mk

build/fortseed/stage.mk:
	@mkdir -p build/fortseed
	git -C build/fortseed init -q
	git -C build/fortseed fetch -q --depth 1 https://github.com/lazy-fortran/fortseed $(FORTSEED_COMMIT)
	git -C build/fortseed -c advice.detachedHead=false checkout -q FETCH_HEAD

build/host: c2.c host.c
	@mkdir -p build
	$(CC) -O2 -w -o $@ $^
