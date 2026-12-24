#!/usr/bin/env bash
# dev.sh check FILE.cpp...      syntax check with the real flags (no lock, a few seconds). Do this before every build.
# dev.sh build                  serialised app build (one ninja at a time); on success saves a known-good copy
# dev.sh feat ID [EXE]          run tests/e2e/f/ID.txt (or ID_a, ID_b.. one after another, same data folder) + optional f/ID.check.py; result PASS/FAIL
export PATH=/c/msys64/ucrt64/bin:$PATH
T="$(cd "$(dirname "$0")/../.." && pwd)"; W="$(cygpath -m "$T")"; PY="$(cygpath -u "$LOCALAPPDATA")/Programs/Python/Python312/python"
case "$1" in build|feat) [ -f $T/build_logs/NOTICE.txt ] && cat $T/build_logs/NOTICE.txt;; esac
case "$1" in
check) shift; nice -n 10 $PY -I - "$W" "$@" <<'P'
import json,sys,subprocess,os,re
w=sys.argv[1]; db=json.load(open(w+'/build_logs/compdb.json')); bad=0
for f in sys.argv[2:]:
    f=os.path.abspath(f).replace('\\','/').lower(); hit=[e for e in db if os.path.abspath(os.path.join(e['directory'],e['file'])).replace('\\','/').lower()==f and '.obj' in e.get('output','')]
    if not hit: print('no compile command for',f); bad=1; continue
    e=hit[0]; c=re.sub(r' -o \S+','',e['command']); c=re.sub(r' -M[MDFTQ]*( \S+(\.d|\.obj))?','',c); c=re.sub(r' -c ',' -fsyntax-only ',c)
    r=subprocess.run(c,cwd=e['directory'],capture_output=True,text=True,shell=False); er=[l for l in r.stderr.splitlines() if 'error' in l]
    print(('OK ' if r.returncode==0 else 'ERRORS ')+f); print('\n'.join(er[:15])); bad|=r.returncode!=0
sys.exit(bad)
P
;;
build) L=$T/build_logs/.buildlock2; got=; busy(){ tasklist //FI "IMAGENAME eq ninja.exe" //NH 2>/dev/null | grep -qi ninja.exe; }
 for i in $(seq 110); do if mkdir $L 2>/dev/null; then echo $$ > $L/owner; got=1; break; fi
  if [ -n "$(find $L -maxdepth 0 -mmin +2 2>/dev/null)" ] && ! busy; then rm -f $L/owner; rmdir $L 2>/dev/null; fi; sleep 1; done
 [ -n "$got" ] || { echo "another build is running (normal, it may already include your saved files): run dev.sh build again"; exit 3; }
 trap '[ "$(cat $L/owner 2>/dev/null)" = $$ ] && { rm -f $L/owner; rmdir $L 2>/dev/null; }' EXIT
 for i in $(seq 100); do busy || break; sleep 1; done; busy && { echo "a previous build is still finishing: run dev.sh build again"; exit 3; }
 G=$T/build_logs/app_build_$$.log; nice -n 10 ninja -C $T/build-app -j3 Duolume > $G 2>&1; r=$?; grep -E "error:|undefined ref|ld returned" $G | cut -c1-260 | sort -u | head -20; echo "build exit $r ($G)"
 if [ $r = 0 ] && ! grep -q "no work to do" $G; then cp $T/build-app/bin/Duolume.exe $T/build_logs/good/Duolume.exe && rm -rf $T/build_logs/good/tree.new && mkdir $T/build_logs/good/tree.new && cp -r $T/duolume/{src,qml,profiles,shaders,CMakeLists.txt} $T/build_logs/good/tree.new/ && rm -rf $T/build_logs/good/tree && mv $T/build_logs/good/tree.new $T/build_logs/good/tree; fi; exit $r;;
gpu) # graphics driver errors since the last start of the PC: any of them stops all further app tests until a person has looked
 [ -f $T/build_logs/GPU_STOP ] && { cat $T/build_logs/GPU_STOP; exit 9; }
 N=$(powershell -NoProfile -Command "\$b=(Get-CimInstance Win32_OperatingSystem).LastBootUpTime; @(Get-WinEvent -FilterHashtable @{LogName='System';ProviderName='nvlddmkm','Display';StartTime=\$b} -EA SilentlyContinue | ?{\$_.Level -le 3}).Count" | tr -d '\r')
 [ "$N" = 0 ] && [ "$2" = quick ] && exit 0
 if [ "$N" = 0 ]; then # rest while the graphics card is hot or memory is short (at most 4 minutes, then refuse)
  for i in $(seq 24); do H=$(nvidia-smi --query-gpu=temperature.gpu --format=csv,noheader 2>/dev/null | tr -dc 0-9); M=$(awk '/MemFree/{print int($2/1024)}' /proc/meminfo); [ "${H:-0}" -lt 76 ] && [ "${M:-9999}" -gt 2500 ] && exit 0; sleep 10; done
  echo "PC busy (graphics card ${H} C, ${M} MB memory free): not started, try again later"; exit 8; fi; echo "GPU STOP $(date): $N graphics driver messages since the PC started. Do not start the app again; report this." | tee $T/build_logs/GPU_STOP; exit 9;;
