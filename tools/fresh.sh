#!/usr/bin/env bash
# fresh.sh NAME DATA SCRIPT [extra] : run a script against the package copied to a fresh folder outside the tree, clean environment
T="$(cd "$(dirname "$0")/../.." && pwd)"; W="$(cygpath -m "$T")"; N=$1; F="$TEMP/duolume fresh/Duolume"; D=$T/build_logs/e2e/$N; mkdir -p $D; O=${OUTD:-$W/build_logs/e2e/$N}
sed "s|OUT|$O|g; s|ROM|$W/build_logs/wwstate/ww.nds|g; s|STATE|$W/build_logs/wwstate|g; s|HOMEBREW|$W/build_logs/homebrew|g" $3 > $D/script.txt
SR=$(cygpath -u "$SYSTEMROOT")
/usr/bin/timeout ${LIMIT:-55} env -i SYSTEMROOT="$SYSTEMROOT" TEMP="$TEMP" TMP="$TEMP" USERPROFILE="$USERPROFILE" APPDATA="$APPDATA" LOCALAPPDATA="$LOCALAPPDATA" SDL_AUDIODRIVER=dummy PATH="$SR/System32:$SR" "$F/Duolume.exe" --test $2 --script "$W/build_logs/e2e/$N/script.txt" --script-log "$W/build_logs/e2e/$N/log.txt" --size ${SIZE:-1280x800} >/dev/null 2>$D/err.txt; echo "exit $?"; cut -c1-260 $D/log.txt | tail -${TAIL:-30}
