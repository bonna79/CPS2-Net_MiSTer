#!/usr/bin/env python3
"""Adds save/load access to every register and writable memory of the flat core. GPL-3.0-or-later
 usage: instrument.py plain.json tmp.json map.json   -> then yosys writes tmp.v -> instrument.py --text tmp.v map.json out.v
 The clocks of the core are stopped with clock gates, so nothing here holds a register. While ss_mode=1 every clock pulse moves
 the registers 32 bits along the chain of their clock (ss_si96 -> ... -> ss_so96, ss_si48 -> ... -> ss_so48).
 Negative edge registers are not in the chains: they are functions of positive edge registers and are right again half a
 cycle after the last pulse (checked here: their inputs may only depend on positive edge registers and ports)."""
import json,sys,re,collections
g2=lambda p,x:int(p[x],2)
RAMS={ # name fragment -> (group, first bit). A group is a set of memories read and written together as one 64-bit word
 'gen_vram[0].u_ram.u_lo':(0,0),'gen_vram[0].u_ram.u_hi':(0,8),'gen_vram[1].u_ram.u_lo':(0,16),'gen_vram[1].u_ram.u_hi':(0,24),
 'gen_vram[2].u_ram.u_lo':(0,32),'gen_vram[2].u_ram.u_hi':(0,40),'u_dma.u_pal_ram':(0,48),
 'u_objram.u_attr.u_lo':(1,0),'u_objram.u_attr.u_hi':(1,8),'u_objram.u_code.u_lo':(1,16),'u_objram.u_code.u_hi':(1,24),
 'u_objram.u_x.u_ram.u_lo':(1,32),'u_objram.u_x.u_ram.u_hi':(1,40),'u_objram.u_y.u_ram.u_lo':(1,48),'u_objram.u_y.u_ram.u_hi':(1,56),
 'u_bram_score.u_lo':(2,0),'u_bram_score.u_hi':(2,8),'u_dsp16.u_ram':(2,16),'u_jt9346.u_ram':(2,32),
 'u_scroll.u_line1':(3,0),'u_scroll.u_line2':(3,11),'u_scroll.u_line3':(3,22),'u_obj.u_line':(3,33),'u_dma.u_tile_cache':(3,45),
 'u_slot3.genblk1.u_large_cache.u_ram':(4,0),
 'u_slot4.genblk1.u_large_cache.u_ram':(5,0),
 'u_slot3.genblk1.u_large_cache.gen_tag_ram':(6,0),'u_slot4.genblk1.u_large_cache.gen_tag_ram':(6,13),
 'u_sound.u_z80ram':(7,0) }                              # group 7 is on clk48, the others on clk
