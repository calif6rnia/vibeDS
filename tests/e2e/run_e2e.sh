#!/usr/bin/env bash
# Runs automation scripts against a (packaged) executable. SDL uses its dummy audio driver: nothing is played.
# usage: run_e2e.sh <Duolume.exe> <outdir> script...      Scripts named *_a / *_b share one data folder.
# Placeholders: OUT, ROM (own copy of the commercial game), HBDIR (homebrew folder), FIXDIR (generated import fixtures)
set -u; export SDL_AUDIODRIVER=dummy SDL_AUDIO_DRIVER=dummy
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../../.." && pwd -W); exe=$1; mkdir -p "$2"; out=$(cd "$2" && pwd -W); shift 2
rom=${ROM_FILE:-$root/Animal Crossing - Wild World (USA).nds}; hb=${HB_DIR:-$root/build_logs/homebrew}
work=$out/run_$(date +%H%M%S); mkdir -p "$work/fix"; rc=0
python - "$work/fix" "$hb" <<'P'
import sys, os, shutil, zipfile
f, hb = sys.argv[1:]
os.makedirs(f + '/games/a/b')
shutil.copy(hb + '/Toon_Shading.nds', f + '/games/a/b'); shutil.copy(hb + '/touch_look.nds', f + '/games')
d = bytearray(open(hb + '/Textured_Cube.nds', 'rb').read()); d[0x25] ^= 0x40
open(f + '/bad.nds', 'wb').write(d); open(f + '/games/a/broken.nds', 'wb').write(d); open(f + '/notes.txt', 'w').write('not a game')
with zipfile.ZipFile(f + '/pack.zip', 'w', zipfile.ZIP_DEFLATED) as z: z.write(hb + '/lesson08.nds', 'docs/lesson08.nds'); z.writestr('readme.txt', 'x')
P
for s in "$@"; do
  n=$(basename "$s" .txt); data=$work/data_${n%_[ab]}
  sed -e "s#FIXDIR#$work/fix#g; s#HBDIR#$hb#g; s#OUT/#$out/#g; s#ROM\"#$rom\"#g" "$s" > "$work/$n.txt"
  rm -f "$out/$n.log"   # never report the result of an earlier run
  start=$(date +%s); timeout 90 "$exe" --test --data "$data" --script "$work/$n.txt" --script-log "$out/$n.log" > "$work/$n.stderr" 2>&1; e=$?
  case $n in 15_save_*) python - "$data/saves" "${n##*_}" <<'P' || rc=1
import sys, glob, hashlib, struct
want = {'a': 1, 'b': 2}[sys.argv[2]]; f = glob.glob(sys.argv[1] + '/*.sav')
if not f: print('FAIL no .sav file was written'); sys.exit(1)
d = open(f[0], 'rb').read(); m, n, c = struct.unpack_from('<8sII', d, 0x100); ok = m == b'DUOSAVE\0' and c == n ^ 0xA5A55A5A and n == want
print('%s %s: %d bytes, sha1 %s, boot counter %d (expected %d)' % ('PASS' if ok else 'FAIL', f[0].replace('\\', '/').split('/')[-1], len(d), hashlib.sha1(d).hexdigest()[:12], n, want)); sys.exit(not ok)
P
  esac
  echo "$n exit=$e $(($(date +%s) - start))s $(grep -os 'DONE.*' "$out/$n.log" || echo 'NOT RUN TO THE END')"; [ $e = 0 ] || rc=1; grep -sE "FAIL|ERROR" "$out/$n.log"
done
exit $rc
