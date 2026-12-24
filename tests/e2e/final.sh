#!/usr/bin/env bash
# final.sh PACKAGE_EXE OUTROOT GROUP... ; a GROUP is "name:script1,script2" - its scripts share one data folder; a script with a line "# needs OTHER" gets OTHER run before it. Groups run in parallel. Clean environment.
T="$(cd "$(dirname "$0")/../../.." && pwd)"; W="$(cygpath -m "$T")"; X="$1"; O="$2"; shift 2; SR=$(cygpath -u "$SYSTEMROOT"); mkdir -p "$O"; OM=$(cygpath -m "$O")
one(){ g=${1%%:*}; IFS=, read -ra S <<< "${1#*:}"; for s in "${S[@]}"; do for d in $(sed -n 's/^# needs //p' "$T/vibeDS/tests/e2e/$s.txt"); do [[ " ${S[*]} " == *" $d "* ]] || S=("$d" "${S[@]}"); done; done; D="$O/$g"; rm -rf "$D"; mkdir -p "$D/data"; for s in "${S[@]}"; do
 sed "s|@ROOT@|$W|g; s|OUT|$OM/$g|g; s|ROM|$W/build_logs/wwstate/ww.nds|g; s|STATE|$W/build_logs/wwstate|g; s|HOMEBREW|$W/build_logs/homebrew|g; s|HBDIR|$W/build_logs/homebrew|g; s|FIXDIR|$W/build_logs/fix|g" "$T/vibeDS/tests/e2e/$s.txt" > "$D/$s.script"
 # One test app at a time, the same lock as dev.sh feat (a lock older than 4 minutes is a leftover), and only while dev.sh finds the graphics card and the memory fit for it.
 L=$T/build_logs/slots/1; H=; while [ -z "$H" ]; do mkdir $L 2>/dev/null && H=1; [ -z "$H" ] && [ -n "$(find $L -maxdepth 0 -mmin +4 2>/dev/null)" ] && H=0; [ -z "$H" ] && sleep 1 && continue
  bash $T/vibeDS/tools/dev.sh gpu >/dev/null; r=$?; [ $r = 0 ] && { [ $H = 1 ] && touch $L; break; }; [ $H = 1 ] && rmdir $L 2>/dev/null; H=; [ $r = 9 ] && { echo "$s NO-DONE GPU STOP"; return; }; sleep 5; done
 nice -n 10 /usr/bin/timeout ${LIMIT:-80} env -i VIBEDS_HIDE=1 SYSTEMROOT="$SYSTEMROOT" TEMP="$TEMP" TMP="$TEMP" USERPROFILE="$USERPROFILE" APPDATA="$APPDATA" LOCALAPPDATA="$LOCALAPPDATA" SDL_AUDIODRIVER=dummy PATH="$SR/System32:$SR" "$X" --test --data "$OM/$g/data" --script "$OM/$g/$s.script" --script-log "$OM/$g/$s.log" --size ${SIZE:-1280x800} >/dev/null 2>"$D/$s.err"; e=$?; [ $H = 1 ] && rmdir $L 2>/dev/null
 echo "$s exit=$e $(grep -o 'DONE.*' "$D/$s.log" || echo NO-DONE)"; grep FAIL "$D/$s.log" | cut -c1-200; done; }
for g in "$@"; do while [ $(jobs -rp | wc -l) -ge ${PAR:-3} ]; do sleep 0.5; done; one "$g" & done; wait
