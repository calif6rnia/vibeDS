#!/usr/bin/env bash
# Builds the portable folder <output dir>/Duolume (it makes no zip).  usage: tools/package.sh <build dir> <output dir>
set -euo pipefail
export PATH=/c/msys64/ucrt64/bin:$PATH
SRC="$(cd "$(dirname "$0")/.." && pwd)"; B="$(cd "$1" && pwd)"; O="$2"; A="$O/Duolume"
case "$A" in */Duolume) ;; *) echo bad output; exit 1;; esac
mkdir -p "$A"; cp "$B/bin/Duolume.exe" "$A/"; strip "$A/Duolume.exe" || true
if [ ! -f "$A/qt.conf" ] || [ -n "${FULL:-}" ]; then   # the slow dependency scan runs once per output folder
/c/msys64/ucrt64/bin/windeployqt6.exe --release --no-translations --no-system-d3d-compiler --no-system-dxc-compiler --no-opengl-sw --compiler-runtime --qmldir "$SRC/qml" "$A/Duolume.exe" > "$O/windeployqt.log" 2>&1 || { tail -20 "$O/windeployqt.log"; exit 1; }
printf '[Paths]\nPrefix = .\nPlugins = .\nQmlImports = qml\n' > "$A/qt.conf"
# transitive non-Qt DLLs from the UCRT64 prefix
for pass in 1 2 3 4; do n=0
  while read -r d; do [ -f "$A/$d" ] && continue; [ -f "/c/msys64/ucrt64/bin/$d" ] || continue; cp "/c/msys64/ucrt64/bin/$d" "$A/"; n=$((n+1)); done < <(find "$A" \( -name '*.dll' -o -name '*.exe' \) -not -path '*/tools/*' -print0 | xargs -0 -P8 -n20 objdump -p 2>/dev/null | sed -n 's/^\s*DLL Name: //p' | sort -u)
  [ $n = 0 ] && break; done; fi
[ -f /c/msys64/ucrt64/bin/SDL3.dll ] && cp -n /c/msys64/ucrt64/bin/SDL3.dll "$A/" || true   # loaded dynamically by sdl2-compat
rm -f "$A/dxcompiler.dll" "$A/dxil.dll"   # Direct3D 12 only; Duolume draws with OpenGL
mkdir -p "$A/tools" "$A/profiles" "$A/shaders" "$A/licenses"
FF="${DUOLUME_FFMPEG:-$(ls /c/Users/*/AppData/Local/Programs/Python/Python312/Lib/site-packages/imageio_ffmpeg/binaries/ffmpeg-win64-*.exe 2>/dev/null | head -1)}"
[ -f "$A/tools/ffmpeg.exe" ] || { [ -f "$FF" ] || { echo "no ffmpeg.exe found: set DUOLUME_FFMPEG to one with libx264 and aac"; exit 1; }; cp "$FF" "$A/tools/ffmpeg.exe"; }
cp -r "$SRC/profiles/." "$A/profiles/"; cp "$SRC"/shaders/fx/user/*.glsl "$A/shaders/" 2>/dev/null; [ -d "$SRC/shaders/user" ] && cp -r "$SRC/shaders/user/." "$A/shaders/" || true; [ -d "$SRC/shaders/fx/user" ] && cp -r "$SRC/shaders/fx/user/." "$A/shaders/" || true
cp "${MELONDS_DIR:-$SRC/../melonDS-master}/LICENSE" "$A/LICENSE.txt"; bash "$SRC/tools/licenses.sh" "$A"   # stops when a shipped DLL has no licence text
[ -f "$SRC/docs/README_USER.txt" ] && cp "$SRC/docs/README_USER.txt" "$A/README.txt" || true
echo "Delete this file to store settings in %APPDATA%/Duolume instead." > "$A/portable.txt"
[ -n "${FULL:-}" ] && echo "missing DLLs:" && find "$A" \( -name '*.dll' -o -name '*.exe' \) -not -path '*/tools/*' -print0 | xargs -0 -P8 -n20 objdump -p 2>/dev/null | sed -n 's/^\s*DLL Name: //p' | sort -u | while read -r d; do [ -f "$A/$d" ] || [ -f "/c/Windows/System32/$d" ] || find "$A" -name "$d" | grep -q . || case "$d" in api-ms-*|ext-ms-*) ;; *) echo "  $d";; esac; done
du -sh "$A" || true
