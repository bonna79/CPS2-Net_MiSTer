/* Video of a net game: the picture of the core goes to three buffers in DDR3 and comes out on a raster of its own, that never stops.
   The core stops at every frame, and for tens of milliseconds in a rollback; a CRT needs its sync pulses in time all the same.
   Out of a net game the raster only follows the core, so that it is already in step when it takes over. Same timing as the core:
   512x262 pixels at 8 MHz. No reset: a burst that has started must end. GPL-3.0-or-later */
module ss_vid #( parameter [28:0] BASE=29'h07D0_0000 )(                       // 64-bit words: byte 0x3E80_0000, 512 KB for each buffer
    input             clk, net, off,                                        // off: reset or ROM download, the DDR3 belongs to somebody else
    // core: cen is only given when the core has moved and the frame is not hidden
    input             core_cen, core_cap, lhbl, lvbl, hs, vs,
    input      [23:0] rgb,
    // raster
    output            cen, cen2,
    output reg        al=0,                                                   // net game: the raster is where the core stopped, the core can take over without a jump
    output reg        o_lhbl, o_lvbl, o_hs, o_vs,
    output     [23:0] o_rgb,
    // DDR3 port
    output reg        req=0,
    input             gnt, busy, ready,
    output     [ 7:0] burstcnt,
    output reg [28:0] addr,
    input      [63:0] dout,
    output            rd, we,
    output     [63:0] din
);
localparam [8:0] W=9'd384, H=9'd224, HB1=9'd94, VB1=9'd26;                   // first visible pixel after the start of HS, first visible line after the start of VS
// ---------------- raster. {vc,hc}: pixel at the outputs now
reg  [3:0] div=0; reg [8:0] hc=0, vc=0; reg vs_l=0; reg net_l=0; reg [17:0] home=0;
wire       ecen = net ? div==0 : core_cen;
wire       lock = !net && core_cen && vs && !vs_l;                           // the core shows pixel 0 of line 0
wire [8:0] hc0 = lock ? 9'd0 : hc, vc0 = lock ? 9'd0 : vc;
wire [8:0] hn = hc0+9'd1, vn = hc0!=9'd511 ? vc0 : vc0==9'd261 ? 9'd0 : vc0+9'd1;
wire       act_n = (vn>VB1 || (vn==VB1 && hn>=9'd4)) && (vn<VB1+H || (vn==VB1+H && hn<9'd4));
always @(posedge clk) begin
    div <= ecen ? 4'd1 : div==4'd11 ? 4'd0 : div+4'd1;
    if( ecen ) begin
        hc<=hn; vc<=vn; o_hs<=hn<9'd38; o_vs<=vn<9'd4; o_lhbl<=hn>=HB1 && hn<HB1+W; o_lvbl<=act_n;
    end
    if( core_cen ) vs_l<=vs;
    // the core always stops at the same point of its frame: the place of the raster at the first stop, when it still follows the core
    net_l<=net; if( net && !net_l ) home<={vc,hc};
    al<=net && net_l && {vc,hc}==home;
end
assign cen = div==0, cen2 = div==0 || div==4'd6;

// ---------------- capture: two lines on their way to the DDR3
reg  [63:0] cm[0:511]; reg [63:0] cq; reg [8:0] cra; reg [8:0] cx=0, cy=0; reg [23:0] pl; reg [1:0] full=0; reg [8:0] fy0, fy1; reg [1:0] wbuf=0, latest=0, rbuf=0; reg have=0, lvl=1, bad=1;
wire        cap = core_cap && !off;                                         // also out of a net game: at its start there is already a picture to show
wire        eol = cx==W-9'd1;
always @(posedge clk) begin
    if( cap && lhbl && lvbl && cx[0] ) cm[{cy[0],cx[8:1]}] <= {8'd0,rgb,8'd0,pl};
    cq <= cm[cra];
