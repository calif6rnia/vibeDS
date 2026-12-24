#!/usr/bin/env bash
# run_final.sh PACKAGE_EXE [JOBS...] : every acceptance script on the packaged app, PAR at a time (default 4), hidden and at low priority.
# A job is a feature ID (tests/e2e/f/ID*.txt) or main:NAME:script1,script2 (tests/e2e/*.txt, one data folder per group). Output: build_logs/final/. Finished jobs are skipped unless REDO=1.
T="$(cd "$(dirname "$0")/../.." && pwd)"; export T X="$1"; shift; export FEATOUT=$T/build_logs/final/f MAINOUT=$T/build_logs/final/m SLOTS="1 2 3 4 5 6 7 8" LIMIT=170; mkdir -p $FEATOUT $MAINOUT $T/build_logs/final/out
M="main:gfx_b:40_graphics_b main:gfx_c:40_graphics_c main:gfx_a:40_graphics_a main:gfx_d:40_graphics_d main:keys:13_keys_persist_a,13_keys_persist_b main:pad:12_pad main:export:33_export main:replay:31_replay main:camera:32_camera main:record:30_record main:gate:50_gate_a,50_gate_b main:layouts:10_layouts main:touch:11_touch main:library:14_library main:save:15_save_a,15_save_b main:states:20_states main:resume:21_resume main:pip:70_ui_pip main:ctlA:70_ui_ctlA main:ctlB:70_ui_ctlB main:btn:70_ui_btn main:vis0:70_ui_vis0 main:vis1:70_ui_vis1 main:interp:34_interp main:uipad:70_ui_pad"
J=("$@"); [ ${#J[@]} = 0 ] && J=($M $(ls $T/duolume/tests/e2e/f | sed -E 's/(_[a-z])?\.(txt|check\.py)$//' | sort -u))
job(){ j=$1; n=${j#main:}; n=${n%%:*}; o=$T/build_logs/final/out/$n.txt; [ -s $o ] && [ -z "$REDO" ] && exit 0
 if [[ $j == main:* ]]; then bash $T/duolume/tests/e2e/final.sh "$X" $MAINOUT ${j#main:} > $o.tmp 2>&1; grep -qE "exit=[1-9]|NO-DONE|FAIL" $o.tmp && echo "$n FAIL" >> $o.tmp || echo "$n PASS" >> $o.tmp; else bash $T/duolume/tools/dev.sh feat $n "$X" > $o.tmp 2>&1; fi; mv $o.tmp $o; echo "$(date +%H:%M:%S) $(tail -1 $o)"; }
export -f job; printf '%s\n' "${J[@]}" | xargs -P ${PAR:-4} -I{} bash -c 'job {}'
