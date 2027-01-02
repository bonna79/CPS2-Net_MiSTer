#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""apply.py <jtcores tree> <folder with core_ss.v and ss_map.vh> : puts the save engine in the MiSTer build of cores/cps2.
 Every edit must match exactly once, so it stops if the tree is not the expected commit."""
import sys,os,shutil,re,subprocess,hashlib
T,G=sys.argv[1:3]; here=os.path.dirname(os.path.abspath(__file__)); R=here+'/../rtl/'; D=T+'/cores/cps2/hdl'
for f in('ss_mem.v','ss_engine.v','ss_top.v','ss_ddrarb.v','ss_vid.v','ss_aud.v'): shutil.copy(R+f,D)
for f in('core_ss.v','ss_map.vh'): shutil.copy(G+'/'+f,D)
shutil.copy(R+'ss_emu_instance.vh',D)
for f in('microrom.mem','nanorom.mem'): shutil.copy(T+'/modules/fx68k/hdl/'+f,D)   # Quartus looks for them next to ss_mem.v
def edit(f,subs):
    p=T+'/'+f; s=open(p).read()
    for a,b in subs: assert s.count(a)==1,(f,a,s.count(a)); s=s.replace(a,b)
    open(p,'w').write(s)
M='modules/jtframe/target/mister/hdl/'
edit(M+'jtframe_emu.sv',[
 ('`include "jtframe_game_instance.v"','`include "ss_emu_instance.vh"'),
 ('jtframe_mister #(\n','// jtframe side of the DDR3 port, and signals that come from the SDRAM controller, now in cps2_ss_top\nwire fr_busy, fr_ready, fr_rd, fr_we, ss_sdram_init; wire [7:0] fr_burstcnt, fr_be; wire [28:0] fr_addr; wire [63:0] fr_din;\n\njtframe_mister #(\n'),
 ('    .DDRAM_BURSTCNT ( DDRAM_BURSTCNT ),\n    .DDRAM_ADDR     ( DDRAM_ADDR     ),\n    .DDRAM_BE       ( DDRAM_BE       ),\n    .DDRAM_WE       ( DDRAM_WE       ),\n    .DDRAM_BUSY     ( DDRAM_BUSY     ),\n    .DDRAM_DOUT_READY(DDRAM_DOUT_READY ),\n',
  '    .DDRAM_BURSTCNT ( fr_burstcnt    ),\n    .DDRAM_ADDR     ( fr_addr        ),\n    .DDRAM_BE       ( fr_be          ),\n    .DDRAM_WE       ( fr_we          ),\n    .DDRAM_BUSY     ( fr_busy        ),\n    .DDRAM_DOUT_READY(fr_ready       ),\n'),
 ('    .DDRAM_RD       ( DDRAM_RD       ),\n    .DDRAM_DIN      ( DDRAM_DIN      ),\n','    .DDRAM_RD       ( fr_rd          ),\n    .DDRAM_DIN      ( fr_din         ),\n    .ss_sdram_init  ( ss_sdram_init  ),\n'),
 ('''    .SDRAM_DQ       ( SDRAM_DQ       ),
    .SDRAM_A        ( SDRAM_A        ),
    .SDRAM_DQML     ( SDRAM_DQML     ),
    .SDRAM_DQMH     ( SDRAM_DQMH     ),
    .SDRAM_nWE      ( SDRAM_nWE      ),
    .SDRAM_nCAS     ( SDRAM_nCAS     ),
    .SDRAM_nRAS     ( SDRAM_nRAS     ),
    .SDRAM_nCS      ( SDRAM_nCS      ),
    .SDRAM_BA       ( SDRAM_BA       ),
    .SDRAM_CKE      ( SDRAM_CKE      ),
''','    // SDRAM pins: driven by cps2_ss_top\n')])
s=open(T+'/'+M+'jtframe_emu.sv').read()                                      # outputs of the old controller that nothing uses any more
for a in('ba_dst','ba_dok','ba_rdy','ba_ack','prog_ack','prog_dst','prog_dok','sdram_dout'):
    s,k=re.subn(r'(\n    \.%s\s*\()\s*%s\s*\),'%(a,a),r'\1 ),',s); assert k==1,(a,k)
open(T+'/'+M+'jtframe_emu.sv','w').write(s)
edit(M+'jtframe_mister.sv',[
 ('    output              prog_rdy,\n','    input               prog_rdy,      // from cps2_ss_top\n    input               ss_sdram_init,\n'),
 ('    .prog_rdy   ( prog_rdy      ),\n','    .prog_rdy   (               ),\n    .ss_sdram_init( ss_sdram_init ),\n')])
s=open(T+'/modules/jtframe/hdl/jtframe_board.v').read()
i=s.index('`ifdef JTFRAME_PXLCLK\n    jtframe_pxlcen u_pxlcen('); j=s.index('`endif',i)+7; s=s[:i]+'// pixel clock enables: generated in cps2_ss_top, they are part of the saved state\n'+s[j:]
i=s.index('jtframe_board_sdram #('); j=s.index(');\n',i)+3
s=s[:i]+'''// the SDRAM controller is in cps2_ss_top, together with the game
assign sdram_init = ss_sdram_init;
assign {bax_rdy, bax_ack, ba_dok, bax_dst, prog_rdy, prog_dst, prog_dok, prog_ack, sdram_dout} = 0;
assign {SDRAM_A, SDRAM_DQML, SDRAM_DQMH, SDRAM_nWE, SDRAM_nCAS, SDRAM_nRAS, SDRAM_nCS, SDRAM_BA, SDRAM_CKE} = 0;
assign SDRAM_DQ = 16'hzzzz;
'''+s[j:]
a='    output              sdram_init,\n'; assert s.count(a)==1; s=s.replace(a,a+'    input               ss_sdram_init,\n')
for a,b in (('    output              game_rst,\n','    output              game_rst,\n    output              game_rst_d,\n'),('    .game_rst   ( game_rst      ),\n','    .game_rst   ( game_rst      ),\n    .game_rst_d ( game_rst_d    ),\n')): assert s.count(a)==1,a; s=s.replace(a,b)
open(T+'/modules/jtframe/hdl/jtframe_board.v','w').write(s)
# value of the game reset one edge earlier: cps2_ss_top gates it before its own register
edit('modules/jtframe/hdl/jtframe_reset.v',[('    output  reg game_rst,\n','    output  reg game_rst,\n    output      game_rst_d,\n'),('loaded=0, busy_l=0;\n','loaded=0, busy_l=0;\n\nassign game_rst_d = rst_rom_sync | game_rst_cnt[0];\n')])
edit(M+'jtframe_mister.sv',[('    output          game_rst,\n','    output          game_rst,\n    output          game_rst_d,\n'),('    .game_rst       ( game_rst        ),\n','    .game_rst       ( game_rst        ),\n    .game_rst_d     ( game_rst_d      ),\n')])
edit(M+'jtframe_emu.sv',[('wire game_rst, game_service','wire game_rst, game_rst_d, game_service'),('    .game_rst       ( game_rst       ),\n','    .game_rst       ( game_rst       ),\n    .game_rst_d     ( game_rst_d     ),\n')])
edit('cores/cps2/cfg/files.yaml',[('cps2:\n','cps2:\n  - get:\n    - core_ss.v\n    - ss_mem.v\n    - ss_engine.v\n    - ss_top.v\n    - ss_ddrarb.v\n    - ss_vid.v\n    - ss_aud.v\n')])
p=T+'/'+M+'sys/f2sdram_safe_terminator.sv'; assert hashlib.md5(open(p,'rb').read()).hexdigest()=='7f4bb6cb5987073fe44f5ecf0f6a1d8d','f2sdram_safe_terminator.sv is another version'
shutil.copy(R+'f2sdram_safe_terminator.sv',p)                                # a reset in the middle of a write burst left the DDR3 port dead until the power went off
subprocess.run([sys.executable,'-I',here+'/dwnld.py',T+'/'+M+'jtframe_mister_dwnld.v'],check=True)
open(T+'/modules/jtframe/target/mister/syn/sdram_clk96.sdc','a').write('\n'+open(G+'/ss_core.sdc').read()+open(here+'/fit_margin.sdc').read())
print('applied')
