#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""prep.py <jtcores checkout> <generated folder with jtcps2_game_sdram.v, *.hex...> <sv2v> <macros file> <work dir>
 RTL of the core (game + SDRAM controller) -> one Verilog file, ready for Yosys. Nothing is copied by hand: every edit
 is a text substitution that must match exactly the expected number of times."""
import re,subprocess,sys,os
JT,GEN,SV2V,MAC,W=sys.argv[1:6]; here=os.path.dirname(os.path.abspath(__file__)); rtl=here+'/../rtl/'
D=[l.strip() for l in open(MAC) if l.strip()]
files=[l.strip() for l in open(W+'/files.txt') if l.strip()]
drop=('jtframe_dual_ram.v','jtframe_ram.v','jtframe_rpwp_ram.v','jtdsp16_ram.v')      # replaced by ss_wrappers.v
keep=[f for f in files if os.path.basename(f) not in drop]
assert len(files)-len(keep)==len(drop),(len(files),len(keep))
src=''.join(open(f).read() if False else '' for f in keep)
inc=['-I'+JT+'/cores/cps2/hdl','-I'+JT+'/modules/jtframe/hdl/inc','-I'+GEN]
r=subprocess.run([SV2V,'--top=cps2_wrap']+['-D'+d for d in D]+inc+[rtl+'cps2_wrap.v',rtl+'ss_dualram_shell.v']+keep,capture_output=True,text=True)
if r.returncode: sys.exit(r.stderr[-3000:])
s='\n'+r.stdout
def sub(pat,rep,n,flags=re.S):
    global s; s,k=re.subn(pat,rep,s,flags=flags); assert k==n,(pat,k)
def cut(name):                                   # remove one module
    global s; s,k=re.subn(r'\nmodule %s[ (;].*?\nendmodule'%re.escape(name),'',s,flags=re.S); assert k==1,(name,k)
for m in('jt9346_dual_ram','jtdsp16_dualport','uRom','nanoRom'): cut(m)
# priority loop -> lowest set bit (same function, accepted by Yosys)
sub(r'for \(j = 0; \(j < SW\) && \(acthot == 0\); j = j \+ 1\)\s*if \(active\[j\]\)\s*acthot\[j\] = 1;',"acthot = active & (~active + 1'b1);",1)
# SDRAM controller: its pin registers move out to ss_top.v, where the save engine can also drive them. The controller gives
# the values of the next cycle; the data input register is there too
m=re.search(r'\nmodule jtframe_sdram64 ?\(.*?\nendmodule',s,re.S); c0=c=m[0]
def cs(pat,rep,n=1):
    global c; c,k=re.subn(pat,rep,c,flags=re.S); assert k==n,(pat,k)
cs(r'inout \[15:0\] sdram_dq;','input [15:0] sdram_dq; output [15:0] sdram_din; output sdram_oe;'); cs(r'(\(.*?)sdram_dq,',r'\1sdram_dq, sdram_din, sdram_oe,')
cs(r'output reg \[12:0\] sdram_a;','output [12:0] sdram_a;'); cs(r'output reg \[1:0\] sdram_ba;','output [1:0] sdram_ba;')
cs(r'reg \[15:0\] dq_pad;\s*assign sdram_dq = dq_pad;','')
cs(r'always @\(posedge clk_dq\) dout <= sdram_dq;','always @(*) dout = sdram_dq;')
cs(r'reg \[3:0\] cmd;','') if 'reg [3:0] cmd;' in c else None
cs(r'\n\s*cmd <= next_cmd;',''); cs(r'\n\s*sdram_ba <= next_ba;',''); cs(r'\n\s*sdram_a\[10:0\] <= next_a\[10:0\];','')
cs(r'\n\s*dq_pad <= \(wr_cycle \? \(prog_en \? prog_din : din\) : 16\'hzzzz\);','')
cs(r'if \(MISTER\)\s*sdram_a\[12:11\] <= a_hi;\s*else begin\s*sdram_a\[12:11\] <= next_a\[12:11\];\s*dqm <= \(wr_cycle \? mask_mux : 2\'d0\);\s*end','')
cs(r'assign \{sdram_ncs, sdram_nras, sdram_ncas, sdram_nwe\} = cmd;',"assign {sdram_ncs, sdram_nras, sdram_ncas, sdram_nwe} = next_cmd; assign sdram_ba = next_ba; assign sdram_a = {MISTER ? a_hi : next_a[12:11], next_a[10:0]}; assign sdram_din = prog_en ? prog_din : din; assign sdram_oe = wr_cycle;")
cs(r'assign \{sdram_dqmh, sdram_dqml\} = \(MISTER \? sdram_a\[12:11\] : dqm\);',"assign {sdram_dqmh, sdram_dqml} = wr_cycle ? mask_mux : 2'd0;")
# commands of the save engine enter with the branch of the power-up sequence, the first of the priority chain. The bank commands arrive last and are the
# slowest signals of the design: a multiplexer after them (first version, in ss_top.v) added a level and missed 96 MHz
cs(r'(\(.*?)sdram_dq,',r'\1eng_sel, eng_cmd, eng_a, sdram_dq,'); cs(r'input \[15:0\] sdram_dq;','input eng_sel; input [3:0] eng_cmd; input [12:0] eng_a; input [15:0] sdram_dq; wire init_x = init | eng_sel; wire [3:0] first_cmd = eng_sel ? eng_cmd : init_cmd; wire [12:0] first_a = eng_sel ? eng_a : init_a;')
cs(r"= \(init \? \{2'd0, init_cmd, init_a\}","= (init_x ? {2'd0, first_cmd, first_a}")
cs(r'assign oth_act = \(init \? init_cmd == CMD_ACTIVE','assign oth_act = (init_x ? eng_sel | (init_cmd == CMD_ACTIVE)'); cs(r'assign oth_a = \(init \? init_a\[12:11\]','assign oth_a = (init_x ? first_a[12:11]')
cs(r'assign a_hi = \(\(init \|','assign a_hi = ((init_x |')
s=s.replace(c0,c)
m=re.search(r'\nmodule jtframe_board_sdram ?\(.*?\nendmodule',s,re.S); c0=c=m[0]
cs(r'inout \[15:0\] sdram_dq;','input [15:0] sdram_dq; output [15:0] sdram_din; output sdram_oe;'); cs(r'(\(.*?)sdram_dq,',r'\1sdram_dq, sdram_din, sdram_oe,')
cs(r'(\(.*?)sdram_dq,',r'\1eng_sel, eng_cmd, eng_a, sdram_dq,'); cs(r'input \[15:0\] sdram_dq;','input eng_sel; input [3:0] eng_cmd; input [12:0] eng_a; input [15:0] sdram_dq;')
cs(r'\.sdram_dq\(sdram_dq\),','.eng_sel(eng_sel), .eng_cmd(eng_cmd), .eng_a(eng_a), .sdram_dq(sdram_dq), .sdram_din(sdram_din), .sdram_oe(sdram_oe),')
s=s.replace(c0,c)
m=re.search(r'\nmodule cps2_wrap ?\(.*?\nendmodule',s,re.S); c0=c=m[0]
cs(r'\.sdram_dq\(sdram_dq\),','.eng_sel(eng_sel), .eng_cmd(eng_cmd), .eng_a(eng_a), .sdram_dq(sdram_dq), .sdram_din(sdram_din), .sdram_oe(sdram_oe),')
s=s.replace(c0,c)
s=re.sub(r'\$(finish|stop)(\([^)]*\))?;',';',s)
open(W+'/core.v','w').write(s); print('core.v',len(s.splitlines()),'lines')
