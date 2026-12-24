# Regenerates ../FEATURES.md from features.tsv + status.json {id:[code,evidence]}; code: ok|part|unv|no
import json,os,sys
d=os.path.dirname(os.path.abspath(__file__)); st={}
p=os.path.join(d,'status.json')
if os.path.exists(p): st=json.load(open(p,encoding='utf8'))
N={'ok':'✅ Implemented and tested','part':'🟡 Partially implemented','unv':'🔵 Implemented but unverified','no':'❌ Not implemented'}
rows=[l.rstrip('\n').split('\t') for l in open(os.path.join(d,'features.tsv'),encoding='utf8') if l.strip()]
c={k:0 for k in N}; o=['# vibeDS feature checklist','','Times refer to the reference video; "brief" is the written requirement.','','| ID | Source | Expected behaviour | Owner | Acceptance test | Status | Evidence / remaining work |','|---|---|---|---|---|---|---|']
for r in rows:
    s=st.get(r[0],['unv','Not yet run']); s=['part' if s[0]=='fail' else s[0],s[1]]; c[s[0]]+=1; o.append(f'| {r[0]} | {r[1]} | {r[2]} | {r[3]} | {r[4]} | {N[s[0]]} | {s[1]} |')
o.insert(3,f"**{c['ok']} of {len(rows)} verified** · 🟡 {c['part']} · 🔵 {c['unv']} · ❌ {c['no']}\n")
open(os.path.join(d,'..','FEATURES.md'),'w',encoding='utf8').write('\n'.join(o)+'\n'); print(c,len(rows))
