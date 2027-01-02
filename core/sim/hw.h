#pragma once
/* Bench for the hardware save/load engine (ss_tb.v). The RTL does everything: this file only moves the clocks, models the SDRAM and the
   DDR3 at their pins, writes orders in the mailbox like the ARM would, and compares. GPL-3.0-or-later */
#include "Vss_tb.h"
#include "verilated.h"
#include "sdram.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>
typedef uint64_t u64; typedef uint32_t u32; typedef uint16_t u16;
struct Hash{ u64 h=1469598103934665603ull; void add(u64 v){ h^=v; h*=1099511628211ull; h^=h>>29; } };
struct Inputs{ u16 j1=0x3ff,j2=0x3ff; int cab=0xf,coin=0xf; };
struct FrameHash{ u64 video,audio,bus; u32 cycles; bool operator==(const FrameHash&o)const{return video==o.video&&audio==o.audio&&bus==o.bus&&cycles==o.cycles;} };
static inline int phys(int a){ return ((a>>9)&0x1fff)<<10|((a>>22)&1)<<9|(a&0x1ff); }
static std::string hex(u32 x){ char b[16]; sprintf(b,"%08x",x); return b; }
static void fail(const std::string&s){ throw std::runtime_error(s); }
static const u64 BASE=0x3E000000,LEN=0xA00000,SLOT0=0x10000,STRIDE=0x80000;
struct Rng{ u32 s; explicit Rng(u32 x):s(x*2654435761u|1){} u32 operator()(){ s^=s<<13;s^=s>>17;s^=s<<5; return s; } double f(){ return ((*this)()>>8)/16777216.0; } };