GROUPS=8
if sys.argv[1]!='--text':
    src,dst,rep=sys.argv[1:4]
    J=json.load(open(src)); M=J['modules']['cps2_wrap']; C=M['cells']; P=M['ports']; N=M['netnames']
    nxt=2+max([b for v in N.values() for b in v['bits'] if isinstance(b,int)]+[b for c in C.values() for bb in c['connections'].values() for b in bb if isinstance(b,int)])
    def new(n):
        global nxt; r=list(range(nxt,nxt+n)); nxt+=n; return r
    def port(n,w,d):
        b=new(w); P[n]={'direction':d,'bits':b}; N[n]={'hide_name':0,'bits':b,'attributes':{}}; return b
    def net(n,bits): N[n]={'hide_name':0,'bits':bits,'attributes':{}}
    clk={P[n]['bits'][0]:n for n in('clk','clk24','clk48')}
    mode=port('ss_mode',1,'input')
    port('ss_si96',32,'input'); port('ss_so96',32,'output'); port('ss_si48',32,'input'); port('ss_so48',32,'output')
    addr=port('ss_addr',15,'input'); wdat=port('ss_wdat',64,'input'); we=port('ss_we',GROUPS,'input'); rea=port('ss_rea',GROUPS,'input'); reb=port('ss_reb',GROUPS,'input')
    rom=port('ss_rom',2,'input'); port('ss_rsel',4,'input'); port('ss_rdat',64,'output')
    # checks written in the wrappers
    for n,c in list(C.items()):
        if c['type']=='ss_sameclk': assert c['connections']['a']==c['connections']['b'],n; del C[n]
        elif c['type']=='ss_constant0': assert c['connections']['a']==['0'],n; del C[n]
    used=collections.Counter(b for c in C.values() for q,bb in c['connections'].items() if c['port_directions'][q]=='input' for b in bb if isinstance(b,int))
    for p in P.values():
        if p['direction']=='output': used.update(b for b in p['bits'] if isinstance(b,int))
    best={}
    for nm,v in N.items():
        if v.get('hide_name'): continue
        for i,b in enumerate(v['bits']):
            if b not in best or len(nm)<len(best[b][0]): best[b]=(nm,i)
    init={}
    for v in N.values():
        z=v.get('attributes',{}).get('init')
        if z:
            for b,q in zip(v['bits'],reversed(z)):
                if q in '01': init[b]=q
    ffs={}; chains=collections.OrderedDict((k,[]) for k in('clk','clk48')); neg=[]
    for n,c in list(C.items()):
        t=c['type']
        if t in('$dff','$dffe','$sdff','$sdffe','$sdffce','$adff','$adffe'):
            p=c['parameters']; x=c['connections']; k='SSFF_%d'%len(ffs)
            info={'t':t,'w':len(x['Q']),'clk':clk[x['CLK'][0]],'pol':g2(p,'CLK_POLARITY')}
            for q in('EN','SRST','ARST'):
                if q in x: info[q]=g2(p,q+'_POLARITY')
            if 'SRST' in x: info['rv']=p['SRST_VALUE']
            if 'ARST' in x: info['rv']=p['ARST_VALUE']
            info['names']=['%s[%d]'%best[b] if b in best else '?' for b in x['Q']]
            if any(b in init for b in x['Q']): info['init']=''.join(reversed([init.get(b,'0') for b in x['Q']]))
            if not info['pol']: neg.append((k,x))
            else: chains[info['clk']].append(k)
            ffs[k]=info; del C[n]
            C[n]={'hide_name':1,'type':k,'parameters':{},'attributes':{},'port_directions':{q:'output' if q=='Q' else 'input' for q in x},'connections':x}
        elif 'ff' in t or 'latch' in t or t=='$sr': raise SystemExit('unsupported '+n+t)
        elif t=='$mem_v2' and g2(c['parameters'],'WR_PORTS'): raise SystemExit('memory left outside the engine: '+c['parameters']['MEMID'])
    drv={}
    for n,c in C.items():
        for q,bb in c['connections'].items():
            if c['port_directions'][q]=='output':
                for b in bb: drv[b]=(n,c)
    for k,x in neg:                                                     # cone of the negative edge registers
        seen=set(); todo=[b for q in x if q not in('Q','CLK') for b in x[q] if isinstance(b,int)]; srcs=set()
        while todo:
            b=todo.pop()
            if b in seen: continue
            seen.add(b)
            if b not in drv: srcs.add(best.get(b,('port',0))[0]); continue
            n,c=drv[b]
            if c['type'] in ffs:
                assert ffs[c['type']]['pol'],('negative edge register depends on another one',k); srcs.add(ffs[c['type']]['names'][0]+' @'+ffs[c['type']]['clk']); continue
            assert not c['type'].startswith('ss_'),(k,'depends on a memory')
            todo+=[z for q,bb in c['connections'].items() if c['port_directions'][q]=='input' for z in bb if isinstance(z,int)]
        ffs[k]['cone']=sorted(srcs); print('negedge',ffs[k]['clk'],ffs[k]['names'],'<-',sorted(srcs))
    R={'ffs':ffs,'chains':[],'rams':[],'roms':[],'groups':GROUPS}
    seen=set(); i=0; cover=collections.defaultdict(int)
    for n,c in list(C.items()):
        t=c['type']
        if t not in('ss_tdp','ss_sdp','ss_spr','ss_prom','ss_rom'): continue
        x=c['connections']; d=c['port_directions']; p=c['parameters']; dom=clk[x['clk'][0]]
        def pin(q,b,di='input'): x[q]=b; d[q]=di
        pin('ss_mode',mode)
        if t in('ss_prom','ss_rom'):
            pin('ss_rom',[rom[0 if dom=='clk' else 1]]); R['roms'].append({'name':n,'clk':dom,'width':len(x['q'])}); continue
        f=[q for q in RAMS if q in n]; assert len(f)==1,(n,f); seen.add(f[0]); g,lo=RAMS[f[0]]
        dw=g2(p,'DW'); aw=g2(p,'AW'); assert (dom=='clk48')==(g==GROUPS-1),(n,dom)
        assert not cover[g]>>lo&((1<<dw)-1); cover[g]|=((1<<dw)-1)<<lo
        two=t!='ss_spr'
        pin('ss_a',addr[:aw]); pin('ss_d',wdat[lo:lo+dw]); pin('ss_we',[we[g]])
        r={'idx':i,'name':n,'type':t,'group':g,'lo':lo,'dw':dw,'aw':aw}
        if t=='ss_tdp':
            r['a'],r['b']=[any(used[b] for b in x['q%d'%z]) for z in(0,1)]; pin('ss_re0',[rea[g]]); pin('ss_re1',[reb[g]])
            r['wa'],r['wb']=[x['we%d'%z]!=['0'] for z in(0,1)]
            # contents are read through port 0 when the core uses its output, else through port 1
            r['rd']='a' if r['a'] or not r['b'] else 'b'; net('ssqa_%d'%i,x['q0']); net('ssqb_%d'%i,x['q1'])
            # port A never read and port B never written: one write port + one read port, half the blocks for wide memories
            if not r['a'] and not r['wb'] or not r['b'] and not r['wa']:
                s=(0,1) if not r['a'] and not r['wb'] else (1,0); c['type']=t='ss_sdp'; r['type']=t
                y={'clk':x['clk'],'wa':x['a%d'%s[0]],'d':x['d%d'%s[0]],'we':x['we%d'%s[0]],'ra':x['a%d'%s[1]],'q':x['q%d'%s[1]],'ss_mode':mode,'ss_a':x['ss_a'],'ss_d':x['ss_d'],'ss_we':x['ss_we'],'ss_re':[reb[g]]}
                c['connections']=y; c['port_directions']={q:'output' if q=='q' else 'input' for q in y}; r['a']=False; r['b']=True; r['rd']='b'; net('ssqb_%d'%i,y['q'])
                del N['ssqa_%d'%i]
        else:
            if t=='ss_sdp': pin('ss_re',[reb[g]]); r['a'],r['b'],r['rd']=False,True,'b'; net('ssqb_%d'%i,x['q'])
            else: pin('ss_re',[rea[g]]); r['a'],r['b'],r['rd']=True,False,'a'; net('ssqa_%d'%i,x['q'])
        R['rams'].append(r); i+=1
    assert seen==set(RAMS),set(RAMS)-seen
    for ci,key in enumerate(chains):
        nb=sum(ffs[q]['w'] for q in chains[key]); w=(nb+31)//32; w+=w&1        # whole 64-bit words
        R['chains'].append({'clk':key,'bits':nb,'words':w,'ff':chains[key],'map':[z for q in chains[key] for z in ffs[q]['names']]})
    json.dump(J,open(dst,'w')); json.dump(R,open(rep,'w'))
    print('registers',[(r['clk'],r['bits'],r['words']) for r in R['chains']],'negedge',sum(f['w'] for f in ffs.values() if not f['pol']))
    for r in R['rams']: print('ram g%d.%-2d %-7s %3dx%-6d a=%d b=%d %s'%(r['group'],r['lo'],r['type'],r['dw'],1<<r['aw'],r['a'],r['b'],r['name']))
    for r in R['roms']: print('rom',r)
