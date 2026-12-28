# Languages whose usual compilers or interpreters are written in C. GCC 16.2 and the programs that grew with it build them the usual way
WITH_OURS = env -i HOME=$(abspath build) PATH=$(abspath $X/bin):$(abspath $R/usr/bin)
MORE := lua-5.5.1.tar.gz Python-3.15.3.tar.xz

build/more/lua-5.5.1.tar.gz: FROM = https://www.lua.org/ftp
build/more/Python-3.15.3.tar.xz: FROM = https://www.python.org/ftp/python/3.15.3
$(MORE:%=build/more/%):
	@mkdir -p $(@D)
	curl -fsSL --retry 5 --retry-all-errors -o $@.new $(FROM)/$(@F)
	grep ' $(@F)$$' gcc/sha256 | sed 's|  .*|  $@.new|' | sha256sum -c -
	mv $@.new $@

build/lua/bin/lua: build/more/lua-5.5.1.tar.gz $X/bin/g++
	tar -xf $< -C build/more
	$(WITH_OURS) make -C build/more/lua-5.5.1 posix install INSTALL_TOP=$(abspath build/lua)

# Static like all programs here, thus with the modules of its archive, but without ctypes and modules that load libraries. There is no OpenSSL, so pip is left out
build/python/bin/python3: build/more/Python-3.15.3.tar.xz $X/bin/g++
	tar -xf $< -C build/more
	cd build/more/Python-3.15.3 && $(WITH_OURS) CONFIG_SHELL=$(abspath $R/usr/bin/bash) bash ./configure --prefix=$(abspath build/python) \
		--disable-shared --disable-test-modules --without-ensurepip MODULE_BUILDTYPE=static LDFLAGS=-static LINKFORSHARED=' '
	$(WITH_OURS) make -C build/more/Python-3.15.3 -j$(JOBS) install LDFLAGS='-static -Wl,-z,muldefs' > build/more/python.log 2>&1 || { tail -n 20 build/more/python.log; exit 1; }

.PHONY: lua python shell
shell: $X/bin/g++
	$(WITH_OURS) TERM=$(TERM) sh || true
lua: build/lua/bin/lua
	$< -e 'print(_VERSION .. ": " .. string.format("%.12f", 2 ^ 0.5))' | grep -x 'Lua 5.5: 1.414213562373'
python: build/python/bin/python3
	$< -c 'import hashlib, json, sys; print(sys.version, json.dumps({"seed": hashlib.sha256(b"").hexdigest()[:8]}))' | grep '3.15.3 .*GCC 16.2.0. {"seed": "e3b0c442"}'
