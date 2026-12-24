#!/usr/bin/env bash
# Assembles ../release from the packaged folder, sources, evidence and reports. usage: release.sh <package dir containing vibeDS/>
set -eu; T="$(cd "$(dirname "$0")/../.." && pwd)"; P="$1"; R=$T/release; mkdir -p $R/{source,screenshots,comparisons,replay,reports,brand}
export PATH=/c/msys64/ucrt64/bin:$PATH
rm -rf "$R/vibeDS"; cp -r "$P/vibeDS" "$R/vibeDS"; rm -rf "$R/vibeDS/user" "$R/vibeDS/as.exe"
(cd $R && rm -f vibeDS-win64.zip && bsdtar -a -cf vibeDS-win64.zip vibeDS) &
rm -rf $R/source/vibeDS $R/source/melonDS-master; cp -r $T/vibeDS $R/source/vibeDS; cp -r $T/melonDS-master $R/source/melonDS-master
cp $T/vibeDS/assets/brand/* $R/brand/; wait
echo "$(du -sh $R/vibeDS | cut -f1) package, $(du -sh $R/vibeDS-win64.zip | cut -f1) zip"
