#!/usr/bin/env bash
# final.sh PACKAGE_EXE OUTROOT GROUP... ; a GROUP is "name:script1,script2" - its scripts share one data folder. Groups run in parallel. Clean environment.
T="$(cd "$(dirname "$0")/../../.." && pwd)"; W="$(cygpath -m "$T")"; X="$1"; O="$2"; shift 2; SR=$(cygpath -u "$SYSTEMROOT"); mkdir -p "$O"; OM=$(cygpath -m "$O")
one(){ g=${1%%:*}; IFS=, read -ra S <<< "${1#*:}"; D="$O/$g"; rm -rf "$D"; mkdir -p "$D/data"; for s in "${S[@]}"; do
 sed "s|@ROOT@|$W|g; s|OUT|$OM/$g|g; s|ROM|$W/build_logs/wwstate/ww.nds|g; s|STATE|$W/build_logs/wwstate|g; s|HOMEBREW|$W/build_logs/homebrew|g; s|HBDIR|$W/build_logs/homebrew|g; s|FIXDIR|$W/build_logs/fix|g" "$T/duolume/tests/e2e/$s.txt" > "$D/$s.script"
 nice -n 10 /usr/bin/timeout ${LIMIT:-80} env -i DUOLUME_HIDE=1 SYSTEMROOT="$SYSTEMROOT" TEMP="$TEMP" TMP="$TEMP" USERPROFILE="$USERPROFILE" APPDATA="$APPDATA" LOCALAPPDATA="$LOCALAPPDATA" SDL_AUDIODRIVER=dummy PATH="$SR/System32:$SR" "$X" --test --data "$OM/$g/data" --script "$OM/$g/$s.script" --script-log "$OM/$g/$s.log" --size ${SIZE:-1280x800} >/dev/null 2>"$D/$s.err"; e=$?
 echo "$s exit=$e $(grep -o 'DONE.*' "$D/$s.log" || echo NO-DONE)"; grep FAIL "$D/$s.log" | cut -c1-200; done; }
for g in "$@"; do while [ $(jobs -rp | wc -l) -ge ${PAR:-3} ]; do sleep 0.5; done; one "$g" & done; wait
