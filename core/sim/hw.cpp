// hw <test> <rom> <state> <reference log> [args]
#include "hw.h"
#ifdef PICTURE_H
#include PICTURE_H
#endif
static int bad=0; static const char*yes(bool ok){ if(!ok) bad++; return ok?"PASS":"FAIL"; }
static void garbage(HW&k,unsigned seed){ Rng r(seed); for(int a=0;a<0x100000;a++) k.wr(0,0x200000+a,r()); }
static void randslot(HW&k,int s,unsigned seed,const std::vector<u64>&st){ Rng r(seed); u64*p=k.slot(s); p[0]=st[0]; for(size_t i=1;i<st.size();i++) p[i]=(u64)r()<<32|r(); }
static u64 diff(const u64*a,const u64*b,size_t n,const std::vector<u64>*mask=nullptr,bool show=false){ u64 c=0; for(size_t i=0;i<n;i++){ u64 x=(a[i]^b[i])&(mask?(*mask)[i]:~0ull); if(x){ if(show&&c<20) printf("   word %zu: %016lx %016lx\n",i,a[i],b[i]); c+=__builtin_popcountll(x);} } return c; }
int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); std::string op=v[1]; const char*rom=v[2]; try{
  auto env=[&](const char*n,double x){ const char*e=getenv(n); return e?atof(e):x; };
  HW k((unsigned)env("SEED",77)); k.d.lat=(int)env("LAT",30); k.d.busy=env("BUSY",0); k.d.gap=env("GAP",0); k.fr=env("FR",0)>0;
  printf("test %s, DDR3 model: latency %d clk96, waitrequest %.2f, data gaps %.2f, other traffic %d; seed %d\n",op.c_str(),k.d.lat,k.d.busy,k.d.gap,k.fr,(int)env("SEED",77));
  if(op=="reset"){ // reset <rom> - - <frames> : from reset, engine idle; same output format as orig.cpp
    k.boot(rom); int n=atoi(v[5]); for(int f=0;f<n;f++){ k.ov=Hash();k.iv=Hash(); k.frame(); auto h=k.frames.back(); printf("%2d video %016lx audio %016lx sdram %016lx cycles %u\n",f,h.video,h.audio,h.bus,h.cycles); }
    printf("engine header in DDR3: %08x version %u size %u stride %u; port transactions %lu\n",k.w(0),k.w(1),k.w(2),k.w(3),k.d.nrd+k.d.nwr); k.tm.show(); return 0; }
  std::string sn=v[3]; auto st=blob(sn), mk=blob(sn+".mask"); auto o=orig(v[4]); int N=c>5?atoi(v[5]):(int)o.size(); if(N>(int)o.size()) N=o.size();
  // a machine that has never seen this game state: other power-up values, game RAM full of garbage, and then every register, memory and
  // RAM word replaced with random bits through the engine itself
  k.boot(rom); garbage(k,3); k.steps(4000); k.enter();
  printf("mailbox: magic %08x version %u state %u bytes (file %zu) stride %u\n",k.w(0),k.w(1),k.w(2),st.size()*8,k.w(3)); if(k.w(0)!=0x4E535043||k.w(2)!=st.size()*8) fail("mailbox header");
  std::copy(st.begin(),st.end(),k.slot(0)); randslot(k,1,11,st);
  if(op!="speed"){ u32 r=k.op(2|1<<8); printf("load of random bits: result %u, %u cycles\n",r,k.cycles); k.op(1|2<<8); u64 z=diff(k.slot(1),k.slot(2),st.size()); k.op(2|2<<8); k.op(1|5<<8); k.op(2|5<<8); k.op(1|4<<8); /* random bits can hold an active asynchronous reset next to registers that are not reset: one more turn settles it */ u64 y=diff(k.slot(5),k.slot(4),st.size()); printf("saved again: %lu bits changed (unused bits and images of small memories), after settling, load + save: %lu different bits: %s\n",z,y,yes(y==0)); if(y) diff(k.slot(5),k.slot(4),st.size(),nullptr,true); }
  k.op(2); printf("load: result %u, %u clk96 cycles\n",k.result,k.cycles); u32 cs[4]={k.w(12),k.w(13),k.w(14),k.w(15)}; k.op(1|3<<8); printf("save: result %u, %u clk96 cycles\n",k.result,k.cycles);
  { u64 z=diff(k.slot(0),k.slot(3),st.size()); printf("save after load = loaded state: %lu different bits of %zu: %s\n",z,st.size()*64,yes(z==0)); if(z) diff(k.slot(0),k.slot(3),st.size(),nullptr,true);
    bool eq=true; for(int i=0;i<4;i++) eq&=cs[i]==k.w(12+i); u32 a1=0,a2=0,a3=0,a4=0; for(u64 x:st){ a3+=a1; a4+=a2; a1+=(u32)x; a2+=x>>32; } bool sw=cs[0]==a1&&cs[1]==a2&&cs[2]==a3&&cs[3]==a4; printf("checksum of the hardware: load %08x %08x %08x %08x, same after save %d, same as software %d: %s\n",cs[0],cs[1],cs[2],cs[3],eq,sw,yes(eq&&sw)); }
  if(op!="speed"){ // move to the other phase of the pixel clock (24 MHz / 2) and load from there, so that the phase in the state matters
    int n=0; do{ k.play(inp(n,1)); k.op(1|4<<8); }while(++n<12&&((k.slot(4)[0]^st[0])>>56&1)==0); printf("%d wrong frames, pixel clock phase now different from the state: %s\n",n,yes((k.slot(4)[0]^st[0])>>56&1)); k.op(2); k.op(1|4<<8); u64 z=diff(k.slot(0),k.slot(4),st.size()); printf("load over a running game, save: %lu different bits: %s\n",z,yes(z==0)); }
  if(op=="cont"){ // frames after the load; EACH=1 saves on every frame
    bool each=env("EACH",0)>0; for(int f=0;f<N;f++){ auto h=k.play(inp(f)); bad+=cmp(each?"load, save every frame":"load",f,h,o[f]); if(!k.t->p_net&&k.ov.h!=k.iv.h) printf("   video at the outer pins differs: %s\n",yes(false)); if(each) k.op(1|4<<8);
      if(f==11){ k.op(1|5<<8);      // the prototype's reference state was taken after 12 frames
        auto e=blob(sn.substr(0,sn.size()-3)+".end.st"), em=blob(sn.substr(0,sn.size()-3)+".end.st.mask"); u64 z=diff(&e[0],k.slot(5),e.size(),&em); printf("state after frame 11 = state of the reference: %lu different bits: %s\n",z,yes(z==0)); if(z) diff(&e[0],k.slot(5),e.size(),&em,true); } }
    printf("outer pins: pixel or sample enables while frozen or hidden %d, audio differences %d: %s\n",k.leaks,k.audio_diff,yes(!k.leaks&&!k.audio_diff));
  } else if(op=="roll"){ // wrong inputs for D frames, load, replay with the right ones (hidden except the last)
    int D=(int)env("DEPTH",2); for(int f=0;f+D<=N;f+=D){ k.op(1|4<<8); bool div=false; for(int i=0;i<D;i++) div|=!(k.play(inp(f+i,1))==o[f+i]); k.op(2|4<<8); printf("rollback of %d at frame %d, load %u cycles (wrong prediction changed the game: %s)\n",D,f,k.cycles,div?"yes":"no");
      for(int i=0;i<D;i++){ bool hid=i<D-1; int l=k.leaks; auto h=k.play(inp(f+i),hid); bad+=cmp(hid?"replay (hidden)":"replay",f+i,h,o[f+i]); if(hid&&k.ov.h!=Hash().h) printf("   hidden frame visible: %s\n",yes(false)); if(l!=k.leaks) yes(false); } }
  } else if(op=="free"){ // release: the core runs alone with the inputs of the pins, changed at the synchronisation point found by the bench
    k.set(inp(0)); k.begin(); k.op(4); printf("release: result %u, net mode %d\n",k.result,k.t->p_net); u64 fz=k.frozen_cycles;
    for(int f=0;f<N;f++){ if(f){ k.set(inp(f)); k.begin(); } k.frame(); k.align(); int ok=0; for(;;){ bool idle=true; for(int b=0;b<4;b++) idle&=!k.m.bank_active(b); int q=k.t->sd_cmd; idle&=(q&8||(q&7)==7)&&k.m.active_burst_kind()==0&&!k.driving; ok=idle?ok+1:0; if(ok==4) break; k.steps(8); } bad+=cmp("free running",f,k.finish(),o[f]); }
    printf("cycles frozen after the release: %lu: %s\n",k.frozen_cycles-fz,yes(k.frozen_cycles-fz<1609728+5000)); k.op(1|5<<8); printf("back in net mode: result %u\n",k.result);
    // the raster was in step when the net game began. HOLD: how many frames more before it ends, so that the two are apart; the sync pulses must go on in time
    { double h=env("HOLD",0); k.steps(2*(int)(h*1609728)); k.jon=true; k.jh=k.jv=0; k.jhm=k.jvm=0; k.steps(2*1609728); u64 f0=k.clk; k.begin(); k.op(4); while(k.t->p_frozen||k.t->p_net) k.half_step(); u64 f1=k.clk; k.align(); k.frame(); k.frame(); k.jon=false;
      printf("end of the net game %.2f frames later: released after %.2f ms, worst line %+ld cycles of 6144, worst frame %+ld of 1609728: %s\n",h,(f1-f0)/96e3,k.jhm,k.jvm,yes(labs(k.jhm)<=24&&labs(k.jvm)<=24)); k.align(); k.op(1|5<<8); }
  } else if(op=="omit"){ // negative controls: damage one part of the slot, the comparison must notice. args: first part, step
    struct P{ std::string n; size_t a,b; }; std::vector<P> ps; size_t w=1; auto add=[&](const char*n,size_t l){ ps.push_back({n,w,w+l}); w+=l; };
    add("registers clk96",101); add("registers clk48",47); static const char*mn[8]={"VRAM+palette","object RAM","score/DSP RAM/EEPROM","line buffers","lcache3","lcache4","cache tags","Z80 RAM"}; for(int g=0;g<8;g++) add((std::string("memory outputs ")+mn[g]).c_str(),2); int dep[8]={32768,2048,2048,1024,256,128,256,8192}; for(int g=0;g<8;g++) add(mn[g],dep[g]); add("SDRAM object RAM",4096); add("SDRAM work RAM",8192); if(w!=st.size()) fail("map");
    k.op(2); k.play(inp(0,1)); k.op(1|5<<8);                                    // slot 5: one wrong frame later = what stays if a part is not restored
    for(size_t i=atoi(v[6]);i<ps.size();i+=atoi(v[7])){ auto&p=ps[i]; std::copy(st.begin(),st.end(),k.slot(6)); std::copy(k.slot(5)+p.a,k.slot(5)+p.b,k.slot(6)+p.a); u64 z=diff(&st[0],k.slot(6),st.size()); k.op(2|6<<8); bool seen=false; int f=0; for(;f<N&&!seen;f++) seen=!(k.play(inp(f))==o[f]); printf("stale %-45s %6lu wrong bits: %s\n",p.n.c_str(),z,seen?("DETECTED in frame "+std::to_string(f-1)).c_str():"no effect in the frames played"); }
  } else if(op=="av"){ // av .. <rounds> <depth> <plain frames in between> : picture and sound at the outer pins with a rollback in every round, a save on every frame
    int D=(int)env("DEPTH",3),G=(int)env("PLAIN",4),f=0; if(getenv("WAV")) k.wav=fopen(getenv("WAV"),"wb"); u64 c0=k.clk,s0=k.shown,r0=k.rep;
    for(int r=0;r<N;r++){ for(int i=0;i<G;i++){ k.play(inp(f++/6)); k.op(1|4<<8); } for(int i=0;i<D;i++) k.play(inp(f+i,1)); k.op(2|4<<8); for(int i=0;i<D;i++){ k.play(inp((f+i)/6),i<D-1); k.op(1|4<<8); } f+=D; }
    printf("%d frames of game, %d rollbacks of %d, in %.2f ms = %.2f raster frames; shown %lu, repeated %lu\n",f,N,D,(k.clk-c0)/96e3,(k.clk-c0)/1609728.0,k.shown-s0,k.rep-r0); if(k.wav) fclose(k.wav);
#ifdef PICTURE_H
  } else if(op=="note"){ // the match program writes on the picture of a stopped core; then the game goes on
    for(int f=0;f<3;f++) k.play(inp(f)); k.steps(2*1609728*2); u64 b0=k.fbad;
    volatile u32*p=(volatile u32*)&k.d.m[0x800000/8]; for(int n=0;n<3;n++) draw_notice(p+n*0x20000,"IN ATTESA","DELL'ALTRO GIOCATORE"); k.steps(2*1609728*3); while(k.olv) k.half_step(); // whole pictures with the notice
    int y0=0,y1=0,zz=0; bool okp=k.opix.size()==86016; if(okp) for(int n=0;n<3;n++){ int bad3=0; for(int y=0;y<224;y++) for(int x=0;x<384;x++){ u32 q=p[n*0x20000+y*512+x], w=(q>>16&255)|(q&0xff00)|(q&255)<<16; bad3+=w!=k.opix[y*384+x]; } y0+=bad3==0; y1=bad3; } (void)zz; (void)y1;
    printf("picture at the pins = one of the three buffers with the notice: %s\n",yes(okp&&y0>0));
    if(getenv("PPM")&&okp){ FILE*g=fopen(getenv("PPM"),"wb"); fprintf(g,"P6 384 224 255\n"); for(u32 q:k.opix){ fputc(q&255,g); fputc(q>>8&255,g); fputc(q>>16&255,g); } fclose(g); }
    printf("pictures with the notice, not of the game: %lu\n",k.fbad-b0); for(int f=3;f<5;f++) k.play(inp(f)); u64 b1=k.fbad; k.lastidx=-1; for(int f=5;f<7;f++) bad+=cmp("after the notice",f,k.play(inp(f)),o[f]); printf("wrong pictures once the game goes on: %lu: %s\n",k.fbad-b1,yes(k.fbad==b1)); k.fbad=b0;
#endif
  } else if(op=="errors"){ u32 before=k.w(10); auto z=[&](u32 cmd,u32 want){ u32 r=k.op(cmd); printf("order %08x: result %u, expected %u: %s\n",cmd,r,want,yes(r==want)); };
    z(9,1); z(0,1); z(1|8<<8,2); z(2|200<<8,2); k.slot(5)[0]=0; z(2|5<<8,3); k.slot(5)[0]=st[0]^1ull<<40; z(2|5<<8,3); k.op(1|4<<8); u64 y=diff(k.slot(0),k.slot(4),st.size()); printf("state untouched by the refused orders: %lu different bits: %s\n",y,yes(y==0)); printf("frame counter %u -> %u: %s\n",before,k.w(10),yes(before==k.w(10)));
    bad+=cmp("frame after errors",0,k.play(inp(0)),o[0]); printf("frame counter %u\n",k.w(10)); k.steps(16*200000); k.op(1|4<<8); auto h=k.play(inp(1)); bad+=cmp("after a long wait",1,h,o[1]);
  } else if(op=="budget"){ // real time of a net game on this hardware: clk96 cycles from order to answer, everything included (order polling: 1 us in the engine, 8 cycles in the bench)
    u64 a=0,b=0; for(int f=0;f<6;f++){ bad+=cmp("budget",f,k.play(inp(f)),o[f]); a+=k.total; k.op(1|4<<8); b+=k.total; } printf("normal frame: run %.0f + save %.0f = %.0f clk96 cycles = %.3f ms; the original needs %.3f ms per frame: speed %.2f%%\n",a/6.,b/6.,(a+b)/6.,(a+b)/6./96e3,1609728/96e3,100*1609728.*6/(a+b));
    for(int D:{1,2,3,4}){ k.op(2|4<<8); u64 z=k.total; for(int i=0;i<D;i++){ k.play(inp(6+i),i<D-1); z+=k.total; if(i<D-1){ k.op(1|5<<8); z+=k.total; } } printf("rollback of %d frames (load + %d x run + %d x save): %lu clk96 cycles = %.3f ms\n",D,D,D-1,z,z/96e3); }
  } else if(op=="abort"){ // reset of the machine in the middle of a save or a load: the DDR3 port and the SDRAM must survive and the engine must work again
    Rng r(4); for(int i=0;i<N;i++){ int w=i&1?2:1; int at=r()%107000; k.order(w|6<<8,0); u64 c0=k.clk; while(k.clk-c0<(u64)at) k.half_step(); int kk=k.t->p_k; k.align(); bool full=i>>1&1; k.ww(0,0); k.t->rst=k.t->rst_d=1; k.t->sdram_rst=full; k.steps(8*(1+r()%40)); k.t->rst=k.t->rst_d=k.t->sdram_rst=0; k.seq=0; bool up=false; for(int j=0;j<100000&&!up;j++){ k.steps(16); up=k.w(0)==0x4E535043; }
      if(!up) fail("no mailbox after the reset"); for(int j=0;j<20000&&k.d.wl;j++) k.half_step(); if(k.d.wl) fail("write burst left open"); /* the other master can be in the middle of its own */ for(int j=0;j<3000000&&(k.t->sdram_init);j++) k.half_step(); k.enter(); k.op(2); char tag[80]; sprintf(tag,"%s reset in %s, step %d, +%d",full?"full":"game",w==1?"save":"load",kk,at); bad+=cmp(tag,0,k.play(inp(0)),o[0]); }
  } else if(op=="speed"){ // cycles of save and load for each DDR3 latency
    for(int l: {5,10,20,30,40,60,80,120,160,240}) for(double b: {0.0,0.25,0.5}){ k.d.lat=l; k.d.busy=b; k.d.gap=b/2; k.op(1|4<<8); u32 s=k.cycles; u64 st1=k.total; k.op(2|4<<8); printf("latency %3d waitrequest %.2f gaps %.3f: save %u load %u clk96 cycles (%.3f ms, %.3f ms); order to answer %lu / %lu\n",l,b,b/2,s,k.cycles,s/96e3,k.cycles/96e3,st1,k.total); u64 z=diff(k.slot(4),&st[0],st.size()); if(z) printf("state damaged %s\n",yes(false)); }
  } else fail("test?");
  if(!k.vshow()) bad++;
  printf("ROM output registers right after every order: %s\n",yes(!k.rombad));
  printf("frozen %lu cycles in total, refreshes by the engine %lu = %.1f per ms (8192 per 64 ms = 128 needed)\n",k.frozen_cycles,k.tm.k[1].n[1],k.tm.k[1].n[1]/(k.frozen_cycles/96e3));
  k.tm.show(); if(k.fr) printf("other traffic on the DDR3 port: %lu transactions, %lu wrong words: %s\n",k.frops,k.frbad,yes(k.frops>0&&!k.frbad));
  }catch(const std::exception&e){ printf("STOPPED: %s\n",e.what()); bad++; }catch(const char*e){ printf("STOPPED: %s\n",e); bad++; }
  printf("%s\n",bad?"FAILED":"PASSED"); return bad!=0; }
