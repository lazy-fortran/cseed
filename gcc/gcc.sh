#!/bin/sh
# Calls GCC with its programs, headers and library in the folder above, wherever that is. Programs are linked statically
here=$(cd "$(dirname "$0")/.." && pwd)
exec "$here/programs/gcc" -static -B"$here/programs/" -B"$here/lib/" -L"$here/lib" -nostdinc -isystem "$here/include" "$@"
