# TinyCC 0.9.27, the source as published but for two repairs of programs without shared libraries:
# calls of functions in the same program need no table, and the headers are sorted after the last change
TINYCC_SHA256 := de23af78fca90ce32dff2dd45b3432b2334740bb9bb7b05bf60fdbfc396ceb9c
T := build/tinycc
T_NAMES := -DONE_SOURCE=1 -DTCC_TARGET_X86_64 -DCONFIG_TCC_STATIC -DCONFIG_TCCBOOT -DCONFIG_TCCDIR="/lib/tcc"
T_FOLDERS := -nostdinc -I lib/tcc/include -I library/include
$T.tar.bz2:
	@mkdir -p $(@D)
	curl -fsSL --retry 5 --retry-all-errors -o $@.new https://download.savannah.gnu.org/releases/tinycc/tcc-0.9.27.tar.bz2
	echo "$(TINYCC_SHA256)  $@.new" | sha256sum -c -
	mv $@.new $@
$T/tcc.c: $T.tar.bz2 $(FORTRT)/c/start.c
	@mkdir -p $T/lib/tcc
	tar -xjf $< -C $T --strip-components=1
	sed -i '/^int gotplt_entry_type/,/^}/{/case R_X86_64_PLT32:/d;s/case R_X86_64_PC32:/& case R_X86_64_PLT32:/}' $T/x86_64-link.c
	sed -i '/^\ttidy_section_headers(s1, sec_order);/d;s|^    /\* Create the ELF file with name .filename. \*/|    if (file_type != TCC_OUTPUT_OBJ) tidy_section_headers(s1, sec_order);|' $T/tccelf.c
	echo '#define TCC_VERSION "0.9.27"' > $T/config.h
	ln -sfn ../../include $T/lib/tcc/include
	ln -sfn $(abspath $(FORTRT)/c) $T/library
	ln -sfn $(abspath c3) $T/c3
	touch $@

# An archive of the first file $(1), which stands beside the target, and of others of TinyCC
t_archive = tar --format=ustar -chf $@.tar -C $(@D) $(1) -C $(abspath $T) `cd $T && ls *.c *.h *.def` lib library c3 $(2)

# TinyCC translated by C3
$(B)/tinycc/tcc: $T/tcc.c $(B)/numbers.a2 $(B)/c3
	@mkdir -p $(@D)
	printf '%s' '-I library/include -D__linux__ -D__x86_64__ $(T_NAMES) tcc.c -N -I library/include $(LIBRARY)' > $(@D)/commands
	$(call t_archive,commands)
	$(RUN) $(B)/c3 < $@.tar > $@.a2
	$(call assemble,$(B)/numbers.a2)
# translates itself to an object file,
T_OBJECT := tcc $(T_FOLDERS) $(T_NAMES) -c tcc.c -o tcc.o
$(B)/tinycc/tcc.o: $(B)/tinycc/tcc
	mkdir -p $(@D)/1 && printf '%s' '$(T_OBJECT)' > $(@D)/arguments
	$(call t_archive,arguments)
	$(RUN) $< < $@.tar > $@.out
	tar -xOf $@.out tcc.o > $@.new && mv $@.new $@
# links it with the library to a program for Linux on x86-64,
$(B)/tinycc/tcc2: $(B)/tinycc/tcc.o $(B)/tinycc/tcc
	mkdir -p $(@D)/2
	printf '%s' 'tcc -static -nostdlib $(T_FOLDERS) $(T_NAMES) -o tcc2 tcc.o c3/linux.c lib/libtcc1.c lib/va_list.c $(LIBRARY)' > $(@D)/2/arguments
	tar --format=ustar -chf $@.tar -C $(@D)/2 arguments -C .. tcc.o -C $(abspath $T) lib library c3
	$(RUN) $(B)/tinycc/tcc < $@.tar > $@.out
	tar -xOf $@.out tcc2 > $@.new && chmod +x $@.new && mv $@.new $@
# and this program writes the same object file. So does the TinyCC that another C compiler has built,
# which can be compared on x86-64 only: TinyCC copies the bytes of a long double, and ARM has another format
$(B)/same-tinycc: $(B)/tinycc/tcc.o $(B)/tinycc/tcc2
	$(if $(filter x86_64,$(HOST)),,qemu-x86_64) $(B)/tinycc/tcc2 < $<.tar > $@.out
	tar -xOf $@.out tcc.o | cmp - $<
ifeq ($(HOST),x86_64)
	$(CC) -O2 -w -o build/host-tcc -I $T $(subst ",\",$(T_NAMES)) $T/tcc.c -lm
	cd $T && $(abspath build/host-tcc) $(subst ",\",$(T_FOLDERS) $(T_NAMES)) -c tcc.c -o $(abspath $@.o)
	cmp $@.o $<
endif
	@touch $@
test: test-tinycc
.PHONY: test-tinycc
test-tinycc: $(B)/same-tinycc
	@echo "TinyCC, built by C3, translates itself to the same bytes on $(ARCH)"
