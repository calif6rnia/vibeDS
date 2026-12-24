import sys,os
from PIL import Image,ImageDraw
o,w,c,*fs=sys.argv[1:]; w=int(w); c=int(c); ims=[]
for f in fs:
    i=Image.open(f).convert('RGB'); i=i.resize((w,i.height*w//i.width)); ImageDraw.Draw(i).text((4,4),os.path.basename(f),fill=(255,0,0)); ims.append(i)
h=max(i.height for i in ims); s=Image.new('RGB',(w*c,h*((len(ims)+c-1)//c)))
for k,i in enumerate(ims): s.paste(i,((k%c)*w,(k//c)*h))
s.save(o)
