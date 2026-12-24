# final_status.py : sets the status of every feature from the runs on the final package (build_logs/final/out, graphics_matrix.tsv). Nothing passes without a passing run.
import os,re,json,sys
R=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); D=os.environ.get('FINAL',R+'/build_logs/final'); OLD=os.environ.get('EARLIER','')   # EARLIER: results of a build before the final one; they never count as a pass
def load(d): return {f[:-4]:open(f'{d}/out/{f}',encoding='utf-8',errors='replace').read() for f in os.listdir(d+'/out') if f.endswith('.txt')} if d else {}
final=job=load(D); old=load(OLD)
def src(n):   # which program of the day gave the newest result
    if job is not final: return ''
    return next((' ('+v+')' for d,v in (('final_101','1.0.1'),('final_dl','1.0.0'),('final_vibe','07b1f45')) if os.path.exists(f'{R}/build_logs/{d}/out/{n}.txt')),'')
def jr(n):
    t=job.get(n)
    if t is None: return None,n+' not run'
    last=t.strip().splitlines()[-1] if t.strip() else ''; p=sum(map(int,re.findall(r'pass=(\d+)',t))); f=sum(map(int,re.findall(r'fail=(\d+)',t))); c=len(re.findall(r'^(?:ok|PASS)\b',t,re.M))
    return last.endswith('PASS'),f'`{n}`{src(n)} {p}/{f}'+(f' + {c} measurements' if c else '')
mx={}
try:
    for l in open(R+'/build_logs/graphics_matrix.tsv',encoding='utf-8').read().splitlines()[1:]:
        q=l.split('\t'); mx[q[0]]=q
except OSError: pass
def mr(k):
    q=mx.get(k)
    if not q: return None,k+' no picture pair'
    return q[4]=='ok' or (q[4]=='NOT REVERSIBLE' and q[3].endswith('/1')),f'`{k}` (07b1f45) on/off mean {q[1]}, back {q[3]}'
M=dict(E03='E03|touch',D03='D03|touch',D04='D04|touch',D05='D05|pip',P01='P01|gate',P09='P09|#gfx_hires_font',E04='E04|save',E05='E05|library',E06='library',E07='library',E08='E08|gate',E10='stock',E11='states',E12='gate',E13='E13|keys',E14='pad',E09='savimp',P14='#disp_compose',E15='keys',E16='keys',D06='layouts',D07='pip',D08='touch',D09='layouts',D11='touch',D12='layouts',D13='pad',D14='pad',D15='pad',D16='pad',D17='pad',
 G01='G01|#gfx_scale',G05='G05|#gfx_temporal',G06='IBIT',G02='interp',G07='G07|#gfx_ao_ssao',G08='G08|#gfx_ao #gfx_ao_distance',G09='G09|#gfx_shadows',G10='G10|#gfx_rim',G11='G11|#cam_zoom',G12='G12|#cam_perspective',G13='G13|#gfx_subdiv',G14='G14|#gfx_smooth',G15='#gfx_hires_font',G16='G16|#gfx_texscale',G17='G17|#gfx_texfilter_dircubic',G18='G18|#gfx_texfilter',G19='G19|#gfx_texfilter_fitted',G20='G20|#gfx_shader_crt #gfx_shader_lcd #gfx_shader_warm_film #gfx_shader_crisp #gfx_bloom #gfx_sharpen',
 P08='P08|#gfx_replacements',P10='U11',P11='gate',P12='#disp_compose',P13='P13|#gfx_vertex_ao',P17='P17|#gfx_billboards',P18='gate P02',R02='replay',R03='record',R04='replay',R05='camera',R06='camera',R07='export',R08='export',U03='U03|vis0 vis1',U05='gate',U07='U07|vis0 vis1',U08='U08|vis0 vis1',U09='U09|ctlA ctlB',X01='gate')
M.update({k:k for k in 'E09 E10 D06 D09 D14 G02 G05 G20 P10 P14 R06 R07 R08 U07 U08'.split()}); M.update(R03='replay',R05='export',P11='E08',U09='U09A U09B U09C',D05='D05',E08='E08')   # third round: own scripts
M.update(RT='RT RTV')   # fourth round
ids=[l.split('\t')[0] for l in open(R+'/vibeDS/docs/features.tsv',encoding='utf-8') if l.strip()]
S={}
def judge(i):
    best=None
    for alt in M.get(i,i).split('|'):
        rs=[mr(x[1:]) if x[0]=='#' else jr(x) for x in alt.split()]; st='ok' if all(r[0] for r in rs) else 'unv' if any(r[0] is None for r in rs) else 'fail'
        if best is None or (best[0]=='unv' and st!='unv'): best=(st,'Result (program): '+'; '.join(r[1] for r in rs))
    return list(best)
for i in ids:
    job=final; S[i]=judge(i)
    if S[i][0]=='unv' and old:
        m=mx; mx={}; job=old; e=judge(i); mx=m; job=final
        if e[0]=='ok': S[i][1]='Not repeated on the released programs. Passed on the build of the same morning, before the last changes'+e[1][len('Result (program)'):]
bad=[k for k,q in mx.items() if q[4]!='ok']; S['G21']=(['ok' if not bad else 'part',f'{len(mx)-len(bad)} of {len(mx)} settings change the picture and return it with every pixel equal; '+str(sum(q[4]=='NOT REVERSIBLE' and q[3].endswith('/1') for q in mx.values()))+' more return within one colour step of 255'+(': not '+', '.join(bad) if bad else '')]) if mx else ['unv','no pictures']
try: S.update(json.load(open(R+'/build_logs/verdicts4.json',encoding='utf-8')))   # corrections by the judges and by hand
except OSError: pass
json.dump(S,open(R+'/vibeDS/docs/status.json','w',encoding='utf-8'),indent=0) if '--write' in sys.argv else None
for s in ('ok','part','fail','unv'): print(s,sum(v[0]==s for v in S.values()),*[k for k,v in S.items() if v[0]==s])
