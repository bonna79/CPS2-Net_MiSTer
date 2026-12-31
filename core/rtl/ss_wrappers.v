/* Drop-in replacements of the memory modules of jtcores/jtframe (same ports, same logic around the memory), built on the
   cells of ss_mem.v. The ss_* pins of the cells are connected later by tools/instrument.py. GPL-3.0-or-later */
module jtframe_dual_ram_cen #(parameter DW=8, AW=10, SIMFILE="", SIMHEXFILE="", SIMFILE_BYTE=0, SIMFILE_DW=8, SYNFILE="",
    ASCII_BIN=0, DUMPFILE="dump", LATCH0_IN=0, LATCH0_OUT=0, LATCH1_IN=0, LATCH1_OUT=0 )(
    input   clk0, cen0, clk1, cen1,
    input   [DW-1:0] data0, input   [AW-1:0] addr0, input   we0, output [DW-1:0] q0,
    input   [DW-1:0] data1, input   [AW-1:0] addr1, input   we1, output [DW-1:0] q1
);
    generate if( LATCH0_IN!=0 || LATCH0_OUT!=0 || LATCH1_IN!=0 || LATCH1_OUT!=0 || SYNFILE!="" ) begin : bad
        ss_unsupported_configuration u_error();
    end endgenerate
    reg  [AW-1:0] ahold0, ahold1;
    wire [AW-1:0] ard0 = cen0 ? addr0 : ahold0, ard1 = cen1 ? addr1 : ahold1;
    always @(posedge clk0) if(cen0) ahold0 <= addr0;
    always @(posedge clk1) if(cen1) ahold1 <= addr1;
    ss_tdp #(.DW(DW),.AW(AW)) u_ss(.clk(clk0), .a0(ard0), .d0(data0), .we0(cen0&we0), .q0(q0), .a1(ard1), .d1(data1), .we1(cen1&we1), .q1(q1));
    ss_sameclk u_chk(.a(clk0),.b(clk1));
endmodule

module jt9346_dual_ram #(parameter DW=8, AW=10)( input clk0, clk1,
    input   [DW-1:0] data0, input   [AW-1:0] addr0, input   we0, output [DW-1:0] q0,
    input   [DW-1:0] data1, input   [AW-1:0] addr1, input   we1, output [DW-1:0] q1 );
    ss_tdp #(.DW(DW),.AW(AW)) u_ss(.clk(clk0), .a0(addr0), .d0(data0), .we0(we0), .q0(q0), .a1(addr1), .d1(data1), .we1(we1), .q1(q1));
    ss_sameclk u_chk(.a(clk0),.b(clk1));
endmodule

module jtframe_ram #(parameter DW=8, AW=10, SIMFILE="", SIMHEXFILE="", SIMFILE_BYTE=0, SIMFILE_DW=8, SYNFILE="", SYNBINFILE="",
    VERBOSE=0, VERBOSE_OFFSET=0, CEN_RD=0, LATCH_IN=0, LATCH_OUT=0 )(
    input clk, cen, input [DW-1:0] data, input [AW-1:0] addr, input we, output [DW-1:0] q );
    generate if( LATCH_IN!=0 || LATCH_OUT!=0 || SYNBINFILE!="" ) begin : bad ss_unsupported_configuration u_error(); end endgenerate
    reg  [AW-1:0] ahold;
    wire [AW-1:0] ard = (CEN_RD==0 || cen) ? addr : ahold;
    always @(posedge clk) ahold <= ard;
    generate if( SYNFILE!="" ) begin : rom
        // the only one in this core is the palette table (pal_lut.hex), never written
        ss_rom #(.DW(DW),.AW(AW),.DEPTH(1<<AW),.KIND(2)) u_ss(.clk(clk), .a(ard), .ash(ahold), .q(q));
        ss_constant0 u_chk(.a(we));
    end else begin : ram
        ss_spr #(.DW(DW),.AW(AW)) u_ss(.clk(clk), .a(ard), .d(data), .we(cen&we), .q(q));
    end endgenerate
endmodule

module jtframe_rpwp_ram #(parameter DW=8, AW=10, SIMFILE="")( input clk, input [AW-1:0] rd_addr, output [DW-1:0] dout,
    input [AW-1:0] wr_addr, input [DW-1:0] din, input we );
    ss_sdp #(.DW(DW),.AW(AW)) u_ss(.clk(clk), .wa(wr_addr), .d(din), .we(we), .ra(rd_addr), .q(dout));
endmodule

module jtdsp16_ram( input clk, input [10:0] addr, input [15:0] din, output [15:0] dout, input we );
    ss_sdp #(.DW(16),.AW(11)) u_ss(.clk(clk), .wa(addr), .d(din), .we(we), .ra(addr), .q(dout));
endmodule

module jtdsp16_dualport #(parameter MSB=0)( input clk, input [11:0] addr_A, addr_B, input we_A, input [7:0] din_A, output [7:0] dout_A, dout_B );
    reg [11:0] asa, asb;
    always @(posedge clk) begin asa <= addr_A; asb <= addr_B; end
    ss_prom #(.DW(8),.AW(12)) u_ssa(.clk(clk), .wa(addr_A), .d(din_A), .we(we_A), .a(addr_A), .ash(asa), .q(dout_A));
    ss_prom #(.DW(8),.AW(12)) u_ssb(.clk(clk), .wa(addr_A), .d(din_A), .we(we_A), .a(addr_B), .ash(asb), .q(dout_B));
endmodule

module uRom( input clk, input [9:0] microAddr, output [16:0] microOutput );
    reg [9:0] ash; always @(posedge clk) ash <= microAddr;
    ss_rom #(.DW(17),.AW(10),.DEPTH(1024),.KIND(0)) u_ss(.clk(clk), .a(microAddr), .ash(ash), .q(microOutput));
endmodule

module nanoRom( input clk, input [8:0] nanoAddr, output [67:0] nanoOutput );
    reg [8:0] ash; always @(posedge clk) ash <= nanoAddr;
    ss_rom #(.DW(68),.AW(9),.DEPTH(336),.KIND(1)) u_ss(.clk(clk), .a(nanoAddr), .ash(ash), .q(nanoOutput));
endmodule
