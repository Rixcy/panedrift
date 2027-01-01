#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
export LC_ALL=C
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-0}

out=../../build/windows
mkdir -p "$out"
x86_64-w64-mingw32-windres -c 65001 -O coff -i app.rc -o "$out/app.res"
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 \
    -mwindows -municode -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 \
    -static -static-libgcc -static-libstdc++ -s -ffunction-sections -fdata-sections \
    -Wl,--gc-sections,--no-insert-timestamp,--dynamicbase,--high-entropy-va,--nxcompat \
    main.cpp ui.cpp paint.cpp editor.cpp settings.cpp snap.cpp overlay.cpp "$out/app.res" \
    -lcomctl32 -lgdiplus -ldwmapi -lshcore -lshlwapi -ladvapi32 -lshell32 -lgdi32 -luser32 \
    -o "$out/Panedrift.exe"
rm "$out/app.res"
makensis -V2 -WX installer.nsi
echo "Built $out/Panedrift.exe and $out/Panedrift-Setup.exe"
