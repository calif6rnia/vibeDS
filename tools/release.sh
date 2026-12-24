#!/usr/bin/env bash
# Assembles ../release from the packaged folder, sources, evidence and reports. usage: release.sh <package dir containing Duolume/>
set -eu; T="$(cd "$(dirname "$0")/../.." && pwd)"; P="$1"; R=$T/release; mkdir -p $R/{source,screenshots,comparisons,replay,reports,brand}
export PATH=/c/msys64/ucrt64/bin:$PATH
rm -rf "$R/Duolume"; cp -r "$P/Duolume" "$R/Duolume"; rm -rf "$R/Duolume/user" "$R/Duolume/as.exe"
(cd $R && rm -f Duolume-win64.zip && bsdtar -a -cf Duolume-win64.zip Duolume) &
rm -rf $R/source/duolume $R/source/melonDS-master; cp -r $T/duolume $R/source/duolume; cp -r $T/melonDS-master $R/source/melonDS-master
cp $T/duolume/assets/brand/* $R/brand/; wait
echo "$(du -sh $R/Duolume | cut -f1) package, $(du -sh $R/Duolume-win64.zip | cut -f1) zip"
