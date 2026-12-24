#!/bin/bash
# Builds the reference tool against UNMODIFIED melonDS and compares it with Duolume's core. Run from skidDS/ in Git Bash or MSYS2.
# usage: duolume/tests/build_stock_compat.sh <build dir containing bin/test_compat.exe> <rom copy>
set -e
export PATH=/c/msys64/ucrt64/bin:$PATH
[ -f build-stock/src/libcore.a ] || { cmake -S melonDS-master -B build-stock -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF -DENABLE_GDBSTUB=OFF -DENABLE_LTO_RELEASE=OFF; ninja -C build-stock -j4 core; }
Q=$(pkg-config --cflags --libs Qt6Core sdl2)
D="-DSTOCK -DJIT_ENABLED -DARCHITECTURE_x86_64=1 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -Iduolume/src -ImelonDS-master/src"
g++ -std=c++20 -O2 $D duolume/tests/test_compat.cpp duolume/src/core/Platform.cpp build-stock/src/libcore.a $(find build-stock -name '*.a' ! -name libcore.a) $Q -lole32 -lws2_32 -o build-stock/stock_ref.exe
O=$1/compat; mkdir -p $O; P=$1/bin/test_compat.exe; S=build-stock/stock_ref.exe
$S $2 1800 $O/stock.ml1 | tee $O/stock.txt; $P $2 1800 $O/duo.ml1 | tee $O/duo.txt
diff $O/stock.txt $O/duo.txt && cmp $O/stock.ml1 $O/duo.ml1 && echo "PASS boot + 1800 frames: pictures and state identical"
$S $2 600 $O/x.bin $O/duo.ml1.duo > $O/a.txt; $P $2 600 $O/y.bin $O/duo.ml1.duo > $O/b.txt; cat $O/a.txt; diff $O/a.txt $O/b.txt && cmp $O/x.bin $O/y.bin && echo "PASS Duolume state loads in stock melonDS, 600 frames identical"
$S $2 600 $O/x.bin $O/stock.ml1 > $O/a.txt; $P $2 600 $O/y.bin $O/stock.ml1 > $O/b.txt; diff $O/a.txt $O/b.txt && cmp $O/x.bin $O/y.bin && echo "PASS stock melonDS state loads in Duolume, 600 frames identical"
