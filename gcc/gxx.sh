#!/bin/sh
# Calls the gcc or g++ of the folder ../root with its own programs, headers and library, wherever that is. Programs are linked statically
root=$(cd "$(dirname "$0")/../root/usr" && pwd)
own=$root/lib/gcc/x86_64-linux-musl/16.2.0
case ${0##*/} in
*++) name=g++ more="-isystem $root/include/c++/16.2.0 -isystem $root/include/c++/16.2.0/x86_64-linux-musl" ;;
*) name=gcc more= ;;
esac
IFS=' '
exec "$root/bin/$name" -static -B"$root/bin/" -B"$root/lib/" -L"$root/lib64" -L"$root/lib" -nostdinc $more -isystem "$own/include" -isystem "$root/include" "$@"