else:
    s=open(sys.argv[2]).read(); R=json.load(open(sys.argv[3])); F=R['ffs']; conn={}
    def grab(m):
        body=m[2]; c={}; i=0
        for q in re.finditer(r'\.(\w+)\(',body):
            if q.start()<i: continue
            d=1; j=q.end()
            while d: d+={'(':1,')':-1}.get(body[j],0); j+=1
            c[q[1]]=body[q.end():j-1]; i=j
        conn[m[1]]=c; return ''
    s=re.sub(r'^  (SSFF_\d+) .*?\((\n.*?)^  \);\n',grab,s,flags=re.S|re.M); assert len(conn)==len(F),(len(conn),len(F))
    A=[]
    def func(k):                                                        # what the register does in normal operation
        f=F[k]; c=conn[k]; q='q_'+k; w=f['w']; n=lambda x: ('' if f[x] else '!')+'('+c[x]+')'
        rv="%d'b%s"%(w,f['rv'].replace('x','0')) if 'rv' in f else ''
        d='%s <= %s;'%(q,c['D']); t=f['t']
        if t in('$dffe','$adffe'): d='if(%s) %s'%(n('EN'),d)
        if t=='$sdff': d='if(%s) %s <= %s; else %s'%(n('SRST'),q,rv,d)
        if t=='$sdffe': d='if(%s) %s <= %s; else if(%s) %s'%(n('SRST'),q,rv,n('EN'),d)
        if t=='$sdffce': d='if(%s) begin if(%s) %s <= %s; else %s end'%(n('EN'),n('SRST'),q,rv,d)
        return d,rv
    for k,f in F.items(): A.append('reg [%d:0] q_%s; assign %s = q_%s;'%(f['w']-1,k,conn[k]['Q'],k)+(" initial q_%s = %d'b%s;"%(k,f['w'],f['init']) if 'init' in f else ''))
    for k,f in F.items():
        if f['pol']: continue
        d,rv=func(k); ar=''
        if 'ARST' in f: A.append('wire ar_%s = %s(%s) & !ss_mode;'%(k,'' if f['ARST'] else '!',conn[k]['ARST'])); ar=', posedge ar_%s'%k; d='if(ar_%s) q_%s <= %s; else %s'%(k,k,rv,d)
        A.append('always @(negedge %s%s) %s'%(f['clk'],ar,d))
    for ch in R['chains']:
        n='96' if ch['clk']=='clk' else '48'; tot=ch['words']*32; pad=tot-ch['bits']; src=[('q_'+k,F[k]['w']) for k in ch['ff']]
        if pad: src.append(('q_pad'+n,pad)); A.append('reg [%d:0] q_pad%s;'%(pad-1,n))
        bits=[(e,i) for e,w in src for i in range(w)]+[('ss_si'+n,i) for i in range(32)]
        def sl(a,m):
            o=[];i=a
            while i<a+m:
                e,b=bits[i]; j=i
                while j+1<a+m and bits[j+1]==(e,b+j+1-i): j+=1
                o.append('%s[%d:%d]'%(e,b+j-i,b)); i=j+1
            return '{'+','.join(reversed(o))+'}'
        pos=0
        for k in ch['ff']:
            f=F[k]; d,rv=func(k); sh='q_%s <= %s;'%(k,sl(pos+32,f['w']))
            if 'ARST' in f:
                A.append('wire ar_%s = %s(%s) & !ss_mode;'%(k,'' if f['ARST'] else '!',conn[k]['ARST']))
                A.append('always @(posedge %s, posedge ar_%s) if(ar_%s) q_%s <= %s; else if(ss_mode) %s else begin %s end'%(ch['clk'],k,k,k,rv,sh,d))
            else: A.append('always @(posedge %s) if(ss_mode) %s else begin %s end'%(ch['clk'],sh,d))
            pos+=f['w']
        if pad: A.append('always @(posedge %s) if(ss_mode) q_pad%s <= %s;'%(ch['clk'],n,sl(pos+32,pad)))
        A.append('assign ss_so%s = %s;'%(n,sl(0,32)))
    # read multiplexer: rsel = {group, port}. Port 0/1 = output registers of port A/B
    A.append('reg [63:0] ss_mx; assign ss_rdat = ss_mx;\nalways @(*) begin ss_mx = 64\'d0; case(ss_rsel)')
    for g in range(R['groups']):
        for pi,pn in enumerate('ab'):
            # a memory without that port shows its other output, so image a always holds the contents that were read
            t=["ss_mx[%d:%d] = ssq%s_%d;"%(r['lo']+r['dw']-1,r['lo'],pn if r[pn] else 'ab'[1-pi],r['idx']) for r in R['rams'] if r['group']==g]
            if t: A.append("4'd%d: begin %s end"%(2*g+pi,' '.join(t)))
    A.append('default:; endcase end')
    # plain names: Quartus 20.1 stops with an internal error (sgn_utility.cpp 4893) on instance names with brackets inside
    esc={}; taken=set(re.findall(r'\b\w+\b',re.sub(r'\\\S+ ','',s)))
    def plain(m):
        if m[1] not in esc:
            b=n=re.sub(r'\W+','_',m[1]).strip('_') ; k=0
            if n[0].isdigit(): b=n='n'+n
            while n in taken: k+=1; n='%s_%d'%(b,k)
            taken.add(n); esc[m[1]]=n
        return esc[m[1]]+' '
    s=re.sub(r'\\(\S+) ',plain,s); A=[re.sub(r'\\(\S+) ',plain,a) for a in A]
    s=s.replace('module cps2_wrap(','module cps2_core_ss(',1); i=s.rindex('endmodule')
    open(sys.argv[4],'w').write('// generated by tools/instrument.py from jtcores, GPL-3.0-or-later. Do not edit\n'+s[:i]+'\n'.join(A)+'\n'+s[i:])
    # constants for the engine: per group depth and which port the contents are read through
    with open(sys.argv[4].replace('core_ss.v','ss_map.vh'),'w') as f:
        f.write('localparam N96=%d, N48=%d; // 32-bit words in each chain\n'%(R['chains'][0]['words'],R['chains'][1]['words']))
        import zlib
        ident='\n'.join([z for c in R['chains'] for z in c['map']]+['%s %d %d %d %d'%(r['name'],r['group'],r['lo'],r['dw'],r['aw']) for r in R['rams']])
        f.write("localparam [31:0] MAPID = 32'h%08x; // CRC-32 of the list of registers and memories: a state only fits the netlist that wrote it\n"%zlib.crc32(ident.encode()))
        for g in range(R['groups']): f.write('// group %d: depth 2^%d\n'%(g,max(r['aw'] for r in R['rams'] if r['group']==g)))
        f.write('localparam [%d:0] LOGD = {%s}; // log2 of the depth of each group\n'%(4*R['groups']-1,','.join("4'd%d"%max(r['aw'] for r in R['rams'] if r['group']==g) for g in reversed(range(R['groups'])))))
    # timing exceptions of the original project that name registers of the core (sys_top.sdc: VU meter, a debug display)
    def regs(pat): return ['q_'+k for k,f in F.items() if any(re.search(pat,n) for n in f['names'])]
    fr=regs(r'^snd_(left|right)\['); assert fr
    with open(sys.argv[4].replace('core_ss.v','ss_core.sdc'),'w') as f:
        f.write('# generated by tools/instrument.py\n# VU meter (debug display): the exception of sys_top.sdc for jtframe_rcmix|mixed, with the names of the flat core\n')
        f.write('set_false_path -from [get_keepers {*u_game|ha[*] %s}] -to [get_keepers {*|jtframe_vumeter:vumeter|ml[*] *|jtframe_vumeter:vumeter|mr[*] *|jtframe_vumeter:vumeter|l2r2[*]}]\n'%' '.join('*u_core|%s[*]'%q for q in fr))
        f.write("""# ss_mode only changes while the clocks of the core are stopped, 4 cycles or more before or after any of their edges
set_multicycle_path -from [get_keepers {*u_engine|ss_mode}] -setup 3
set_multicycle_path -from [get_keepers {*u_engine|ss_mode}] -hold 2
""")
