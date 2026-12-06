import csv,sys
base={'default':1.51,'max':1.07,'freeze':1.07,'tiny':7.54,'nodiff':1.4,'max192k':1.38,'max44k':1.21}
rows=list(csv.DictReader(open(sys.argv[1])))
nan=sum(int(r['resets']) for r in rows)
def grow(r): return r['context']!='freeze' and float(r['rms_late'])>2*float(r['rms_early'])+1e-6 and float(r['rms_late'])>0.3
loud=[r for r in rows if float(r['peak'])>3*base[r['context']]]
g1=[r for r in rows if grow(r) and float(r['LOOP'])<=1.0]
od=[r for r in rows if float(r['LOOP'])>1.0]
print(len(rows),'trials | NaN/Inf:',nan,'| peak >3x stock:',len(loud),f'({100*len(loud)/len(rows):.2f}%) | max peak',max(float(r['peak']) for r in rows))
print('unintended self-oscillation still running at the end (LOOP<=1):',len(g1))
print('LOOP>1 (overdrive) trials:',len(od),'self-oscillating:',sum(grow(r) for r in od),'max peak',max(float(r['peak']) for r in od))
for r in sorted(loud,key=lambda r:-float(r['peak']))[:6]: print('  ',r['trial'],r['context'],r['peak'],r['rms_early'],r['rms_late'],'LOOP',r['LOOP'])
