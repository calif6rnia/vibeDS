# graphics_matrix.py <skidDS dir>: off/on/back differences -> build_logs/graphics_matrix.tsv, labelled pairs -> build_logs/compare/
import sys,os,glob
from PIL import Image,ImageChops,ImageDraw,ImageFont,ImageStat
root=sys.argv[1]; out=root+'/build_logs/compare'; os.makedirs(out,exist_ok=True); font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',26); rows=[]; bad=0
def diff(a,b): 
    if a.size!=b.size: return 255.0,255
    d=ImageChops.difference(a,b); return sum(ImageStat.Stat(d).mean)/3,max(x[1] for x in d.getextrema())
for f in sorted(glob.glob((sys.argv[2] if len(sys.argv)>2 else root+'/build_logs/e2e')+'/gfx_*/*_off.png')):
    k=os.path.basename(f)[:-8]; p=[f.replace('_off.png',f'_{t}.png') for t in('off','on','back')]
    if not all(map(os.path.exists,p)): rows.append((k,'','','','missing shot')); bad+=1; continue
    a,b,c=(Image.open(x).convert('RGB') for x in p); m,mx=diff(a,b); r,rx=diff(a,c); v='ok' if mx>2 and rx==0 else ('NO EFFECT' if mx<=2 else 'NOT REVERSIBLE'); bad+=v!='ok'; rows.append((k,f'{m:.4f}',str(mx),f'{r:.4f}/{rx}',v))
    s=Image.new('RGB',(1928,590),(20,22,30)); 
    for i,(im,t) in enumerate(((a,'off'),(b,'on'))): im=im.copy(); im.thumbnail((960,540)); s.paste(im,(i*968,50)); ImageDraw.Draw(s).text((i*968+12,8),f'{k}: {t}',font=font,fill=(240,240,240))
    s.save(f'{out}/{k}.png')
with open(root+'/build_logs/graphics_matrix.tsv','w') as o:
    o.write('setting\tmean_off_on\tmax_off_on\tmean/max_off_back\tresult\n'); [o.write('\t'.join(r)+'\n') for r in rows]
print(open(root+'/build_logs/graphics_matrix.tsv').read()); print(len(rows),'settings,',bad,'bad')
