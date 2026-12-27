# C3 is built by C2 and translates itself. Then it translates TinyCC, which translates itself too.
# The C library is that of fortrt. It is fetched at a fixed commit, TinyCC with its SHA-256
FORTRT_COMMIT := d7f7c1e8c27cb29996352b7e31c7be925a86b6e1
FORTRT ?= build/fortrt-$(FORTRT_COMMIT)
C3 := $(patsubst %,c3/%.c,text numbers preprocessor types output expressions declarations statements main)
RUNTIME = $(FORTSEED)/runtime.a2 c3/runtime.a2
LIBRARY := $(patsubst %,library/%.c,start files memory sort text numbers math time)
ASSEMBLE = cat $@.a2 $(RUNTIME) | $(RUN) $(S)/a2 > $@.new && mv $@.new $@

build/fortrt-$(FORTRT_COMMIT)/c/start.c:
	@mkdir -p build/fortrt-$(FORTRT_COMMIT)
	git -C build/fortrt-$(FORTRT_COMMIT) init -q
	git -C build/fortrt-$(FORTRT_COMMIT) fetch -q --depth 1 https://github.com/lazy-fortran/fortrt $(FORTRT_COMMIT)
	git -C build/fortrt-$(FORTRT_COMMIT) -c advice.detachedHead=false checkout -q FETCH_HEAD

$(B)/c3-by-c2: $(C3) $(B)/c2 c3/runtime.a2
	cat $(C3) | $(RUN) $(B)/c2 > $@.a2
	$(ASSEMBLE)
$(B)/c3: $(B)/c3-by-c2
	cat $(C3) | $(RUN) $< > $@.a2
	$(ASSEMBLE)
build/host-c3: $(C3) host.c
	cat $(C3) > build/c3.c
	$(CC) -O2 -w -fwrapv -o $@ build/c3.c host.c
$(B)/same-c3: $(B)/c3 build/host-c3
	cat $(C3) | $(RUN) $< | cmp - $<.a2
	cat $(C3) | build/host-c3 | cmp - $<.a2
	@touch $@

# An archive for the program $@: its commands stand in the first file, the others in a folder with links
# $(1) = name of the first file, $(2) = its content, $(3) = other files
define pack =
@rm -rf $@.files && mkdir -p $@.files
@ln -s $(abspath $(3)) $(abspath c3) $@.files/
@ln -s $(abspath $(FORTRT)/c) $@.files/library
@printf '%s' '$(strip $(2))' > $@.files/$(1)
@cd $@.files && tar --format=ustar --owner=0 --group=0 --mtime=@0 -chf ../$(@F).tar $(1) `ls | grep -vx $(1)`
endef

T3 := $(B)/tests/c3
$(T3)/rejected_%.passed: tests/c3/rejected_%.c $(B)/c3
	@mkdir -p $(@D)
	$(RUN) $(B)/c3 < $< > /dev/null 2> $@.error; test $$? = 1
	@test -s $@.error
	@touch $@
$(T3)/stopped_%.passed: tests/c3/stopped_%.c $(B)/c3
	@mkdir -p $(@D)
	$(RUN) $(B)/c3 < $< > $@.a2
	$(ASSEMBLE)
	$(RUN) $@ < /dev/null 2> $@.error; test $$? = 2
	@test -s $@.error
	@touch $@
$(T3)/%.program: tests/c3/%.c $(B)/c3 $(FORTRT)/c/start.c
	$(call pack,commands,-I library/include $*.c c3/numbers.c $(LIBRARY),$<)
	$(RUN) $(B)/c3 < $@.tar > $@.a2
	$(ASSEMBLE)
$(T3)/%.passed: $(T3)/%.program tests/c3/%.expected
	(printf 'program' > $@.arguments; tar --format=ustar -cf $@.tar -C $(@D) $(@F).arguments; \
	 $(RUN) $< < $@.tar > $@.result; status=$$?; tar -xOf $@.result ./- 2> /dev/null || tar -xOf $@.result -- -; echo "status $$status") > $@.output
	cmp $@.output tests/c3/$*.expected
	@touch $@

C3_TESTS := $(wildcard tests/c3/*.c)
.PHONY: test-c3
test: test-c3
test-c3: $(C3_TESTS:tests/%.c=$(B)/tests/%.passed) $(B)/same-c3
	@echo "c3 translates itself to the same bytes and $(words $(C3_TESTS)) test programs correctly on $(ARCH)"
