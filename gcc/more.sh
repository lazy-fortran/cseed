# Languages whose usual compilers or interpreters are written in C. GCC 16.2 and the programs that grew with it build them the usual way.
# Read by bootstrap.sh
with_ours() { env -i HOME="$here/build" PATH="$here/$x/bin:$here/$r/usr/bin" "$@"; }

shell() { with_ours TERM="${TERM:-dumb}" sh || true; }

lua() {
  fetch build/more https://www.lua.org/ftp/lua-5.5.1.tar.gz
  build ../lua/made usual_lua build/more/lua-5.5.1.tar.gz $x/made.state
  build/lua/bin/lua -e 'print(_VERSION .. ": " .. string.format("%.12f", 2 ^ 0.5))' | grep -x 'Lua 5.5: 1.414213562373'
}
usual_lua() {
  rm -rf build/more/lua-5.5.1
  tar -xf "$2" -C build/more
  with_ours make -C build/more/lua-5.5.1 posix install INSTALL_TOP="$here/build/lua"
  touch "$1"
}

python() {
  fetch build/more https://www.python.org/ftp/python/3.15.3/Python-3.15.3.tar.xz
  build ../python/made usual_python build/more/Python-3.15.3.tar.xz $x/made.state
  build/python/bin/python3 -c 'import hashlib, json, sys; print(sys.version, json.dumps({"seed": hashlib.sha256(b"").hexdigest()[:8]}))' |
    grep '3.15.3 .*GCC 16.2.0. {"seed": "e3b0c442"}'
}
# Static like all programs here, thus with the modules of its archive, but without ctypes and modules that load libraries. There is no OpenSSL,
# so pip is left out
usual_python() {
  rm -rf build/more/Python-3.15.3
  tar -xf "$2" -C build/more
  (cd build/more/Python-3.15.3 && with_ours CONFIG_SHELL="$here/$r/usr/bin/bash" bash ./configure --prefix="$here/build/python" \
    --disable-shared --disable-test-modules --without-ensurepip MODULE_BUILDTYPE=static LDFLAGS=-static LINKFORSHARED=' ')
  with_ours make -C build/more/Python-3.15.3 -j"$jobs_limit" install LDFLAGS='-static -Wl,-z,muldefs' > build/more/python.log 2>&1 ||
    { tail -n 20 build/more/python.log; exit 1; }
  touch "$1"
}
