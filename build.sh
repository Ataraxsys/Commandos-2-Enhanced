#!/bin/sh
# Builds comm2enhanced.dll and dinput.dll. Needs a 32-bit MinGW-w64 compiler (i686-w64-mingw32-gcc).
set -e
cd "$(dirname "$0")"
CC=${CC:-i686-w64-mingw32-gcc}
FLAGS="-O2 -fno-omit-frame-pointer -mno-sse -shared -static-libgcc -s -Wl,--no-insert-timestamp"
mkdir -p build
$CC $FLAGS -o build/comm2enhanced.dll src/comm2enhanced.c -ldxguid -luser32 -lgdi32 -lopengl32 -lwinmm
$CC $FLAGS -o build/dinput.dll src/dinput.c src/dinput.def -Wl,--enable-stdcall-fixup -luser32
ls -l build
