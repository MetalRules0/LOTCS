#!/usr/bin/env bash
# Install: WINE, GCC, MinGW-GCC
# Install to default WINE prefix: MASM SDK
# And obviously, make sure this file is executable...

clear
rm -r bin 2>/dev/null
mkdir bin

pushd P3D
echo | WINEDEBUG=-all wine makedll.bat
i686-w64-mingw32-dlltool -d power3d.def -l power3d.a

popd
echo Building LOTCS...
i686-w64-mingw32-windres resources/icon.rc -O coff -o icon.o
# ... Do not generate unneccessary sections
Compiler=(-ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-ident -fomit-frame-pointer)
# ... Link to Windows 95, remove unused sections in linker
Linker=(-Wl,--subsystem,windows:4.0 -Wl,--gc-sections)

CC=i686-w64-mingw32-gcc
CFLAGS=(-std=c99 -march=i586 "${Compiler[@]}" -Wall -Wextra -Wpedantic)

# Every .c file in the project is built (the original script silently skipped
# vmath.c, matrix.c, triangle.c and polygon.c).
# The rasterizer inner loops get -O2: speed matters there, size everywhere else.
OBJS=()
for src in main camera player collide polygon vmath matrix texture render triangle texpack map; do
    opt=-Os
    [ "$src" = "triangle" ] && opt=-O2
    $CC "${CFLAGS[@]}" $opt -c $src.c -o $src.o || exit 1
    OBJS+=($src.o)
done

$CC "${OBJS[@]}" icon.o P3D/power3d.a "${Linker[@]}" -o bin/LOTCS.EXE || exit 1
rm -f "${OBJS[@]}"

# Texture packs: textures\Default\ plus any extra textures\<pack name>\ folders, loaded by LOTCS.EXE from next to it
cp -r textures bin/textures
# Maps: maps\*.lotcsmap, listed in the game's Maps menu
cp -r maps bin/maps

# Manage build artifacts 
rm P3D/power3d.a P3D/power3d.lib icon.o
mv P3D/power3d.dll bin/Power3D.dll

# Strip even more useless information from the binaries
i686-w64-mingw32-strip -s bin/LOTCS.EXE
i686-w64-mingw32-strip -s bin/Power3D.dll