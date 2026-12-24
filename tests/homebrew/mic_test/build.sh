#!/usr/bin/env bash
# Builds mic_test.nds without make (devkitPro's own make start-up is very slow on some PCs) and copies it to build_logs/homebrew.
cd "$(dirname "$0")" && mkdir -p build && export PATH=/c/devkitPro/devkitARM/bin:/c/devkitPro/tools/bin:$PATH && P=C:/devkitPro
arm-none-eabi-gcc -Wall -O2 -march=armv5te -mtune=arm946e-s -D__NDS__ -DARM9 -I$P/libnds/include -I$P/calico/include -c source/main.c -o build/main.o &&
arm-none-eabi-gcc -specs=$P/calico/share/ds9.specs -march=armv5te -mtune=arm946e-s -L$P/calico/lib -L$P/libnds/lib build/main.o -lnds9 -lcalico_ds9 -o build/mic_test.elf &&
ndstool -c mic_test.nds -9 build/mic_test.elf -7 $P/calico/bin/ds7_maine.elf -b $P/calico/share/nds-icon.bmp "mic_test;Duolume;homebrew" && cp mic_test.nds ../../../../build_logs/homebrew/