end
// ---------------- lines from the DDR3 to the raster
reg  [63:0] lm[0:511]; reg [63:0] lq; reg lbank; reg [7:0] rn; reg rx_on=0;
wire [ 8:0] rx0 = hc-(HB1-9'd1);                                              // one pixel early
reg  [23:0] px; reg hx;
wire [ 8:0] rl = vc-VB1;
always @(posedge clk) begin
    if( rx_on && ready ) lm[{lbank,rn}] <= dout;
    lq <= lm[{rl[0],rx0[8:1]}];
    if( ecen ) px <= rx0[0] ? lq[55:32] : lq[23:0];
end
assign o_rgb = have && o_lhbl && o_lvbl ? px : 24'd0;

// ---------------- DDR3: a line at a time, in three bursts of 64 words. A line for the raster goes first
localparam [2:0] S_IDLE=0, S_RD=1, S_RX=2, S_WA=3, S_WM=4, S_WL=5, S_W=6, S_END=7;
reg  [2:0] s=0; reg [1:0] nb=0; reg rjob=0, rhave=0; reg [7:0] rline=0; reg [63:0] wd; reg [7:0] wn; reg cur=0;
assign rd = s==S_RD, we = s==S_W, din = wd, burstcnt = 8'd64;
wire [7:0] wline = cur ? fy1[7:0] : fy0[7:0];
wire       ln0 = ecen && hc==9'd0 && vc>=VB1-9'd1 && vc<VB1-9'd1+H;           // one line before it is needed
// The core only stops between two frames, and it is as fast as the raster: a frame that already has three lines can be shown while it comes in
wire       race = !bad && cy>=9'd3;
function [28:0] at( input [1:0] b, input [7:0] l ); at = BASE + {11'd0,b,16'd0} + {13'd0,l,8'd0}; endfunction
wire [1:0] third = latest!=2'd0 && rbuf!=2'd0 ? 2'd0 : latest!=2'd1 && rbuf!=2'd1 ? 2'd1 : 2'd2;
always @(posedge clk) begin
    // capture side
    if( off ) begin cx<=0; cy<=0; full<=0; have<=0; rhave<=0; lvl<=1; bad<=1; end // wait for the start of a frame
    else if( cap ) begin
        lvl <= lvbl;
        if( lvbl && !lvl ) begin cx<=0; cy<=0; bad<=0; wbuf<=third; end               // first line of a frame: a buffer that nobody reads
        else if( lhbl && lvbl && !bad ) begin
            if( !cx[0] ) pl<=rgb;
            cx <= eol ? 9'd0 : cx+9'd1;
            if( eol ) begin full[cy[0]]<=1; if( cy[0] ) fy1<=cy; else fy0<=cy; cy<=cy+9'd1; end
        end
    end
    // raster side
    if( net && ln0 ) begin
        rjob <= rhave || have; rline <= vc[7:0]-(VB1[7:0]-8'd1);
        if( vc==VB1-9'd1 ) begin rbuf<=race ? wbuf : latest; have<=rhave|race; rjob<=rhave|race; end
    end
    case( s )
    S_IDLE: begin
            nb<=0; req<=rjob | (full!=0);
            if( gnt && req ) begin
                if( rjob ) begin addr<=at(rbuf,rline); lbank<=rline[0]; rn<=0; s<=S_RD; end
                else if( full!=0 ) begin cur<=full==2'b10 || (full==2'b11 && fy1<fy0); wn<=0; s<=S_WA; end
                else s<=S_END;
            end
        end
    S_RD: if( !busy ) begin rx_on<=1; s<=S_RX; end
    S_RX: if( ready ) begin rn<=rn+8'd1; if( rn[5:0]==6'd63 ) begin rx_on<=0; addr<=addr+29'd64; nb<=nb+2'd1; if( nb==2'd2 ) begin rjob<=0; s<=S_END; end else s<=S_RD; end end
    S_WA: begin if( wn==0 ) addr<=at(wbuf,wline); cra<={cur,wn}; s<=S_WM; end
    S_WM: s<=S_WL;
    S_WL: begin wd<=cq; s<=S_W; end
    S_W: if( !busy ) begin
            wn<=wn+8'd1; if( wn[5:0]==6'd63 ) addr<=addr+29'd64;
            if( wn==8'd191 ) begin
                full[cur]<=0; s<=S_END;
                if( {1'b0,wline}==H-9'd1 && !off ) begin latest<=wbuf; rhave<=1; end
            end else s<=S_WA;
        end
    S_END: begin req<=0; if( !gnt ) s<=S_IDLE; end
    endcase
end
endmodule
