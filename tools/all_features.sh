#!/usr/bin/env bash
# all_features.sh PACKAGE_EXE [IDs...] : runs every tests/e2e/f script on the packaged exe, 6 at a time; summary in build_logs/featfinal/summary.txt
T="$(cd "$(dirname "$0")/../.." && pwd)"; X="$1"; shift; export FEATOUT=$T/build_logs/featfinal; mkdir -p $FEATOUT
IDS=("$@"); [ ${#IDS[@]} = 0 ] && IDS=($(ls $T/duolume/tests/e2e/f | sed -E 's/(_[a-z])?\.(txt|check\.py)$//' | sort -u))
printf '%s\n' "${IDS[@]}" | xargs -P ${PAR:-6} -I{} bash -c 'bash "$0/duolume/tools/dev.sh" feat {} "$1" > "$FEATOUT/{}.out" 2>&1' "$T" "$X"
for i in "${IDS[@]}"; do echo "$i $(tail -1 $FEATOUT/$i.out | grep -oE '(PASS|FAIL|NO-SCRIPT)$' || echo ERROR)"; done > $FEATOUT/last.txt; cat $FEATOUT/last.txt >> $FEATOUT/history.txt
grep -c PASS $FEATOUT/last.txt; grep -v PASS $FEATOUT/last.txt