feat) ID=$2; X=$3; O=${FEATOUT:-$T/build_logs/feat}/$ID; F=$T/duolume/tests/e2e/f
 S=; while [ -z "$S" ]; do for k in ${SLOTS:-1}; do mkdir $T/build_logs/slots/$k 2>/dev/null && S=$k && break; [ -n "$(find $T/build_logs/slots/$k -maxdepth 0 -mmin +4 2>/dev/null)" ] && rmdir $T/build_logs/slots/$k 2>/dev/null; done; [ -z "$S" ] && sleep 1; done; trap "rmdir $T/build_logs/slots/$S 2>/dev/null" EXIT; bash "$0" gpu || exit $?
 if [ -z "$X" ]; then P=$T/build_logs/devpkg/Duolume; E=$T/build_logs/good/Duolume.exe; [ -s $E ] || E=$T/build-app/bin/Duolume.exe; X=$P/d_$(stat -c %Y $E).exe; if [ ! -f $X ]; then cp $E $X.$$ && touch $X.$$ && mv $X.$$ $X || exit 1; find $P -maxdepth 1 -name "d_*.exe" -mmin +6 -delete 2>/dev/null; fi; cp -r $T/duolume/profiles/. $P/profiles/; cp $T/duolume/shaders/fx/user/*.glsl $P/shaders/ 2>/dev/null; export Q="DUOLUME_QML_DIR=$W/duolume/qml"; fi
 case "$O" in */$ID) rm -rf "$O";; esac; mkdir -p "$O/data"; OM=$(cygpath -m "$O"); SR=$(cygpath -u "$SYSTEMROOT"); bad=0; n=0
 for s in $(ls $F/$ID.txt $F/${ID}_[a-z].txt 2>/dev/null); do n=1; b=$(basename $s .txt); sed "s|@ROOT@|$W|g; s|OUT|$OM|g; s|ROM|$W/build_logs/wwstate/ww.nds|g; s|STATE|$W/build_logs/wwstate|g; s|HOMEBREW|$W/build_logs/homebrew|g; s|FIXDIR|$W/build_logs/fix|g; $([ "$ID" = E17 ] && echo "/^# window real/d")" $s > $O/$b.script
  z=$(sed -n 's/^# size //p' $s | head -1); l=$(sed -n 's/^# limit //p' $s | head -1); a=$(sed -n 's/^# audio //p' $s | head -1); FR=; grep -q "^# fullrate" $s && FR="DUOLUME_FULLRATE=1"; A="SDL_AUDIODRIVER=dummy"; [ "$a" = real ] && A="DUO_REAL=1"
  nice -n 10 /usr/bin/timeout -k 5 ${l:-60} env -i DUOLUME_HIDE=1 ${FR:+$FR} SYSTEMROOT="$SYSTEMROOT" TEMP="$TEMP" TMP="$TEMP" USERPROFILE="$USERPROFILE" APPDATA="$APPDATA" LOCALAPPDATA="$LOCALAPPDATA" "$A" ${Q:+"$Q"} PATH="$SR/System32:$SR" "$X" --test --data "$OM/data" --script "$OM/$b.script" --script-log "$OM/$b.log" --size ${z:-1280x800} >/dev/null 2>$O/$b.err; e=$?
  echo "$b exit=$e $(grep -o 'DONE.*' $O/$b.log 2>/dev/null || echo NO-DONE)"; grep FAIL $O/$b.log | cut -c1-220; grep -E "\[(warn|error)\]" $O/$b.err | sort -u | head -5 | cut -c1-200; { [ $e = 0 ] && grep -q "DONE pass" $O/$b.log; } || bad=1; done
 if [ -f $F/$ID.check.py ]; then n=1; $PY -I $F/$ID.check.py "$OM" "$(cygpath -m "$(dirname "$X")")" || bad=1; fi
 [ $n = 0 ] && { echo "$ID NO-SCRIPT"; exit 2; }; [ $bad = 0 ] && echo "$ID PASS" || echo "$ID FAIL"; bash "$0" gpu quick || exit 9; exit $bad;;
esac
