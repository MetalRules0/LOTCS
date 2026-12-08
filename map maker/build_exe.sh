#!/usr/bin/env bash
# Rebuild the standalone map maker executables.
#
# Linux:
#   python3 -m pip install pyinstaller   (once)
#   ./"map maker/build_exe.sh"
#
# Windows exe (built with a Windows Python inside Wine):
#   WINEPYTHON='C:\Python312\python.exe' ./"map maker/build_exe.sh"
#
# The Python script is the source; both executables are PyInstaller one-file
# builds with editor.html embedded. Maps stay in the repo's maps/ folder when
# the program is run from map maker/, otherwise next to the executable.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
EDITOR="$HERE/editor.html"
SOURCE="$HERE/map_maker.py"
WORK="${TMPDIR:-/tmp}/lotcs-map-maker-build"

echo "== Linux executable =="
python3 -m PyInstaller --noconfirm --onefile --name lotcs-map-maker \
    --distpath "$HERE" --workpath "$WORK/linux" --specpath "$WORK" \
    --add-data "$EDITOR:." "$SOURCE"

if [ -n "${WINEPYTHON:-}" ]; then
    echo "== Windows executable =="
    mkdir -p "$WORK/win"
    WIN_HERE="$(winepath -w "$HERE")"
    WIN_WORK="$(winepath -w "$WORK/win")"
    WIN_EDITOR="$(winepath -w "$EDITOR")"
    WIN_SOURCE="$(winepath -w "$SOURCE")"
    WINEDEBUG=-all wine "$WINEPYTHON" -m PyInstaller --noconfirm --onefile \
        --name 'LOTCS Map Maker' \
        --distpath "$WIN_HERE" --workpath "$WIN_WORK" --specpath "$WIN_WORK" \
        --add-data "$WIN_EDITOR;." "$WIN_SOURCE"
else
    echo
    echo "Skipped the Windows .exe (set WINEPYTHON to a Windows python.exe in Wine)."
fi
