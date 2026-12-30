#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
mkdir -p sdk gen
python3 gen.py
export CXX=x86_64-w64-mingw32-clang++
for f in src/minhook/src/{hook,buffer,trampoline,hde/hde64}.c; do
 x86_64-w64-mingw32-clang -O2 -c "$f" -o "$(basename "$f" .c).obj"
done
x86_64-w64-mingw32-windres -Isrc temp.rc -O coff -o ver.obj
$CXX -O2 -std=c++20 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -fms-extensions -Isdk -Igen -c src/module.cpp -o module.o
$CXX -static -shared -o 'Fluid Smoke Dynamics.asi' module.o buffer.obj hde64.obj hook.obj trampoline.obj ver.obj -ldxguid -luser32 -lpsapi
$CXX -std=c++20 -O2 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Isdk -fms-extensions -static -s -shared menu/menu.cpp -o 'Fluid Smoke Dynamics Menu.asi' -ldinput8 -ldxguid -lgdiplus -lgdi32 -luser32 -lxinput9_1_0
