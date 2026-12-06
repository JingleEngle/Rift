import numpy as np, ctypes, sys
from scipy.io import wavfile
import impact as I
lib=I.lib
SR=48000; N=SR*14
def lbl(l):
    for i in range(lib.tr_num_bends()):
        if lib.tr_label(i).decode()==l: return i
    raise KeyError(l)
# test phrase: plucked chord tones + a snare-ish noise hit, Rack levels (~5 V peaks)
rng=np.random.default_rng(2); x=np.zeros(N,np.float32); t=np.arange(int(0.9*SR))/SR
notes=[(0.0,110),(0.45,165),(0.9,220),(1.35,277),(1.8,330),(2.7,82.5),(3.6,247)]
for st,f0 in notes:
    s0=int(st*SR); tone=sum(np.sin(2*np.pi*f0*h*t)/h**1.2 for h in range(1,9))*np.exp(-t*5)
    x[s0:s0+len(t)]+=tone.astype(np.float32)*2.2
for st in (4.6,5.2):
    s0=int(st*SR); n=int(0.12*SR); x[s0:s0+n]+=rng.uniform(-1,1,n).astype(np.float32)*np.exp(-np.arange(n)/SR*40)*4
x=np.clip(x,-10,10)
#            size decay(+0.1 Plateau offset) diff speed depth shape hi lo tuned pre
K=[0.55, 0.75, 10, 0.15, 3.0, 0.5, 9, 10, 0, 0.01]
presets={
 "00_stock_plateau": {},
 "01_collapsed_global": {"GLOBAL":-2.6},
 "02_loop_overdrive_drone": {"LOOP":1.05, "TK G2":0.85},
 "03_twisted_cross_feed": {"TWIST":120.0, "TK G1":0.9, "SPLIT":0.3},
 "04_short_left_long_right": {"L DL1":-3.0, "L DL2":-2.5, "R DL1":1.5, "R DL2":1.2},
 "05_swarm_modulation": {"LFO1":5.0, "LFO3":4.5, "EXCUR":1.0, "IN G2":-0.9},
 "06_random_bend_roulette": "random",
}
def render(b):
    r=lib.tr_new(SR)
    for k,v in b.items(): lib.tr_bend(r,lbl(k),float(v))
    k=np.array(K,np.float32); lib.tr_knobs(r,I.fp(k))
    inp=(x*0.1).astype(np.float32); L=np.zeros(N,np.float32); R=np.zeros(N,np.float32)
    lib.tr_process(r,I.fp(inp),I.fp(L),I.fp(R),N); lib.tr_free(r)
    wet=5.0  # Plateau: wet 0.5 * 10
    out=np.stack([np.clip(x+L*wet,-10,10),np.clip(x+R*wet,-10,10)],1)/10
    return out
import os; os.makedirs('../demos',exist_ok=True)
for name,b in presets.items():
    if b=="random":
        g=np.random.default_rng(42); b={}
        for i in range(lib.tr_num_bends()):
            b[lib.tr_label(i).decode()]=float(g.uniform(lib.tr_min(i),lib.tr_max(i)))
        open('../demos/06_random_bend_roulette_settings.txt','w').write("\n".join(f"{k} = {v:.3f}" for k,v in b.items()))
    o=render(b); wavfile.write(f'../demos/{name}.wav',SR,(o*32767*0.9).astype(np.int16))
    print(name,'peak',np.abs(o).max().round(3),'clipped samples',int((np.abs(o)>=0.999).sum()))