// DDR3 controller seen from the emu port: Avalon-MM with bursts. lat = clk96 cycles from the accepted read to its first word;
// busy = probability of waitrequest in a cycle; gap = probability of a hole between two words of read data
struct DDR{ std::vector<u64> m; int lat=30; double busy=0,gap=0; Rng r{5}; struct Beat{u64 at,v;}; std::deque<Beat> q; u64 now=0; u64 last=0; int wl=0; u64 wa=0;
  std::map<u64,u64> other; u64 nrd=0,nwr=0; bool held=false,abort=false; u64 heldsig=0;
  DDR():m(LEN/8,0){}
  u64&at(u64 w){ u64 b=w*8; if(b>=BASE&&b<BASE+LEN) return m[(b-BASE)/8]; if(b>=0x24000000&&b<0x24100000) return other[w]; fail("DDR3 access outside the engine area: "+std::to_string(b)); return m[0]; }
  // values of the pins just before a rising edge
  void edge(Vss_tb*t){ now++; bool b=t->DDRAM_BUSY; bool rd=t->DDRAM_RD,we=t->DDRAM_WE; if(rd&&we) fail("DDR3: read and write together");
    u64 sig=(u64)rd<<63^(u64)we<<62^(u64)t->DDRAM_ADDR<<8^t->DDRAM_BURSTCNT^(we?t->DDRAM_DIN*0x9E3779B97F4A7C15ull>>8:0);
    if(held&&wl==0&&sig!=heldsig&&!abort) fail("DDR3: command changed during waitrequest"); held=b&&(rd||we); heldsig=sig;
    if(!b&&rd){ if(wl) fail("DDR3: read inside a write burst"); int n=t->DDRAM_BURSTCNT; if(n<1||n>128) fail("burst"); u64 at0=now+lat; for(int i=0;i<n;i++){ u64 z=std::max(at0,last+1); while(gap>0&&r.f()<gap) z++; last=z; q.push_back({z,at(t->DDRAM_ADDR+i)}); at0=z; nrd++; } }
    if(!b&&we){ if(t->DDRAM_BE!=0xff&&(t->DDRAM_BE||!abort)) fail("byte enables"); if(!wl){ wl=t->DDRAM_BURSTCNT; wa=t->DDRAM_ADDR; if(wl<1||wl>128) fail("burst"); } if(t->DDRAM_BE) at(wa)=t->DDRAM_DIN; wa++; wl--; nwr++; } }
  // new values after the edge
  void drive(Vss_tb*t){ bool y=!q.empty()&&q.front().at<=now; t->DDRAM_DOUT_READY=y; if(y){ t->DDRAM_DOUT=q.front().v; q.pop_front(); } else t->DDRAM_DOUT=0xDEADDEADDEADDEADull; t->DDRAM_BUSY=busy>0&&r.f()<busy; }
};
// intervals between SDRAM commands, in clk96 cycles, measured at the pins. who: 0 core, 1 engine
struct Timing{ struct T{ int rcd=9999,rp=9999,ras=9999,rfc=9999,wr=9999,rdp=9999; u64 n[8]={0}; }; T k[2]; u64 now=0; u64 act[4]={0},pre[4]={0},wrt[4]={0},rdt[4]={0},ref=0; bool open[4]={0}; u64 maxref=0,maxref_frozen=0; u64 dummy=0; bool on=false;
  static void mn(int&a,u64 d){ if((int)d<a) a=(int)std::min<u64>(d,9999); }
  void tick(int who,int cmd,int ba,bool a10,bool frozen){ now++; if(!on) return; if(ref){ maxref=std::max(maxref,now-ref); if(frozen) maxref_frozen=std::max(maxref_frozen,now-ref);} if(cmd&8) return; int c=cmd&7; T&x=k[who]; x.n[c]++;
    if(c==3){ if(open[ba]) fail("SDRAM: activate on an open bank"); mn(x.rp,now-pre[ba]); mn(x.rfc,now-ref); act[ba]=now; open[ba]=true; }
    if(c==5||c==4){ if(!open[ba]) fail("SDRAM: column command on a closed bank"); mn(x.rcd,now-act[ba]); (c==4?wrt:rdt)[ba]=now; if(a10){ open[ba]=false; pre[ba]=now+(c==4?3:4); } }
    if(c==2) for(int b=0;b<4;b++) if((a10||b==ba)&&open[b]){ mn(x.ras,now-act[b]); mn(x.wr,now-wrt[b]); mn(x.rdp,now-rdt[b]); open[b]=false; pre[b]=now; }
    if(c==1){ for(int b=0;b<4;b++){ if(open[b]) fail("SDRAM: refresh with an open bank"); mn(x.rp,now-pre[b]); } mn(x.rfc,now-ref); ref=now; } }
  void show(){ for(int i=0;i<2;i++) printf("SDRAM intervals (clk96 cycles) %-6s ACT-RD/WR %d, PRE-ACT/REF %d, ACT-PRE %d, REF-any %d, WR-PRE %d, RD-PRE %d; commands REF %lu ACT %lu RD %lu WR %lu\n",i?"engine":"core",k[i].rcd,k[i].rp,k[i].ras,k[i].rfc,k[i].wr,k[i].rdp,k[i].n[1],k[i].n[3],k[i].n[5],k[i].n[4]);
    printf("SDRAM longest time between refreshes: %lu cycles overall, %lu while frozen\n",maxref,maxref_frozen); }
};
struct HW{
  VerilatedContext ctx; std::unique_ptr<Vss_tb> t; SDRAMModel m; DDR d; Timing tm; int cnt=0; u64 ps=0; bool lastclk=false,live=false,driving=false; bool core=true; u64 clk=0; bool engauto=true;
  Hash hv,ha,hb,ov,iv; u32 cyc=0; int lvl=0; std::vector<FrameHash> frames; std::vector<u32>*pix=nullptr; bool frame_done=false; int leaks=0,audio_diff=0; u64 frozen_cycles=0; u32 seq=0; std::vector<u32> raw; bool rawon=false;
  bool fr=false; Rng fg{99}; int frs=0,frn=0,fri=0; u64 fra=0; u64 frops=0,frbad=0; std::map<u64,u64> shadow;
  HW(unsigned seed):m(10,false){ ctx.randReset(seed?2:0); ctx.randSeed(seed); t.reset(new Vss_tb(&ctx,"top")); Inputs i; set(i);
    t->clk=t->clk48=t->clk24=0; t->sdram_rst=t->rst=t->rst_d=0; t->eng_rst=1; t->ioctl_rom=t->ioctl_wr=t->ioctl_ram=0; t->ioctl_addr=0; t->ioctl_dout=0; t->dq_i=0; t->DDRAM_BUSY=t->DDRAM_DOUT_READY=0; t->DDRAM_DOUT=0; t->fr_rd=t->fr_we=0; t->fr_burstcnt=1; t->fr_addr=0; t->fr_din=0; t->eval(); }
  u16 rd(int ba,int a){return m.read_word(ba,phys(a));} void wr(int ba,int a,u16 v){m.write_word(ba,phys(a),v);}
  void set(const Inputs&i){ t->joystick1=i.j1;t->joystick2=i.j2;t->cab_1p=i.cab;t->coin=i.coin; }
  void half_step(){ t->clk48=(cnt>>1)&1; cnt=(cnt+1)&7; t->clk24=(cnt>6||cnt<=2); bool up=cnt&1;
    bool fz=t->p_frozen; if(up){ d.edge(t.get()); if(fr) fr_edge(); }
    t->clk=up; t->eval(); ps+=5208;
    if(up){ clk++; core=t->p_en&&!fz; d.drive(t.get()); if(fr) fr_drive(); t->eng_rst=t->rst||t->ioctl_rom||t->dwnld_busy; t->eval(); observe(); }
    else sdram(); }
  void sdram(){ SDRAMPins p; int c=t->sd_cmd; p.ncs=c>>3&1;p.nras=c>>2&1;p.ncas=c>>1&1;p.nwe=c&1; p.ba=t->sd_ba;p.dqm=t->sd_dqm;p.a=t->sd_a;p.din=t->dq_o;
    if(!p.ncs&&!(p.nras&&p.ncas&&p.nwe)&&core){ bool cas=p.nras&&!p.ncas, ref=!p.nras&&!p.ncas; hb.add((u64)cyc<<40|(u64)p.nras<<37|(u64)p.ncas<<36|(u64)p.nwe<<35|(ref?0:(u64)p.ba<<33|(u64)p.a<<20|(cas?(u64)p.dqm<<16|(p.nwe?0:p.din):0))); if(rawon) raw.push_back(cyc<<4|c); }
    if(!live) return; tm.tick(t->p_eng,c,p.ba,p.a>>10&1,t->p_frozen); if(c==4&&!t->dq_oe) fail("SDRAM write without data"); if(t->dq_oe&&driving) fail("SDRAM bus fight");
    auto o=m.tick(p,ps); t->dq_i=o.dq_drive?o.dq:0; driving=o.dq_drive; }
  // the picture that leaves the machine. Out of a net game: the raster of ss_vid must be in step with the core. In a net game: every pixel, line
  // and frame on time, and every frame shown complete and equal to a visible frame of the core, never going back in time
  u64 vclk=0,hclk=0,fclk=0,vbad=0,rbad=0,cbad=0,fbad=0,shown=0,rep=0,black=0,skip=0,maxage=0; u32 lastv=0; bool wasnet=false; int seen=0; int settle=0; Hash oh,chh; int on=0,cn=0,olv=0,clv=0; std::vector<std::pair<u64,u64>> cf; std::vector<u32> shot,opix; long lastidx=-1; FILE*wav=nullptr; bool dump=false; int alast=0; u64 aclk=0,abad=0,na=0;
  // sync pulses at the outer pins over the start and the end of a net game, where the raster changes hands: length of lines and frames, in clk96 cycles
  u64 jh=0,jv=0; u32 jl=3; bool jon=false; long jhm=0,jvm=0; u64 jt=0,jrel=0; long jlen=0; bool jnet=false;
  void join(){ bool net=t->p_net; if(net!=jnet){ if(jnet) jrel=clk; jnet=net; } if(!jon||!t->pxl_cen) return; u32 v=t->HS|t->VS<<1; auto mx=[](long&m,long x){ if(labs(x)>labs(m)) m=x; };
    if(v&1&&!(jl&1)){ if(jh) mx(jhm,(long)(clk-jh)-6144); jh=clk; } if(v&2&&!(jl&2)){ if(jv) mx(jvm,(long)(clk-jv)-1609728); jv=clk; } jl=v; }
  void vid(){ join();
    bool net=t->p_net; if(net!=wasnet){ wasnet=net; settle=2; vclk=hclk=fclk=0; if(!net) cf.clear(); lastidx=-1; olv=0; lastv=3; aclk=0; seen=0; }
    if(core&&!t->p_hidden&&t->p_cen){ if(t->p_lvbl){ if(!clv){ chh=Hash(); cn=0; } if(t->p_lhbl){ chh.add(t->p_rgb); cn++; } } else if(clv){ if(net&&cn!=86016) cbad++; cf.push_back({chh.h,clk}); } clv=t->p_lvbl; }
    if(!net){ if(t->p_cen&&core){ u32 a=t->p_lhbl<<3|t->p_lvbl<<2|t->p_hs<<1|t->p_vs; if(seen>1&&(!(t->p_ras&16)||(t->p_ras&15)!=a)) rbad++; if(t->p_vs&&!(lastv&1)) seen++; lastv=a; } return; }
    if(t->sample){ if(aclk&&clk-aclk!=2000) abad++; aclk=clk; na++; if(wav){ u32 v=t->snd_left|(u32)t->snd_right<<16; fwrite(&v,4,1,wav); } }
    if(t->pxl_cen){ if(vclk&&clk-vclk!=12) vbad++; vclk=clk; u32 v=t->HS|t->VS<<1; u32 c=t->red|t->green<<8|t->blue<<16;
      if(v&1&&!(lastv&1)){ if(hclk&&clk-hclk!=6144){ vbad++; printf("   line of %lu cycles at %lu\n",clk-hclk,clk); } hclk=clk; } if(v&2&&!(lastv&2)){ if(fclk&&clk-fclk!=1609728) vbad++; fclk=clk; } lastv=v;
      if(t->LVBL){ if(!olv){ oh=Hash(); on=0; opix.clear(); } if(t->LHBL){ oh.add(c); on++; opix.push_back(c); } else if(c) vbad++; }
      else if(olv){ if(settle) settle--; else { shown++; if(on!=86016) fbad++; long i; for(i=(long)cf.size()-1;i>=0;i--) if(cf[i].first==oh.h) break;
          if(i<0){ bool z=true; for(u32 x:opix) z&=!x; if(z&&lastidx<0) black++; else fbad++; } else { if(i<lastidx) fbad++; if(i==lastidx) rep++; else if(i>lastidx+1&&lastidx>=0) skip+=i-lastidx-1; if(i!=lastidx) maxage=std::max(maxage,clk-cf[i].second); lastidx=i; } } }
      olv=t->LVBL; } }
  bool vshow(){ bool ok=!vbad&&!rbad&&!cbad&&!fbad&&!abad; printf("picture of the net game: %lu frames shown (%lu repeated, %lu skipped, %lu black at the start), wrong %lu; pixel, line or frame off time %lu; longest delay of a new picture %.2f ms from its end in the core to its end on the raster; raster out of step with the free core %lu; capture %lu; sound samples %lu, off time %lu: %s\n",shown,rep,skip,black,fbad,vbad,maxage/96e3,rbad,cbad,na,abad,ok?"PASS":"FAIL"); return ok; }
  void observe(){
    if(t->p_frozen) frozen_cycles++;
    vid(); if(!t->p_net&&t->pxl_cen){ ov.add(t->red|t->green<<8|t->blue<<16|t->LHBL<<24|t->LVBL<<25|t->HS<<26|t->VS<<27); if(!core||t->p_hidden) leaks++; }
    if(!t->p_net&&t->sample&&(!core||t->p_hidden)) leaks++;
    if(!core) return;
    if(tm.on&&!t->p_net&&!t->p_hidden&&(t->snd_left|(u32)t->snd_right<<16)!=t->p_snd) audio_diff++;
    cyc++; ha.add(t->p_snd);
    if(t->p_cen){ u32 c=t->p_rgb|t->p_lhbl<<24|t->p_lvbl<<25|t->p_hs<<26|t->p_vs<<27; hv.add(c); iv.add(c); if(pix&&t->p_lhbl&&t->p_lvbl) pix->push_back(c&0xffffff); }
    if(lvl&&!t->p_lvbl){ frames.push_back({hv.h,ha.h,hb.h,cyc}); hv=Hash();ha=Hash();hb=Hash();cyc=0; frame_done=true; }
    lvl=t->p_lvbl; }
  // random traffic of the other master, checked
  void fr_edge(){ if(frs==1&&!t->fr_busy){ if(t->fr_we){ shadow[fra+fri]=t->fr_din; if(++fri==frn){frs=0;frops++;} } else { frs=2; fri=0; } } if(frs==2&&t->fr_ready){ if(t->DDRAM_DOUT!=shadow[fra+fri]) frbad++; if(++fri==frn){ frs=0; frops++; } } }
  void fr_drive(){ if(frs==0&&fg.f()<0.05){ frs=1; fri=0; frn=1+(fg()&15); fra=0x24000000/8+(fg()&0xff0); t->fr_we=fg()&1; t->fr_rd=!t->fr_we; } if(frs!=1){ t->fr_we=0; t->fr_rd=0; } t->fr_addr=fra; t->fr_burstcnt=frn; if(t->fr_we) t->fr_din=(u64)(fra+fri)*0x123456789ABCDEFull^frops; }
  void steps(int n){ while(n--) half_step(); } void align(){ while(cnt) half_step(); }
  void put(size_t i,int v,bool head){ t->ioctl_addr=i;t->ioctl_dout=v;t->ioctl_wr=1; steps(2); t->ioctl_wr=0; steps(22+(head?40:0)); }
  void boot(const char*rom){
    steps(48); t->sdram_rst=1;t->rst=t->rst_d=1; steps(96); live=true; t->sdram_rst=0; steps(16);
    for(int i=0;i<3000000&&t->sdram_init;i++) half_step(); if(t->sdram_init) fail("SDRAM init");
    FILE*f=fopen(rom,"rb"); if(!f) fail("rom"); std::vector<unsigned char>b; int c; while((c=fgetc(f))!=EOF)b.push_back(c); fclose(f);
    align(); t->ioctl_rom=1; steps(32);
    auto of=[&](int k){ return (size_t)(b[2*k]|b[2*k+1]<<8)<<10; }; size_t e[5]; for(int k=0;k<5;k++) e[k]=std::min(of(k)+64,b.size());
    auto dest=[&](size_t i,int&ba,int&ad){ size_t o; if(i<e[0]){ba=0;o=i-64;} else if(i<e[1]){ba=0;o=i-e[0]+0x700000;} else if(i<e[2]){ba=1;o=i-e[1];} else {o=i-e[2]; ba=2+(o>>23&1); o=(o&0x7fffff)|((o>>24)<<23);} ad=o>>1; };
    for(int i=0;i<64;i++) put(i,b[i],true);
    int bad=0,n=0; for(size_t i=64;i<e[3];i+=(1<<18)+2*(n&7)){ i&=~(size_t)1; put(i,b[i],0);put(i+1,b[i+1],0); steps(200); int ba,ad; dest(i,ba,ad); if(rd(ba,ad)!=(b[i+1]<<8|b[i])) bad++; n++; }
    fprintf(stderr,"address map: %d samples, %d wrong\n",n,bad); if(bad) fail("address map");
    for(size_t i=64;i+1<e[3];i+=2){ int ba,ad; dest(i,ba,ad); wr(ba,ad,b[i+1]<<8|b[i]); }
    for(size_t i=e[3];i<b.size();i++) put(i,b[i],false);
    steps(64); t->ioctl_rom=0; steps(2); while(t->dwnld_busy) half_step();
    std::string rn=rom; rn=rn.substr(0,rn.size()-3)+"RAM"; FILE*g=fopen(rn.c_str(),"rb"); if(!g) fail("no nvram"); t->ioctl_ram=1; steps(32); int i=0; while((c=fgetc(g))!=EOF){ t->ioctl_addr=i++;t->ioctl_dout=c;t->ioctl_wr=1; steps(8); t->ioctl_wr=0; steps(40);} t->ioctl_ram=0; fclose(g);
    steps(63+(8-cnt)%8); t->rst_d=0; half_step(); t->rst=0; frames.clear(); tm.on=true; }
  void begin(){ hv=Hash();ha=Hash();hb=Hash();ov=Hash();iv=Hash();cyc=0;frames.clear(); lvl=t->p_lvbl; }
  void frame(){ frame_done=false; while(!frame_done) half_step(); }
  // ---- what the ARM does: 32-bit words of the mailbox and the slots in the shared DDR3
  u32 w(int i){ return d.m[i/2]>>(i&1?32:0); } void ww(int i,u32 v){ u64&x=d.m[i/2]; x=i&1?(x&0xffffffffull)|(u64)v<<32:(x&~0xffffffffull)|v; }
  int rombad=0; u32 result=0,cycles=0; u64 total=0;
  void order(u32 cmd,u32 in){ ww(5,cmd); ww(6,in); ww(4,++seq); }
  bool wait(u64 limit){ u64 c0=clk; while(w(8)!=seq){ steps(16); if(clk-c0>limit) return false; } total=clk-c0; result=w(9); cycles=w(11); if(t->p_rom!=0x7f){ if(!rombad++) printf("ROM output registers do not hold the contents of their address: mask %02x after order %08x\n",t->p_rom,w(5)); } return true; }
  u32 op(u32 cmd,u32 in=0,u64 limit=6000000){ order(cmd,in); if(!wait(limit)) fail("no answer to order "+std::to_string(cmd)+" k "+std::to_string(t->p_k)+" dbg "+hex(t->p_dbg)+" frozen "+std::to_string(t->p_frozen)+" lvbl "+std::to_string(t->p_lvbl)+" frames "+std::to_string(frames.size())+" header "+hex(w(0))); return result; }
  u64*slot(int k){ return &d.m[(SLOT0+k*STRIDE)/8]; }
  void enter(){ for(int i=0;i<4000&&w(0)!=0x4E535043;i++) steps(16); steps(16); op(1|7<<8); }                                                 // the first order takes the machine to the synchronisation point
  FrameHash finish(){ auto f=frames.back(); if(frames.size()!=1) fail("not one frame: "+std::to_string(frames.size())); Hash v,a,b; v.add(f.video);v.add(hv.h);a.add(f.audio);a.add(ha.h);b.add(f.bus);b.add(hb.h); return {v.h,a.h,b.h,f.cycles+cyc}; }
  FrameHash play(const Inputs&i,bool hidden=false){ u32 a=(~i.j1&0x3ff)|(~i.cab&1)<<10|(~i.coin&1)<<11, b=(~i.j2&0x3ff)|(~i.cab>>1&1)<<10|(~i.coin>>1&1)<<11; begin(); op(3|(hidden?1<<16:0),a|b<<16); if(result) fail("run frame"); return finish(); }
};
static Inputs inp(int f,int variant=0){ Inputs i; u32 r=(f+1)*2654435761u^variant*0x9e3779b9u; r^=r>>15; i.j1=0x3ff&~(r&0x3ff); i.j2=0x3ff&~(r>>10&0x3ff); return i; }
static std::vector<FrameHash> orig(const char*n){ std::vector<FrameHash> r; FILE*f=fopen(n,"r"); if(!f) fail(n); char l[256]; while(fgets(l,256,f)){ int i; FrameHash h; if(sscanf(l,"%d video %lx audio %lx sdram %lx cycles %u",&i,&h.video,&h.audio,&h.bus,&h.cycles)==5) r.push_back(h);} fclose(f); return r; }
static int cmp(const char*tag,int f,FrameHash a,const FrameHash&b){ static const bool nobus=getenv("NOBUS"); if(nobus) a.bus=b.bus; bool ok=a==b; printf("%-28s frame %2d %s%s%s%s%s\n",tag,f,ok?(nobus?"identical (SDRAM commands not compared)":"identical"):"DIFFERENT",a.video!=b.video?" video":"",a.audio!=b.audio?" audio":"",a.bus!=b.bus?" sdram":"",a.cycles!=b.cycles?(" cycles "+std::to_string(a.cycles)+" vs "+std::to_string(b.cycles)).c_str():""); return !ok; }
static std::vector<u64> blob(const std::string&n){ std::vector<u64> v; FILE*f=fopen(n.c_str(),"rb"); if(!f) fail(n); u64 x; while(fread(&x,8,1,f)==1) v.push_back(x); fclose(f); return v; }
