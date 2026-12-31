/* Sound of a net game. The core gives samples only while it runs, the output wants one every 1/48000 s. In between there is a ring of
   2048 samples (43 ms). The reader stays 192 samples (4 ms) behind; when the core is stopped and the reader is about to run out, it goes
   back by the distance at which the wave looks most like itself, with a crossfade of 64 samples, as many times as needed. After a long
   stop it catches up in the same way, forward. When nothing arrives for long the sound fades out. GPL-3.0-or-later */
module ss_aud(
    input                    clk, net, run,                                  // run: the core has moved and the frame is not hidden
    input      signed [15:0] il, ir,
    output reg signed [15:0] ol, or_,
    output reg               smp
);
localparam [10:0] T=11'd192, LMIN=11'd480;
localparam [10:0] PER=11'd2000;                                             // 96 MHz / 48 kHz
// ---------------- writer
reg  [10:0] wdiv=0, tdiv=0, W=0; reg wr=0;
reg signed [15:0] ml[0:2047], mr[0:2047], s1[0:2047], s2[0:2047]; reg signed [15:0] qlr, qrr, q1, q2;
wire signed [16:0] mono = {il[15],il}+{ir[15],ir};
wire        tick = tdiv==0;
always @(posedge clk) begin
    tdiv <= tdiv==PER-11'd1 ? 11'd0 : tdiv+11'd1; wr<=0;
    if( run ) begin wdiv <= wdiv==PER-11'd1 ? 11'd0 : wdiv+11'd1; wr <= wdiv==0; end
    if( wr ) W<=W+11'd1;
