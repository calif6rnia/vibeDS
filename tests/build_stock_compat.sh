#!/bin/bash
# Builds the reference tool against UNMODIFIED melonDS and the same tool against Duolume's core, runs both and compares. No window, no OpenGL. Run from skidDS/ in Git Bash or MSYS2.
# usage: duolume/tests/build_stock_compat.sh <app build dir, for example build-app> <rom copy> [work dir]
set -e
export PATH=/c/msys64/ucrt64/bin:$PATH
B=$1; ROM=$2; O=${3:-build_logs/compat}; mkdir -p $O; bad=0
[ -f build-stock/src/libcore.a ] || { nice -n 19 cmake -S melonDS-master -B build-stock -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF -DENABLE_GDBSTUB=OFF -DENABLE_LTO_RELEASE=OFF; nice -n 19 ninja -C build-stock -j2 core; }
[ -f $B/libduo_core.a ] || { echo "no $B/libduo_core.a: build the app first"; exit 2; }
Q="$(pkg-config --cflags --libs Qt6Core sdl2) -lole32 -lws2_32"
D="-std=c++20 -O2 -DJIT_ENABLED -DARCHITECTURE_x86_64=1 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Iduolume/src -ImelonDS-master/src"
S=$O/stock_ref.exe; P=$O/duo_ref.exe
nice -n 19 g++ -DSTOCK $D duolume/tests/test_compat.cpp duolume/src/core/Platform.cpp build-stock/src/libcore.a $(find build-stock -name '*.a' ! -name libcore.a) $Q -o $S
C=$(find $B -name libcore.a | head -1); X=$(find $B -name '*.a' ! -name 'libduo_*' ! -name libcore.a)
nice -n 19 g++ $D duolume/tests/test_compat.cpp -Wl,--start-group $B/libduo_core.a $B/libduo_shared.a $C $X -Wl,--end-group $(pkg-config --cflags --libs Qt6Gui Qt6Core sdl2) -lz -lole32 -lws2_32 -lwinmm -o $P
same() { if diff $1 $2 && cmp $3 $4; then echo "PASS $5"; else echo "FAIL $5"; bad=1; fi; }
run() { nice -n 19 "$@"; }
run $S $ROM 1800 $O/stock.ml1 > $O/stock.txt; run $P $ROM 1800 $O/duo.ml1 > $O/duo.txt; tail -2 $O/duo.txt
same $O/stock.txt $O/duo.txt $O/stock.ml1 $O/duo.ml1 "boot + 1800 frames: pictures and state identical"
run $S $ROM 600 $O/x.bin $O/duo.ml1.duo > $O/a.txt; run $P $ROM 600 $O/y.bin $O/duo.ml1.duo > $O/b.txt
same $O/a.txt $O/b.txt $O/x.bin $O/y.bin "Duolume state loads in stock melonDS, 600 frames identical"
run $S $ROM 600 $O/x.bin $O/stock.ml1 > $O/a.txt; run $P $ROM 600 $O/y.bin $O/stock.ml1 > $O/b.txt
same $O/a.txt $O/b.txt $O/x.bin $O/y.bin "stock melonDS state loads in Duolume, 600 frames identical"
exit $bad
