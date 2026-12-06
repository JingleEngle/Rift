#include "../src/dsp/RiftDSP.hpp"
#include "plateau_map.hpp"
#include <cstdio>
#include <random>
using namespace rift;
int main(){ std::mt19937 rng(11); std::uniform_real_distribution<float> U(0,1); int trig=0;
 for(int t=0;t<400;t++){ Knobs k; k.size=U(rng); k.decay=0.1f+U(rng)*0.8999f; if(t%4==0) k.decay=0.9999f; k.diffusion=U(rng)*10; k.modSpeed=U(rng); k.modDepth=U(rng)*16; k.modShape=U(rng);
  k.tuned=U(rng)<0.3; k.revHigh=U(rng)*10; k.revLow=U(rng)*10; k.diffuseInput=U(rng)<0.7;
  double sr=(t%3==0)?44100:((t%3==1)?48000:192000); RiftReverb r; r.setSampleRate(sr); Mapped m=mapKnobs(k); applyRift(r,m,k);
  double mn=1; long N=(long)(sr*6); for(long n=0;n<N;n++){ double x=n<sr*0.5?(U(rng)*2-1)*(t%2?1.0:0.5):0; r.process(x,x); mn=std::min(mn,r.guardLevel()); }
  if(mn<1){trig++; printf("guard engaged on STOCK: t=%d size %.2f decay %.4f tuned %d sr %.0f min gain %.3f\n",t,k.size,m.decay,k.tuned,sr,mn);} }
 printf("stock trials with guard engaged: %d / 400\n",trig); }
