// aud_tb <core sound, 192 kHz stereo 16 bit> <out prefix> <stall every frame, us> <frames between rollbacks, 0 none> <rollback, us> : ss_aud alone. Compares the sound that comes out with the one that went in and with the sound of the core held still
#include "Vss_aud.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <algorithm>
typedef std::vector<short> V;
static void wav(const std::string&n,const V&l,const V&r){ FILE*f=fopen(n.c_str(),"wb"); unsigned d=l.size()*4; unsigned h[11]={0x46464952,d+36,0x45564157,0x20746d66,16,0x20001,48000,192000,0x100004,0x61746164,d}; fwrite(h,4,11,f); for(size_t i=0;i<l.size();i++){ fwrite(&l[i],2,1,f); fwrite(&r[i],2,1,f);} fclose(f); }
static void show(const char*n,const V&x,double lim){ int mx=0,big=0,flat=0,run=0; double e=0; for(size_t i=2;i<x.size();i++){ int d=abs(x[i]-2*x[i-1]+x[i-2]); mx=std::max(mx,d); big+=d>lim; run=x[i]==x[i-1]?run+1:0; flat=std::max(flat,run); e+=(double)x[i]*x[i]; } printf("  %-28s samples %zu, rms %.0f, largest second difference %d, above the largest of the game: %d, longest still value %.2f ms\n",n,x.size(),sqrt(e/x.size()),mx,big,flat/48.0); }
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"); std::vector<unsigned> s; unsigned u; while(fread(&u,4,1,f)==1) s.push_back(u); fclose(f); std::string o=v[2]; int st=atof(v[3])*96,every=atoi(v[4]),rb=atof(v[5])*96;
  Vss_aud t; V nl,nr,hl,hr,ol,or_; long act=0,k=0; int fr=0,stall=0,left=1609728; unsigned cur=s[0]; int maxfill=0,minfill=9999; t.net=0; long end=(long)(s.size()-1)*500; double fs=0; long fn=0;
  for(long n=0;act<end;n++){ bool run=stall==0; if(run){ if(act%500==0) cur=s[act/500]; if(act%2000==0){ ol.push_back(cur); or_.push_back(cur>>16); } act++; if(--left==0){ left=1609728; fr++; stall=st; if(every&&fr%every==0) stall+=rb; } } else stall--;
    if(n==9600000/20) t.net=1; t.run=run; t.il=cur; t.ir=cur>>16; t.clk=0; t.eval(); t.clk=1; t.eval(); if(t.smp&&t.net){ nl.push_back(t.ol); nr.push_back(t.or_); hl.push_back(cur); hr.push_back(cur>>16); } }
  int lim=0; for(size_t i=2;i<ol.size();i++) lim=std::max(lim,abs(ol[i]-2*ol[i-1]+ol[i-2])); printf("%d frames of sound, stop of %s us at every frame, rollback of %s us every %s frames\n",fr,v[3],v[5],v[4]);
  show("game",ol,lim); show("core held still (before)",hl,lim); show("ss_aud",nl,lim); wav(o+"_prima.wav",hl,hr); wav(o+"_dopo.wav",nl,nr); wav(o+"_gioco.wav",ol,or_); }
