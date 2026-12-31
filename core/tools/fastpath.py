#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""fastpath.py <core_ss.v> : shorter way from the SDRAM data to the two large caches, for timing. Same function, only the order of the logic changes.
 Before: data -> mux of the cache line -> mux of the save engine -> memory. After: the engine's data takes the place of the old line, which is not late:
 data -> mux of the cache line -> memory. Every match must be found exactly once. Run it on the output of instrument.py"""
import sys,re
p=sys.argv[1]; s=open(p).read()
def one(rx,t):
    m=re.findall(rx,t,re.S); assert len(m)==1,(rx,len(m)); return m[0]
for k in ('3','4'):
    c='u_game_u_bank0_u_slot%s_genblk1_u_large_cache_'%k; o='fp%s_'%k
    t=one(r'assign %snx_fill_data\s*= %sfill_write\s*\? (\w+) : %sfill_data ;'%(c,c,c),s)
    sel=[one(r'assign %s\[%d:%d\] = (\w+) \? sdram_dq : %sfill_data \[%d:%d\];'%(t,16*i+15,16*i,c,16*i+15,16*i),s) for i in range(4)]
    m=re.search(r'  ss_sdp #\(\n    \.AW\(32\'d(\d+)\),\n    \.DW\(32\'d64\)\n  \) %su_ram_u_ss  \(.*?\n  \);\n'%c,s,re.S); assert m
    b=m.group(0); a=one(r"\.DW\(32'd64\)",b); n=b.replace(a,a+',\n    .DIRECT(1)').replace('.d(%snx_fill_data )'%c,'.d(%sd)'%o); assert n.count(o+'d')==1 and '.ss_mode(ss_mode)' in b and '.ss_d(ss_wdat)' in b
    w='  (* keep *) wire [63:0] %sold = ss_mode ? ss_wdat : %sfill_data ;\n  (* keep *) wire [3:0] %ssel = {4{%sfill_write & ~ss_mode}} & {%s};\n  wire [63:0] %sd = {'%(o,c,o,c,','.join(sel[::-1]),o)
    w+=','.join('%ssel[%d] ? sdram_dq : %sold[%d:%d]'%(o,i,o,16*i+15,16*i) for i in (3,2,1,0))+'};\n'
    s=s.replace(b,w+n)
open(p,'w').write(s); print('fastpath: 2 caches')
