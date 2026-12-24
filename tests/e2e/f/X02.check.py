# Every DLL of the package must have the licence text of its MSYS2 package (made fresh by tools/licenses.sh), NOTICES must name each, the README must name each package CMake needs, and the notices sheet must show text.
import sys, os, re, subprocess, pathlib, glob, shutil
out,pkg=sys.argv[1:3]; root=pathlib.Path(__file__).resolve().parents[4]; duo=root/'duolume'; bad=0
def ck(ok,t):
    global bad; bad|=not ok; print('PASS' if ok else 'FAIL',t)
bash=os.environ.get('BASH_EXE') or 'C:/Program Files/Git/bin/bash.exe'; L=pathlib.Path(out)/'licenses'; shutil.rmtree(L,ignore_errors=True)
r=subprocess.run([bash,str(duo/'tools/licenses.sh'),pkg,str(L)],capture_output=True,text=True); ck(r.returncode==0,'tools/licenses.sh '+(r.stdout+r.stderr).strip()[-300:])
dlls=[os.path.basename(f) for f in glob.glob(pkg+'/*.dll')]; ms='C:/msys64/ucrt64/bin/'; own=[d for d in dlls if os.path.exists(ms+d)]
ck(sorted(set(dlls)-set(own))in([],['dxcompiler.dll']),f'{len(own)} of {len(dlls)} DLLs come from MSYS2, others: {sorted(set(dlls)-set(own))}')
q=subprocess.run(['C:/msys64/usr/bin/pacman.exe','-Qoq']+['/ucrt64/bin/'+d for d in own],capture_output=True,text=True).stdout.split(); names=sorted({p.replace('mingw-w64-ucrt-x86_64-','') for p in q})
empty=[n for n in names if not any(f.stat().st_size>200 for f in (L/n).glob('**/*') if f.is_file())]; ck(len(names)>20 and not empty,f'{len(names)} packages, without licence text: {empty}')
notes=(duo/'third_party/NOTICES.md').read_text(encoding='utf-8').lower(); alias={'gettext-runtime':'gettext runtime','glib2':'glib','qt6-base':'qt 6','qt6-declarative':'qt 6','qt6-svg':'qt 6','sdl3':'sdl 3','libwinpthread':'winpthreads'}
gone=[n for n in names if alias.get(n,n) not in notes]; ck(not gone,f'NOTICES.md names every shipped package, missing: {gone}')
have={f.name for f in (L/'melonDS').iterdir()}; ck(len(have)>=8,f'licences inside melonDS: {sorted(have)}')
cm=(duo/'CMakeLists.txt').read_text(); rd=(duo/'README.md').read_text(encoding='utf-8'); need={'Svg':'qt6-svg','ShaderTools':'qt6-shadertools','Quick':'qt6-declarative','SDL2':'sdl2-compat','ZLIB':'zlib','LibArchive':'libarchive'}
ck(all(v in rd for k,v in need.items() if re.search(r'find_package\([^)]*\b'+k,cm)),'README build step 1 names the packages that CMake looks for')
pk=(duo/'tools/package.sh').read_text(encoding='utf-8'); ck('tools/licenses.sh' in pk and 'melonDS-master' in rd and 'gcc-libs' not in pk,'package.sh uses licenses.sh')
sys.exit(int(bad))
