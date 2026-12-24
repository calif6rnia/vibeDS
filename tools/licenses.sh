#!/usr/bin/env bash
# Copies the licence texts of everything in a release.  usage: tools/licenses.sh <folder with Duolume.exe and its DLLs> [output folder, default <folder>/licenses]
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"; A="$1"; L="${2:-$1/licenses}"; M="${MELONDS_DIR:-$SRC/../melonDS-master}"; U=/c/msys64/ucrt64
mkdir -p "$L/melonDS"; cp "$SRC"/third_party/*.md "$L/"
cp "$M/LICENSE" "$L/melonDS/LICENSE.txt"; cp "$M/freebios/drastic_bios_readme.txt" "$L/melonDS/"
for f in blip-buf/license.txt dolphin/license_dolphin.txt fatfs/LICENSE.txt teakra/LICENSE tiny-AES-c/unlicense.txt; do cp "$M/src/$f" "$L/melonDS/$(echo "$f" | sed 's|/|-|; s|LICENSE$|LICENSE.txt|')"; done
mkdir -p "$L/lz4" "$L/icu"; sed -n '1,/\*\//p' $U/include/lz4.h > "$L/lz4/LICENSE.txt"; cp $U/share/icu/*/LICENSE "$L/icu/LICENSE.txt"   # these two packages install no licence folder
mkdir -p "$L/melonDS"; sed -n '1,/\*\//p' "$M/src/xxhash/xxhash.h" > "$L/melonDS/xxhash-license.txt"
missing=
for p in $({ find "$A" -name '*.dll' -not -path '*/tools/*' | sed 's|.*/||'; echo SDL3.dll; } | sort -u | while read -r d; do [ -f "$U/bin/$d" ] && echo "/ucrt64/bin/$d"; done | MSYS2_ARG_CONV_EXCL="*" xargs /c/msys64/usr/bin/pacman -Qoq | sort -u) mingw-w64-ucrt-x86_64-qt6-declarative; do n=${p#mingw-w64-ucrt-x86_64-}
  if [ -d "$U/share/licenses/$n" ]; then mkdir -p "$L/$n"; cp -r "$U/share/licenses/$n/." "$L/$n/"; elif [ ! -s "$L/$n/LICENSE.txt" ]; then missing="$missing $n"; fi; done
[ -z "$missing" ] || { echo "no licence text for:$missing (add it to this script)"; exit 1; }
