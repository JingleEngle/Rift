// probe: re-render a fuzz trial with tweaks. usage: probe fuzz.csv trial [depth]
#include "../src/dsp/RiftDSP.hpp"
#include "plateau_map.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <random>
using namespace rift;
int main(int argc,char**argv){
  std::ifstream f(argv[1]); std::string line; int want=atoi(argv[2]); std::vector<std::string> cols;
  while(std::getline(f,line)){ std::stringstream ss(line); std::string c; cols.clear(); while(std::getline(ss,c,',')) cols.push_back(c); if(cols[0]==std::to_string(want)) break; }
  std::string ctx=cols[1]; std::vector<float> b; for(int i=0;i<NUM_BENDS;i++) b.push_back(std::stof(cols[6+i]));
  Knobs k; double sr=48000; bool fz=false;
  Knobs mx; mx.size=1; mx.decay=0.9999f; mx.modSpeed=1; mx.modDepth=16;
  if(ctx=="max"||ctx=="max192k"||ctx=="max44k"||ctx=="freeze") k=mx; if(ctx=="max192k") sr=192000; if(ctx=="max44k") sr=44100; if(ctx=="freeze") fz=true;
  if(ctx=="tiny"){k.size=0;k.tuned=true;k.decay=0.99f;k.modDepth=16;k.modSpeed=1;}
  if(ctx=="nodiff"){k=mx;k.diffusion=0;k.diffuseInput=false;}
  for (int a=3;a<argc;a++){ std::string s=argv[a]; auto eq=s.find('='); std::string n=s.substr(0,eq); float v=std::stof(s.substr(eq+1));
    if(n=="depth") k.modDepth=v; else if(n=="speed") k.modSpeed=v; else if(n=="sr") sr=v; else if(n=="decay") k.decay=v; else
    for(int i=0;i<NUM_BENDS;i++) if(n==kBends[i].label) b[i]=v; }
  RiftReverb r; r.setSampleRate(sr); for(int i=0;i<NUM_BENDS;i++) r.setBend(i,b[i]);
  Mapped m=mapKnobs(k); applyRift(r,m,k);
  std::mt19937 rng(want); std::uniform_real_distribution<double> u(-1,1);
  long N=(long)(sr*(getenv("SECS")?atof(getenv("SECS")):3)), burst=(long)(0.25*sr); double pk=0, e[6]={0}; 
  for(long n=0;n<N;n++){ if(n==burst&&fz) r.freeze(true); double x=n<burst?u(rng)*0.5:0; r.process(x,x); double l=r.outL(); pk=std::max(pk,std::fabs(l)); e[n*6/N]+=l*l; }
  printf("%s peak %.2f  rms by half-second:",ctx.c_str(),pk); for(int i=0;i<6;i++) printf(" %.3f",std::sqrt(e[i]/(N/6))); printf("\n");
}
