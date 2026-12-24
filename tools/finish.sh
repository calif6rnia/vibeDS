#!/usr/bin/env bash
# build + package into build_logs/pkg, mark READY
T="$(cd "$(dirname "$0")/../.." && pwd)"; cd $T; rm -f build_logs/pkg/READY
bash vibeDS/tools/dev.sh build || exit 1
mkdir -p build_logs/pkg; [ -d build_logs/pkg/vibeDS ] || cp -r build_logs/pkg0/vibeDS build_logs/pkg/
rm -rf build_logs/pkg/vibeDS/user; rm -f build_logs/pkg/vibeDS/as.exe build_logs/pkg/vibeDS/profiles/*.json
bash vibeDS/tools/package.sh build-app build_logs/pkg | tail -4; date > build_logs/pkg/READY
