/* Shares the emu DDR3 port between jtframe (ROM loader, screen rotation, capture) and the save engine, on one clock.
   The engine only gets the port when jtframe has no burst open and no read data on its way, and jtframe gets it back when the same is
   true for the engine. No reset on purpose: a burst that has started must end, or the DDR3 controller stops for everybody. If the engine
   is reset inside a write burst, the missing words are sent with all their bytes disabled. GPL-3.0-or-later */
module ss_ddrarb(
    input             clk,
    // pins
    input             DDRAM_BUSY, DDRAM_DOUT_READY,
    output     [ 7:0] DDRAM_BURSTCNT, DDRAM_BE,
    output     [28:0] DDRAM_ADDR,
    output            DDRAM_RD, DDRAM_WE,
    output     [63:0] DDRAM_DIN,
    // jtframe
    output            fr_busy, fr_ready,
    input      [ 7:0] fr_burstcnt, fr_be,
    input      [28:0] fr_addr,
    input             fr_rd, fr_we,
    input      [63:0] fr_din,
    // engine
    input             en_req,                                               // stays at 1 until all its data is back, except in a reset
    output            en_gnt,
    output            en_busy,
    input      [ 7:0] en_burstcnt,
    input      [28:0] en_addr,
    input             en_rd, en_we,
    input      [63:0] en_din,
    // video of a net game: goes first, a line at a time
    input             vi_req,                                               // stays at 1 until everything is finished
    output            vi_gnt, vi_busy, vi_ready,
    input      [ 7:0] vi_burstcnt,
    input      [28:0] vi_addr,
    input             vi_rd, vi_we,
    input      [63:0] vi_din
);
reg        own=0, vid=0, stray=0;                                                  // the engine has the port; it was reset and left something behind
reg [ 7:0] wleft=0;                                                         // words still to write in the open burst
reg [11:0] rleft=0;                                                         // words still to receive
wire       pad  = own && (stray || !en_req) && wleft!=0;                    // finish the burst without writing
wire       en_on = own && en_req && !stray;
wire       w = DDRAM_WE & ~DDRAM_BUSY, r = DDRAM_RD & ~DDRAM_BUSY;
assign en_gnt   = en_on;
assign fr_busy  = own | vid | DDRAM_BUSY;
assign vi_gnt   = vid;
assign vi_busy  = ~vid | DDRAM_BUSY;
assign vi_ready = vid & DDRAM_DOUT_READY;
assign en_busy  = ~en_on | DDRAM_BUSY;
assign fr_ready = DDRAM_DOUT_READY & ~own & ~vid;
assign DDRAM_BURSTCNT = own ? en_burstcnt : vid ? vi_burstcnt : fr_burstcnt;
assign DDRAM_ADDR     = own ? en_addr     : vid ? vi_addr : fr_addr;
assign DDRAM_RD       = own ? en_rd & en_on : vid ? vi_rd : fr_rd;
assign DDRAM_WE       = own ? (en_we & en_on) | pad : vid ? vi_we : fr_we;
assign DDRAM_BE       = own ? {8{~pad}}   : vid ? 8'hff : fr_be;
assign DDRAM_DIN      = own ? en_din      : vid ? vi_din : fr_din;
always @(posedge clk) begin
    if( w ) wleft <= wleft!=0 ? wleft-8'd1 : DDRAM_BURSTCNT-8'd1;
    rleft <= rleft + (r ? {4'd0,DDRAM_BURSTCNT} : 12'd0) - {11'd0,DDRAM_DOUT_READY};
    if( vid ) vid <= vi_req || wleft!=0 || rleft!=0;
    else if( !own ) begin stray <= 0; if( !fr_rd && !fr_we && wleft==0 && rleft==0 ) begin vid <= vi_req; own <= en_req && !vi_req; end end
    else if( !en_on ) begin
        stray <= 1;
        if( wleft==0 && rleft==0 ) own <= 0;
    end
end
endmodule