end
reg  [10:0] ra, a1, a2;
always @(posedge clk) if( wr ) begin ml[W]<=il; mr[W]<=ir; s1[W]<=mono[16:1]; s2[W]<=mono[16:1]; end
always @(posedge clk) begin qlr<=ml[ra]; qrr<=mr[ra]; q1<=s1[a1]; q2<=s2[a2]; end
// ---------------- how long the core has been stopped, or running
reg  [ 3:0] idle=0; reg [9:0] runlen=0; reg [3:0] loops=0; reg wseen=0;
wire        stalled = idle[3];
// ---------------- search: distance with the smallest sum of |x[A+i]-x[A+D-i-L]|, i = 0,2..62
reg         srch=0, back=0, valid=0, vback=0; reg [10:0] A, L, Lmax, Lbest; reg [4:0] si; reg [20:0] acc, best; reg p1=0, p2=0, p1l=0, p2l=0; reg [10:0] L1, L2; reg sdrain=0; reg signed [16:0] df; reg p3=0, p3l=0; reg [10:0] L3;
wire [16:0] adf = df[16] ? -df : df;
wire [20:0] acn = acc + {4'd0,adf};
// ---------------- reader
reg  [26:0] R=0; reg [10:0] D=0; reg fade=0; reg [6:0] xf=0; reg [6:0] gain=7'd64; reg [4:0] gd=0;
wire [10:0] fill = W-R[26:16];
wire signed [11:0] err = {1'b0,fill}-{1'b0,T};
wire signed [16:0] corr = err>12'sd82 ? 17'sd328 : err<-12'sd82 ? -17'sd328 : {{3{err[11]}},err,2'b00}; // at most 0.5 % faster or slower
reg  [ 4:0] st=0; reg signed [15:0] v[0:7]; reg signed [16:0] ma; reg signed [16:0] mb; reg signed [33:0] mp; reg signed [15:0] ba; reg signed [16:0] xl, xr, yl, yr, zl, zr;
function signed [16:0] ext( input signed [15:0] x ); ext={x[15],x}; endfunction
wire signed [17:0] mr16 = mp[33:16];                                        // factor 0..65535 on 16 bits
wire signed [16:0] fr = {1'b0,R[15:0]};
wire signed [16:0] fx = {1'b0,xf[5:0],10'd0};
always @(posedge clk) begin
    smp<=0; mp <= ma*mb;
    if( wr ) wseen<=1;
    // ---- one sample
    if( tick ) st<=5'd1; else if( st!=0 ) st<=st==5'd31 ? 5'd0 : st+5'd1;
    case( st )
    5'd1: ra<=R[26:16];
    5'd2: ra<=R[26:16]+11'd1;
    5'd3: begin ra<=R[26:16]+D;       v[0]<=qlr; v[1]<=qrr; end             // x: left, right
    5'd4: begin ra<=R[26:16]+D+11'd1; v[2]<=qlr; v[3]<=qrr; end             // next
    5'd5: begin v[4]<=qlr; v[5]<=qrr; end                                   // the same after the jump
    5'd6: begin v[6]<=qlr; v[7]<=qrr; ma<=ext(v[2])-ext(v[0]); mb<=fr; end
    5'd7: begin ma<=ext(v[3])-ext(v[1]); end
    5'd8: begin ma<=ext(v[6])-ext(v[4]); xl<=ext(v[0])+mr16[16:0]; end
    5'd9: begin ma<=ext(v[7])-ext(v[5]); xr<=ext(v[1])+mr16[16:0]; end
    5'd10: yl<=ext(v[4])+mr16[16:0];
    5'd11: yr<=ext(v[5])+mr16[16:0];
    5'd12: begin ma<=yl-xl; mb<=fx; end
    5'd13: ma<=yr-xr;
    5'd14: zl<=fade ? xl+mr16[16:0] : xl;
    5'd15: zr<=fade ? xr+mr16[16:0] : xr;
    5'd16: begin ma<=zl; mb<={1'b0,gain,9'd0}; end                          // gain 64 = 1/2 : the result is taken one bit lower
    5'd17: ma<=zr;
    5'd18: xl<=mp[31:15];
    5'd19: xr<=mp[31:15];
    5'd20: begin ol<=xl[15:0]; or_<=xr[15:0]; smp<=1; end
    5'd21: begin                                                            // move on
        R <= R + 27'd65536 + (stalled || fade ? 27'd0 : {{10{corr[16]}},corr});
        if( fade ) begin
            if( xf==7'd63 ) begin fade<=0; R <= R + 27'd65536 + {D,16'd0}; end
            xf<=xf+7'd1;
        end
        idle   <= wseen ? 4'd0 : stalled ? idle : idle+4'd1; wseen<=wr;
        runlen <= stalled ? 10'd0 : &runlen ? runlen : runlen+10'd1;
        if( runlen==10'd100 ) loops<=0;
        gd<=gd+5'd1;
        if( stalled && loops>=4'd8 ) begin if( gd==0 && gain!=0 ) gain<=gain-7'd1; end    // 32 samples each step: silence in 43 ms
        else if( !stalled && gd[2:0]==0 && !gain[6] ) gain<=gain+7'd1;
        end
    5'd22: if( !fade && !srch && !sdrain ) begin
        if( fill<=11'd84 && valid && vback ) begin D<=-Lbest; xf<=0; fade<=1; if( !(&loops) ) loops<=loops+4'd1; end
        else if( valid && !vback ) begin if( !stalled && fill>=Lbest+11'd150 ) begin D<=Lbest; xf<=0; fade<=1; end valid<=0; end
        else if( fill<=11'd130 && !(valid && vback) ) begin srch<=1; back<=1; A<=W-11'd84; L<=LMIN; Lmax<=11'd991; si<=0; acc<=0; best<=~21'd0; valid<=0; end
        else if( fill>=LMIN+T+11'd30 && runlen>10'd480 ) begin srch<=1; back<=0; A<=R[26:16]+11'd10; L<=LMIN; Lmax<=fill-T-11'd20>11'd991 ? 11'd991 : fill-T-11'd20; si<=0; acc<=0; best<=~21'd0; valid<=0; end
        else if( !stalled && fill>11'd150 ) valid<=0;                       // the wave has changed since that search
        end
    default:;
    endcase
    // ---- search, a pair of samples each cycle
    a1<=A+{5'd0,si,1'b0}; a2<=back ? A+{5'd0,si,1'b0}-L : A+{5'd0,si,1'b0}+L; p1<=srch; p1l<=si==5'd31; L1<=L;
    p2<=p1; p2l<=p1l; L2<=L1;
    df<=ext(q1)-ext(q2); p3<=p2; p3l<=p2l; L3<=L2;
    if( srch ) begin si<=si+5'd1; if( si==5'd31 ) begin L<=L+11'd1; if( L==Lmax ) begin srch<=0; sdrain<=1; end end end
    if( p3 ) begin acc<=p3l ? 21'd0 : acn; if( p3l && acn<best ) begin best<=acn; Lbest<=L3; end end
    if( sdrain && !p1 && !p2 && !p3 ) begin sdrain<=0; valid<=1; vback<=back; end
    if( !net ) begin R<={W-T,16'd0}; fade<=0; srch<=0; valid<=0; loops<=0; gain<=7'd64; runlen<=0; end
end
endmodule
