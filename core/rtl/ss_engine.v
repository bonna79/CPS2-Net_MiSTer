/* Save/load engine for the CPS2 core: stops the core at the synchronisation point and streams its state between
   registers + internal memories + SDRAM and a slot in DDR3, on orders from a mailbox in DDR3. GPL-3.0-or-later
   Everything here runs on the free clock (clk = 96 MHz). See REPORT.md for the format and the timing. */
module ss_engine #(
    parameter [28:0] BASE   = 29'h07C0_0000,        // 64-bit word address: byte 0x3E00_0000
    parameter [31:0] STRIDE = 32'h0008_0000,        // bytes between slots
    parameter integer BURST = 64,                   // DDR3 burst length in 64-bit words
    parameter integer MAXRD = 2                     // read bursts waiting for data at the same time
)(
    input             clk, clk24, rst,              // rst also during ROM download; never while frozen
    input             quit,                         // a reset is waiting: end the current order and release the core
    // core
    output reg        en96=1, en48=1,               // clock gates
    output reg        ph24,                         // clk24/2, part of the state
    output reg        frozen=0,                     // starts at 0: it holds back the reset
    input             al,                           // end of a net game: the raster is in step with the core
    output reg        net=0, hidden=0,
    output reg [11:0] in1, in2,                     // SPEC bit order, 1 = pressed
    input      [11:0] loc,                          // what the local player presses now, SPEC bit order
    input      [31:0] dips, romcrc,                  // DIP switches; CRC-32 of the ROM file as it was downloaded
    input             lvbl,
    input       [3:0] core_cmd,                     // SDRAM command of the core for the next cycle
    input       [3:0] pin_cmd,                      // SDRAM command at the pins now
    input       [1:0] pin_ba,
    input             pin_a10,
    // state access
    output reg        ss_mode=0,
    output     [31:0] ss_si96, ss_si48,
    input      [31:0] ss_so96, ss_so48,
    output reg [14:0] ss_addr,
    output reg [63:0] ss_wdat,
    output reg  [7:0] ss_we, ss_rea, ss_reb,
    output reg  [1:0] ss_rom,
    output reg  [3:0] ss_rsel,
    input      [63:0] ss_rdat,
    // SDRAM pins (registered in ss_top.v when eng_pins=1)
    output reg        eng_pins=0,
    output reg  [3:0] eng_cmd,
    output reg [12:0] eng_a,
    output reg [15:0] eng_dq,
    output reg        eng_oe,
    input      [15:0] dq_in,
    // DDR3
    output reg        ddr_req,
    input             ddr_hold,                     // the video wants the port: give it back between two bursts
    input             ddr_gnt,
    input             ddr_busy,
    output     [ 7:0] ddr_burstcnt,
    output     [28:0] ddr_addr,
    input      [63:0] ddr_dout,
    input             ddr_dout_ready,
    output            ddr_rd, ddr_we,
    output     [63:0] ddr_din
);
`include "ss_map.vh"
localparam GROUPS=8;
localparam [3:0] NOP=4'b0111, ACT=4'b0011, RD=4'b0101, WR=4'b0100, PRE=4'b0010, REF=4'b0001;
localparam [31:0] MAGIC=32'h4E535043;                                       // 'CPSN'
function integer depth(input integer g); depth = 1<<LOGD[4*g +: 4]; endfunction
localparam integer MEMW = (1<<LOGD[3:0])+(1<<LOGD[7:4])+(1<<LOGD[11:8])+(1<<LOGD[15:12])+(1<<LOGD[19:16])+(1<<LOGD[23:20])+(1<<LOGD[27:24])+(1<<LOGD[31:28]);
localparam integer SDRW = 96*128;                                           // 32 + 64 rows of 512 words of 16 bits
localparam [23:0] WORDS = 1 + N96/2 + N48/2 + 2*GROUPS + MEMW + SDRW;      // 64-bit words of a state
localparam [28:0] SLOT0 = BASE + 29'h2000;                                  // base + 64 KB

// ------------------------------------------------------------------ phase of the 24 MHz clock, seen from clk
// ph==3 : the next edge of clk is also an edge of clk48 and clk24.  ph[0] : the next edge is also an edge of clk48
reg       ph24f=0, ph_l=0; reg [1:0] ph=0;
always @(posedge clk24) ph24f <= ~ph24f;
always @(posedge clk) begin ph_l <= ph24f; ph <= ph24f!=ph_l ? 2'd1 : ph+2'd1; end

// ------------------------------------------------------------------ synchronisation point: fourth sample in a row, one per clk24 cycle,
// with all banks closed, no data moving and no command, counted from the start of the vertical blank
reg  [3:0] open; reg [2:0] rbusy; reg [2:0] nidle; reg [2:0] lvh;
wire       pcmd = ~pin_cmd[3];
wire [3:0] pb = 4'd1<<pin_ba;
reg  [3:0] open_n;
always @(*) begin
    open_n = open;
    if( pcmd ) case( pin_cmd[2:0] )
        3'd3: open_n = open | pb;                                           // activate
        3'd2: open_n = pin_a10 ? 4'd0 : open & ~pb;                         // precharge
        3'd4,3'd5: if( pin_a10 ) open_n = open & ~pb;                       // read/write with precharge
        default:;
    endcase
end
wire is_rd  = pcmd && pin_cmd[2:0]==3'd5;
wire idle_s = open_n==0 && rbusy==0 && !is_rd && (core_cmd[3] || &core_cmd[2:0]);   // true after the next edge
always @(posedge clk) begin
    open  <= open_n;
    rbusy <= is_rd ? 3'd4 : rbusy - {2'd0,rbusy!=0};
    if( ph==3 && !frozen ) begin
        nidle <= !idle_s ? 3'd0 : nidle[2] ? nidle : nidle+3'd1;
        lvh   <= { lvh[1:0], ~lvbl };                                       // blank at the last samples
    end
    if( rst || frozen ) nidle <= 0;
    if( rst || lvbl || frozen ) lvh <= 0;
end
// ------------------------------------------------------------------ FIFO between the core side and the DDR3 side
reg  [63:0] fmem[0:511]; reg [63:0] fq; reg [9:0] wp, rp; reg fav, fclr;
wire        fpush, fpop; wire [63:0] fdin;
wire [ 9:0] rpn = rp + {9'd0,fpop}, used = wp - rp;
always @(posedge clk) begin
    if( fpush ) fmem[wp[8:0]] <= fdin;
    fq <= fmem[rpn[8:0]];
    if( fclr ) begin wp<=0; rp<=0; fav<=0; end
    else begin wp <= wp + {9'd0,fpush}; rp <= rpn; fav <= wp!=rpn; end      // fq is valid when fav=1
end
reg room, room_row, has_row, empty;                                         // one cycle late, with margin
always @(posedge clk) begin room <= used < 10'd488; room_row <= used < 10'd360; has_row <= used >= 10'd128; empty <= used==0; end

// ------------------------------------------------------------------ core side
reg         saving, loading;
reg         cpush; reg [63:0] cdin; wire cpop, sd_pop, dpop;
reg  [63:0] tmp[0:31], tmpq, twd; reg [4:0] tra, twa; reg twe;              // outputs of the memories (0-15) and first word of each group (16-23)
always @(posedge clk) begin if( twe ) tmp[twa] <= twd; tmpq <= tmp[tra]; end
wire        rx = ddr_dout_ready & ddr_gnt;                                  // data of this engine
assign fdin  = saving ? cdin : ddr_dout;
assign fpush = saving ? cpush : loading & rx;
assign fpop  = saving ? dpop : cpop | sd_pop;

reg         dom;                                                            // 0: registers and memories on clk, 1: on clk48
wire        tick = !dom || ph[0];                                           // edges of the clock of that domain
reg         ld, half; reg [31:0] cin, lo;
wire [31:0] so = dom ? ss_so48 : ss_so96;
assign ss_si96 = ld && !dom ? cin : ss_so96;                                // not loading: the chain turns on itself
assign ss_si48 = ld &&  dom ? cin : ss_so48;
localparam [8:0] L96=N96-1, L48=N48-1;
reg  [ 8:0] cnt, rot96, rot48;
always @(posedge clk) begin                                                 // position of each chain, 0 = home
    if( !ss_mode ) begin rot96<=0; rot48<=0; end
    else begin
        if( en96 )          rot96 <= rot96==L96 ? 9'd0 : rot96+9'd1;
        if( en48 && ph[0] ) rot48 <= rot48==L48 ? 9'd0 : rot48+9'd1;
    end
end
wire        is_last = cnt==(dom ? L48 : L96);
reg  [ 2:0] g, stp; reg [15:0] a; reg v1, v2, first1, first2;
wire [15:0] gdep = 16'd1<<LOGD[4*g +: 4];

localparam [4:0] K_IDLE=0,K_MODE=1,K_HDR=2,K_CH0=3,K_CH=4,K_CHW=5,K_Q=6,K_CLKON=7,K_MEM=8,K_MEMW=9,K_SDR=10,K_SDRW=11,K_FIXQ=12,K_HOME=13,K_OFF=14,K_DONE=15,
                 K_LCH0=16,K_LCH=17,K_LROT=18,K_LQ=19,K_LMEM=20,K_LMEMW=21,K_FLUSH=22;
reg  [ 4:0] k, w; reg op_load, start; reg [3:0] res;
wire        lmem_go = k==K_LMEM && w==0 && tick && a!=gdep && fav;
assign      cpop = (k==K_HDR && loading && fav) || (k==K_LCH && tick && half) || (k==K_LQ && w==0 && fav) || lmem_go || (k==K_FLUSH && loading && fav);
reg         sd_start; reg sd_run; reg sd_push; reg [63:0] sd_din;
wire        dd_done;
wire        go, stop;                                                       // orders for the clocks, given with ph==3

always @(posedge clk) begin
    cpush<=0; twe<=0; fclr<=0; sd_start<=0;
    if( ph==3 && en96 && !ss_mode ) ph24 <= ~ph24;                          // same edges as the register on clk24 that it replaces
    if( sd_push ) begin cpush<=1; cdin<=sd_din; end
    if( w!=0 ) w <= w-5'd1;
    case( k )
    K_IDLE: if( start ) begin res<=0; fclr<=1; ld<=0; saving<=!op_load; loading<=op_load; w<=5'd8; k<=K_MODE; end
    K_MODE: begin ss_mode<=1; if( w==0 ) k<=K_HDR; end                      // the clocks are stopped: the logic has all this time to settle
    K_HDR: begin
            dom<=0;
            if( saving ) begin cpush<=1; cdin<={ 7'd0, ph24, WORDS, MAPID }; k<=K_CH0; end
            else if( fav ) begin                                            // load: the slot must hold a state of this version
                if( fq[31:0]!=MAPID || fq[55:32]!=WORDS ) begin res<=4'd3; w<=5'd4; k<=K_OFF; end
                else begin ph24<=fq[56]; k<=K_LCH0; end
            end
        end
    // ---- save: registers
    K_CH0: if( room_row && ph[0] ) begin cnt<=0; half<=0; if(dom) en48<=1; else en96<=1; k<=K_CH; end
    K_CH: if( tick ) begin                                                  // this edge moves the chain
            half<=~half; if( !half ) lo<=so; else begin cpush<=1; cdin<={so,lo}; end
            cnt<=cnt+9'd1;
            if( is_last ) begin en96<=0; en48<=0; w<=5'd4; k<=K_CHW; end
        end
    K_CHW: if( w==0 ) begin if( !dom ) begin dom<=1; k<=K_CH0; end else begin dom<=0; ss_rsel<=0; w<=5'd3; k<=K_Q; end end
    K_Q: if( w==0 ) begin                                                   // outputs of the memories, before touching them
            cpush<=1; cdin<=ss_rdat; twe<=1; twa<={1'b0,ss_rsel}; twd<=ss_rdat; ss_rsel<=ss_rsel+4'd1; w<=5'd3;
            if( ss_rsel==4'd15 ) begin g<=0; a<=0; k<=K_CLKON; end
        end
    K_CLKON: begin v1<=0; v2<=0; dom<=0; if( ph[0] && w==0 ) begin en96<=1; en48<=1; w<=5'd4; k<=loading ? K_LMEM : K_MEM; end end
    // ---- save: contents of the memories
    K_MEM: if( w==0 && tick ) begin
            ss_rsel<={g,1'b0}; ss_addr<=a[14:0]; ss_rea<=8'd1<<g; ss_reb<=8'd1<<g;
            v1<=room && a!=gdep; first1<=a==0; if( room && a!=gdep ) a<=a+16'd1;
            v2<=v1; first2<=first1;                                         // the memory samples the address
            if( v2 ) begin cdin<=ss_rdat; cpush<=1; if( first2 ) begin twe<=1; twa<={2'b10,g}; twd<=ss_rdat; end end
            if( a==gdep && !v1 && !v2 ) begin ss_rea<=0; ss_reb<=0; w<=5'd4; k<=K_MEMW; end
        end
    K_MEMW: if( w==0 ) begin
            if( g==3'd7 ) begin dom<=0; sd_start<=1; k<=K_SDR; end
            else begin g<=g+3'd1; dom<=g==3'd6; a<=0; w<=5'd3; k<=K_MEM; end
        end
    K_SDR: k<=K_SDRW;
    K_SDRW: if( !sd_run ) begin g<=0; stp<=0; w<=5'd4; k<=K_FIXQ; end
    // ---- both: put back the output registers of every memory: write the wanted value in word 0, read it, and at the end restore word 0
    K_FIXQ: begin
            ss_addr<=0; tra<=stp<=3'd1 ? {1'b0,g,1'b0} : stp<=3'd3 ? {1'b0,g,1'b1} : {2'b10,g};
            if( w==0 && ph[0] ) begin
                ss_we<=0; ss_rea<=0; ss_reb<=0; ss_wdat<=tmpq; stp<=stp+3'd1; w<=5'd3;
                case( stp )
                    3'd0:;
                    3'd1: ss_we<=8'd1<<g;
                    3'd2: ss_rea<=8'd1<<g;
                    3'd3: ss_we<=8'd1<<g;
                    3'd4: ss_reb<=8'd1<<g;
                    3'd5: ss_we<=8'd1<<g;
                    default: begin stp<=0; g<=g+3'd1; if( g==3'd7 ) k<=K_HOME; end
                endcase
            end
        end
    // ---- both: stop each clock with its chain at home
    K_HOME: begin
            if( en96 && rot96==L96 ) en96<=0;
            if( en48 && ph[0] && rot48==L48 ) en48<=0;
            if( !en96 && !en48 ) begin w<=5'd8; k<=K_OFF; end
        end
    K_OFF: begin if( w==4 ) ss_mode<=0; if( w==0 ) k<=K_FLUSH; end
    K_FLUSH: if( dd_done && (saving || (empty && !fav)) ) begin saving<=0; loading<=0; k<=K_DONE; end // all written, or read (bad slot: thrown away)
    K_DONE: k<=K_IDLE;
    // ---- load: registers. Two turns: the first brings the values in, the second leaves them in place while the ROMs read
    // again, on its first pulse, the address that is now back in their address registers
    K_LCH0: if( has_row && ph[0] && w==0 ) begin cnt<=0; half<=0; ld<=1; k<=K_LCH; end
    K_LCH: if( tick ) begin
            cin<=half ? fq[63:32] : fq[31:0]; half<=~half;
            if(dom) en48<=1; else en96<=1;
            cnt<=cnt+9'd1; if( is_last ) begin cnt<=0; k<=K_LROT; end
        end
    K_LROT: if( tick ) begin                                                // cnt==0: the edge that takes the last word
            ld<=0; cnt<=cnt+9'd1; ss_rom<=cnt==0 ? (dom ? 2'b10 : 2'b01) : 2'b00;
            if( cnt==(dom ? N48 : N96) ) begin en96<=0; en48<=0; w<=5'd4; k<=dom ? K_LQ : K_LCH0; dom<=~dom; cnt<=0; end
        end
    K_LQ: if( w==0 && fav ) begin
            twe<=1; twa<=cnt[4:0]; twd<=fq; cnt<=cnt+9'd1; if( cnt==9'd15 ) begin g<=0; a<=0; w<=5'd4; k<=K_CLKON; end
        end
    // ---- load: contents of the memories
    K_LMEM: if( w==0 && tick ) begin
            ss_we<=0;
            if( a==gdep ) begin w<=5'd4; k<=K_LMEMW; end
            else if( fav ) begin
                ss_we<=8'd1<<g; ss_addr<=a[14:0]; ss_wdat<=fq; a<=a+16'd1;
                if( a==0 ) begin twe<=1; twa<={2'b10,g}; twd<=fq; end
            end
        end
    K_LMEMW: if( w==0 ) begin
            if( g==3'd7 ) begin dom<=0; sd_start<=1; k<=K_SDR; end
            else begin g<=g+3'd1; dom<=g==3'd6; a<=0; w<=5'd3; k<=K_LMEM; end
        end
    default: k<=K_IDLE;
    endcase
    if( stop ) begin en96<=0; en48<=0; end
    if( go   ) begin en96<=1; en48<=1; end
    if( rst ) begin
        k<=K_IDLE; en96<=1; en48<=1; ss_mode<=0; ss_we<=0; ss_rea<=0; ss_reb<=0; ss_rom<=0; saving<=0; loading<=0; ld<=0; dom<=0; w<=0; fclr<=1; res<=0;
    end
end

// ------------------------------------------------------------------ SDRAM while the core is stopped: RAM regions and refresh
// Bank 0, rows 1400h-141Fh (object RAM, word 280000h) and 1600h-163Fh (work RAM, word 2C0000h), 512 words each. The mode set by the
// core is kept: CAS latency 2, reads of 4 words, writes of 1
localparam [3:0] TRCD=3, TRP=3, TRFC=9, TWR=3, TRD=8;                        // cycles of 10.4 ns
localparam [9:0] TREF=10'd512;                                              // a refresh at least every 5.3 us + one row (10.9 us at most, one more after each row); 7.8 us average needed. The first one comes as soon as the core stops
localparam [2:0] M_IDLE=0, M_ACT=1, M_RW=2, M_POST=3, M_PRE=4, M_REF=5;
reg  [2:0] m; reg [3:0] mw; reg [6:0] row; reg [9:0] sc; reg [9:0] tref; reg [4:0] dly; reg [1:0] dq_n;
wire       sd_idle = m==M_IDLE && mw==0;
assign     sd_pop = m==M_RW && loading && mw==0 && sc[1:0]==2'd3;
wire [12:0] rowa = row[6:5]==0 ? {8'hA0,row[4:0]} : {7'h58,row[5:0]^6'h20};  // rows 0-31, 32-95
always @(posedge clk) begin
    eng_cmd<=NOP; eng_oe<=0; sd_push<=0;
    if( !frozen ) mw<=4'd12; else if( mw!=0 ) mw<=mw-4'd1;                  // the core may have sent a precharge or a refresh just before the stop
    tref <= !frozen ? TREF : tref==TREF ? tref : tref+10'd1;
    dly  <= { dly[3:0], m==M_RW && saving && mw==0 };                       // data arrives in dq_in five cycles after its slot
    if( dly[4] ) begin sd_din<={dq_in,sd_din[63:16]}; dq_n<=dq_n+2'd1; sd_push<=dq_n==2'd3; end
    if( sd_start ) begin sd_run<=1; row<=0; dq_n<=0; end
    case( m )
    M_IDLE: if( mw==0 && frozen ) begin
            if( tref==TREF ) begin eng_cmd<=REF; tref<=0; mw<=TRFC; end
            else if( sd_run && (saving ? room_row : has_row) ) begin eng_cmd<=ACT; eng_a<=rowa; mw<=TRCD-4'd1; sc<=0; m<=M_RW; end
        end
    M_RW: if( mw==0 ) begin
            eng_a<={4'd0,sc[8:0]}; sc<=sc+10'd1;
            if( saving ) begin if( sc[1:0]==0 ) eng_cmd<=RD; end
            else begin eng_cmd<=WR; eng_oe<=1; eng_dq<=fq[{sc[1:0],4'd0} +: 16]; end
            if( sc[8:0]==9'h1ff ) begin m<=M_POST; mw<=saving ? TRD : TWR; end
        end
    M_POST: if( mw==0 ) begin eng_cmd<=PRE; eng_a<=13'h400; mw<=TRP; m<=M_PRE; end
    M_PRE: if( mw==0 ) begin
            eng_cmd<=REF; tref<=0; mw<=TRFC; m<=M_IDLE;                     // one refresh per row
            row<=row+7'd1; if( row==7'd95 ) sd_run<=0;
        end
    default: m<=M_IDLE;
    endcase
    if( rst ) begin m<=M_IDLE; sd_run<=0; dly<=0; end
end

// ------------------------------------------------------------------ DDR3 side: state transfers and mailbox accesses, one at a time
localparam [2:0] D_IDLE=0, D_WB=1, D_RD=2, D_MW=3, D_MR=4, D_MRW=5;
localparam [7:0] BL=BURST;
localparam [9:0] INFMAX=BURST*(MAXRD-1);
reg  [ 2:0] d; reg [23:0] rem; reg [28:0] da; reg [9:0] infl; reg [7:0] bc, left; reg can_rd, can_wr;
reg         mw_req, mr_req, mb_done; reg [3:0] mb_a; reg [63:0] mb_q, mb_d2, mb_d3; reg mr_n;
reg  [ 2:0] slot;
wire [ 7:0] nxt = rem>{16'd0,BL} ? BL : rem[7:0];
assign dd_done      = rem==0 && d==D_IDLE && infl==0;
assign ddr_we       = (d==D_WB && fav) || d==D_MW;
assign ddr_rd       = d==D_RD || d==D_MR;
assign ddr_din      = d==D_MW ? mb_q : fq;
assign ddr_addr     = da;
assign ddr_burstcnt = bc;
assign dpop         = d==D_WB && fav && !ddr_busy;
reg  [31:0] s1, s2, s3, s4; reg [63:0] hd; reg hv;                          // checksum of the state that goes through, words 12-15 of the mailbox
always @(posedge clk) begin
    hv <= dpop | (loading & rx); hd <= saving ? fq : ddr_dout;
    if( start ) begin s1<=0; s2<=0; s3<=0; s4<=0; hv<=0; end
    else if( hv ) begin s1<=s1+hd[31:0]; s2<=s2+hd[63:32]; s3<=s3+s1; s4<=s4+s2; end
end
wire [9:0] resv = used + infl;
always @(posedge clk) begin
    mb_done<=0;
    can_wr <= saving  && rem!=0 && used>={2'd0,nxt};
    can_rd <= loading && rem!=0 && infl<=INFMAX && resv<=10'd512-{2'd0,BL}-10'd8;
    infl   <= infl + (d==D_RD && !ddr_busy ? {2'd0,bc} : 10'd0) - {9'd0,loading & rx};
    ddr_req <= (saving | loading | mw_req | mr_req | d!=D_IDLE) & ~(ddr_hold && d==D_IDLE && infl==0);
    case( d )
    D_IDLE: if( ddr_gnt && ddr_req && !ddr_hold ) begin
            if( mw_req )      begin da<=BASE+{25'd0,mb_a}; bc<=8'd1; d<=D_MW; end
            else if( mr_req ) begin da<=BASE+29'd2; bc<=8'd2; mr_n<=0; d<=D_MR; end
            else if( can_wr ) begin bc<=nxt; left<=nxt; can_wr<=0; d<=D_WB; end
            else if( can_rd ) begin bc<=nxt; can_rd<=0; d<=D_RD; end
        end
    D_WB: if( dpop ) begin
            left<=left-8'd1; rem<=rem-24'd1; can_wr<=0;
            if( left==8'd1 ) begin da<=da+{21'd0,bc}; d<=D_IDLE; end
        end
    D_RD: if( !ddr_busy ) begin rem<=rem-{16'd0,bc}; da<=da+{21'd0,bc}; can_rd<=0; d<=D_IDLE; end
    D_MW: if( !ddr_busy ) begin mb_done<=1; d<=D_IDLE; end
    D_MR: if( !ddr_busy ) d<=D_MRW;
    D_MRW: if( rx ) begin mr_n<=1; if( !mr_n ) mb_d2<=ddr_dout; else begin mb_d3<=ddr_dout; mb_done<=1; d<=D_IDLE; end end
    default: d<=D_IDLE;
    endcase
    if( mb_done ) d<=D_IDLE;                                                // the request goes away in this cycle
    if( start ) begin rem<=WORDS; da<=SLOT0 + {26'd0,slot}*(STRIDE[31:3]); can_wr<=0; can_rd<=0; end
    if( k==K_MODE || k==K_IDLE ) begin can_wr<=0; can_rd<=0; end            // the FIFO is being cleared
    if( rst ) begin rem<=0; d<=D_IDLE; infl<=0; ddr_req<=0; can_wr<=0; can_rd<=0; end
end

// ------------------------------------------------------------------ orders
localparam [3:0] C_BOOT=0, C_INIT=1, C_RUN=2, C_FRZ=3, C_POLL=4, C_EXEC=5, C_WAIT=6, C_STAT=7, C_GO=8, C_LOC=9;
reg  [ 3:0] c; reg [3:0] ci; reg [11:0] loc_r, loc_w; reg [11:0] cw; reg pend, lv_l, armed, after, leave; reg [31:0] seq, done, cmd, cyc, frame; reg [3:0] err;
wire idle_ok = nidle>=3'd3 && idle_s;
wire at_sync = ph==2'd3 && armed && !frozen && lvh==3'b111 && idle_ok;
assign stop  = at_sync && (net || pend) && c==C_RUN;
assign go    = c==C_GO && ph==2'd3 && cw==0 && sd_idle && !mw_req && (!leave || !net); // out of a net game only when the raster is in step, one frame at most
always @(posedge clk) begin
    start<=0; lv_l<=lvbl & ~frozen; loc_r<=loc;
    if( cw!=0 ) cw<=cw-12'd1;
    if( lvbl && !frozen ) armed<=1; else if( at_sync ) armed<=0;         // frozen: lvbl is a bit of the chain on its way
    if( k!=K_IDLE || start ) cyc<=cyc+32'd1;
    case( c )
    C_BOOT: begin ci<=4'd1; done<=0; pend<=0; net<=0; hidden<=0; frame<=0; cyc<=0; after<=0; leave<=0; if( cw==0 ) c<=C_INIT; end
    C_INIT: begin                                                           // header, magic word last
            mb_a<=ci; mw_req<=!mb_done;
            mb_q<=ci==4'd1 ? {STRIDE, 5'd0,WORDS,3'd0} : ci==4'd0 ? {32'd1,MAGIC} : ci==4'd9 ? {MAPID,romcrc} : ci==4'd8 ? {dips,32'd0} : 64'd0;
            if( mb_done ) begin ci<=ci==4'd9 ? 4'd0 : ci+4'd1; if( ci==0 ) c<=C_RUN; end
        end
    C_RUN: begin
            if( !lvbl && lv_l && !net && !pend ) mr_req<=1;                 // free running: look at the mailbox once per frame. Not with an order
                                                                            // already pending: the core may stop before the answer comes
            if( mb_done ) begin mr_req<=0; seq<=mb_d2[31:0]; cmd<=mb_d2[63:32]; pend<=mb_d2[31:0]!=done; end
            if( stop ) begin frozen<=1; eng_pins<=1; net<=1; if( !net ) frame<=0; else frame<=frame+32'd1; cw<=12'd8; c<=after ? C_STAT : C_FRZ; ci<=4'd8; end
        end
    C_FRZ: if( quit ) begin leave<=1; pend<=0; cw<=12'd4; c<=C_GO; end
        else if( cw==0 ) begin if( pend ) c<=C_EXEC; else if( loc_r!=loc_w ) c<=C_LOC; else begin mr_req<=1; c<=C_POLL; end end
    C_LOC: begin                                                            // word 16 follows the pad while the ARM thinks
            mb_a<=4'd8; mw_req<=!mb_done; if( !mw_req ) begin mb_q<={dips,20'd0,loc_r}; loc_w<=loc_r; end
            if( mb_done ) begin mr_req<=1; c<=C_POLL; end
        end
    C_POLL: if( mb_done ) begin
            mr_req<=0; seq<=mb_d2[31:0]; cmd<=mb_d2[63:32];
            if( mb_d2[31:0]!=done && !quit ) c<=C_EXEC; else begin cw<=12'd96; c<=C_FRZ; end // one look per microsecond
        end
    C_EXEC: begin
            pend<=0; err<=0; ci<=4'd8; c<=C_STAT;
            if( cmd[15:8]>8'd7 && (cmd[7:0]==8'd1 || cmd[7:0]==8'd2) ) err<=4'd2;
            else case( cmd[7:0] )
                8'd1,8'd2: begin slot<=cmd[10:8]; op_load<=cmd[1]; start<=1; cyc<=0; c<=C_WAIT; end
                8'd3: begin in1<=mb_d3[11:0]; in2<=mb_d3[27:16]; hidden<=cmd[16]; after<=1; cw<=12'd4; c<=C_GO; end
                8'd4: leave<=1;                                             // answer, then run free
                default: err<=4'd1;
            endcase
        end
    C_WAIT: if( k==K_DONE ) begin err<=res; c<=C_STAT; end
    C_STAT: begin                                                           // words 16-17, 12-15, 10-11 and, last, 8-9
            mb_a<=ci; mw_req<=!mb_done;
            if( !mw_req && ci==4'd8 ) loc_w<=loc_r;                         // the word must not change while it is written
            mb_q<=ci==4'd8 ? {dips,20'd0,mw_req ? loc_w : loc_r} : ci==4'd6 ? {s2,s1} : ci==4'd7 ? {s4,s3} : ci==4'd5 ? {cyc,frame} : {28'd0,err,seq};
            if( mb_done ) begin
                ci<=ci==4'd8 ? 4'd6 : ci==4'd6 ? 4'd7 : ci==4'd7 ? 4'd5 : 4'd4;
                if( ci==4'd4 ) begin done<=seq; after<=0; cw<=12'd4; c<=leave ? C_GO : C_FRZ; end
            end
        end
    C_GO: begin
            if( leave && (al || quit) ) begin net<=0; hidden<=0; end
            if( go ) begin frozen<=0; eng_pins<=0; leave<=0; c<=C_RUN; end
        end
    default: c<=C_BOOT;
    endcase
    if( rst ) begin
        c<=C_BOOT; cw<=12'hfff; frozen<=0; eng_pins<=0; net<=0; hidden<=0; pend<=0; mw_req<=0; mr_req<=0; start<=0; armed<=0; done<=0; in1<=0; in2<=0; loc_w<=0;
    end
end
endmodule
