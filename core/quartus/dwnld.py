#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""dwnld.py <jtframe_mister_dwnld.v> : the copy of the ROM from the DDR3 to the SDRAM must always end. It used to wait for ever when one word
 of data came while the port was busy, or got lost. Every edit must match exactly once."""
import sys
p=sys.argv[1]; s=open(p).read()
def r(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a); s=s.replace(a,b)
r('reg [26:0] ddr_len;\n','''reg [26:0] ddr_len;
// CPS2-Net: a read that gets no data for 1.4 ms is given again; after 63 in a row the download ends with the game still in reset (ioctl_rom stays
// high), so that the ARM does not wait for ever and can load the core again
reg        ddr_fail;
reg [ 5:0] retry;
reg [16:0] quiet;
''')
r('        ioctl_cart  <= 0;\n    end else begin\n        last_dwn ','        ioctl_cart  <= 0;\n        ddr_fail    <= 0;\n    end else begin\n        last_dwn ')
r('            ioctl_rom <= is_rom;\n            wr_latch  <= 0;\n','            ioctl_rom <= is_rom;\n            wr_latch  <= 0;\n            ddr_fail  <= 0;\n')
r('if( !hps_download && last_dwn && ioctl_rom ) begin','if( !hps_download && last_dwn && ioctl_rom && !ddr_fail ) begin')
r('''(ddr_dwn && dump_cnt >= ddr_len)) begin
            ioctl_rom  <= 0;
            ddr_dwn    <= 0;
        end
''','''(ddr_dwn && dump_cnt >= ddr_len)) begin
            if( !ddr_fail ) ioctl_rom  <= 0;
            ddr_dwn    <= 0;
        end else if( ddr_dwn && &retry ) begin
            ddr_fail   <= 1;
            ddr_dwn    <= 0;
        end
''')
i=s.index('reg [PW-1:0] ddram_page;'); j=s.index('reg [ 1:0] st;')
s=s[:i]+'''reg [PW-1:0] ddram_page;
reg          ddram_wait, ddram_acc;     // burst open, read accepted

assign ddram_burstcnt = 8'h1 << BW; // 128*8=1024
assign ddram_addr = { 4'd3, ddram_page, {BW{1'b0}} };
// CPS2-Net: the data comes whether the port is busy or not. It used to be counted only when it was not busy: one lost word and the download never ended
assign buffer_we  = ddram_acc && ddram_dout_ready;

wire cnt_over = &ddram_cnt;

always @(posedge clk, posedge rst) begin
    if( rst ) begin
        ddram_cnt  <= 0;
        ddram_page <= 0;
        ddram_wait <= 0;
        ddram_acc  <= 0;
        ddram_rd   <= 0;
        tx_start   <= 0;
        quiet      <= 0;
        retry      <= 0;
    end else if( !ddr_dwn && !ddram_acc ) begin
        ddram_rd   <= 0;
        ddram_wait <= 0;
        tx_start   <= 0;
        quiet      <= 0;
        retry      <= 0;
    end else begin                      // a burst that has started must end
        tx_start <= 0;
        if( !ddram_wait ) begin
            ddram_cnt <= 0;
            quiet     <= 0;
            if( tx_done && !tx_start ) begin
                ddram_rd   <= 1;
                ddram_wait <= 1;
                ddram_acc  <= 0;
            end
        end else begin
            quiet <= quiet + 1'd1;
            if( ddram_rd && !ddram_busy ) begin
                ddram_rd  <= 0;
                ddram_acc <= 1;
                quiet     <= 0;
            end
            if( buffer_we ) begin
                ddram_cnt <= ddram_cnt + 1'b1;
                quiet     <= 0;
                if( cnt_over ) begin
                    ddram_wait <= 0;
                    ddram_acc  <= 0;
                    tx_start   <= ddr_dwn;
                    retry      <= 0;
                    ddram_page <= ddram_page + 1'd1;
                end
            end else if( &quiet ) begin
                retry <= retry + 1'd1;
                if( ddram_acc ) begin       // same block again, from its first word
                    ddram_cnt  <= 0;
                    ddram_acc  <= 0;
                    ddram_rd   <= ddr_dwn;
                    ddram_wait <= ddr_dwn;
                end
            end
        end
    end
end

'''+s[j:]
open(p,'w').write(s)
