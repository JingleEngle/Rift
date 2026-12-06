import csv,collections,sys
sys.path.insert(0,'.')
import gzip, os
f = 'sweep.csv' if os.path.exists('sweep.csv') else 'sweep.csv.gz'
rows=list(csv.DictReader(gzip.open(f,'rt') if f.endswith('.gz') else open(f)))
by=collections.defaultdict(list)
for r in rows: by[(r['bend'],r['context'])].append(r)
ctxs=['default','max','freeze','tiny','nodiff','max192k','max44k']
# stock defaults per bend label
defaults={}
import re
src=open('../src/dsp/RiftBends.hpp').read()
for m in re.finditer(r'\{"[^"]+",\s*"([^"]+)",\s*(\w+),\s*([-\d.]+)f,\s*([-\d.]+)f,\s*([-\d.]+)f',src):
    defaults[m.group(1)]=float(m.group(5))
# baseline per context = row nearest default for any bend, use median across bends of nearest-default peaks
base={}
for c in ctxs:
    vals=[]
    for b in defaults:
        L=by[(b,c)]
        if not L: continue
        near=min(L,key=lambda x:abs(float(x['value'])-defaults[b]))
        vals.append(float(near['peak']))
    vals.sort(); base[c]=vals[len(vals)//2]
print("baseline peaks", {c:round(v,2) for c,v in base.items()})
for b in defaults:
    bad=[];run=[]
    for c in ctxs:
        for x in by[(b,c)]:
            v=float(x['value']); pk=float(x['peak'])
            if int(x['resets'])>0 or pk>3*base[c]: bad.append((v,c,round(pk,1)))
            if c not in('freeze',) and float(x['rms_late'])>2*float(x['rms_early'])+1e-6: run.append((v,c))
    lo=min([v for v,_,_ in bad if v<defaults[b]],default=None); hi=max([v for v,_,_ in bad if v>defaults[b]],default=None)
    blo=max([v for v,_,_ in bad if v<defaults[b]],default=None); bhi=min([v for v,_,_ in bad if v>defaults[b]],default=None)
    rlo=max([v for v,_ in run if v<defaults[b]],default=None); rhi=min([v for v,_ in run if v>defaults[b]],default=None)
    print(f"{b:7s} blowup below<= {blo} above>= {bhi} ({len(bad)} cases {sorted(set(c for _,c,_ in bad))})  runaway below<= {rlo} above>= {rhi}")
