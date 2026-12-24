#!/usr/bin/env bash
# build + package into build_logs/pkg, mark READY
T="$(cd "$(dirname "$0")/../.." && pwd)"; cd $T; rm -f build_logs/pkg/READY
bash duolume/tools/dev.sh build || exit 1
mkdir -p build_logs/pkg; [ -d build_logs/pkg/Duolume ] || cp -r build_logs/pkg0/Duolume build_logs/pkg/
rm -rf build_logs/pkg/Duolume/user; rm -f build_logs/pkg/Duolume/as.exe build_logs/pkg/Duolume/profiles/*.json
bash duolume/tools/package.sh build-app build_logs/pkg | tail -4; date > build_logs/pkg/READY
