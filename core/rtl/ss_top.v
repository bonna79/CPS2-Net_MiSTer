/* CPS2 core + save/load engine. Takes the place of the game instance of jtframe_emu.sv and of the SDRAM controller of
   jtframe_board.v. With net=0 the core sees its own clocks, inputs and pins. GPL-3.0-or-later */

`ifndef SS_MISTER
`define SS_MISTER 1
`endif

// stops a clock without glitches: the enable is taken on the falling edge
module ss_clkgate( input clk, input en, output clk_o );
`ifdef SS_SIM
    reg q=1; always @(negedge clk) q <= en;
    assign clk_o = clk & q;
`else
    cyclonev_clkena #( .clock_type("Global Clock"), .ena_register_mode("falling edge"), .lpm_type("cyclonev_clkena"), .disable_mode("low"), .ena_register_power_up("high"), .test_syn("high") )
        u_ena( .inclk(clk), .ena(en), .enaout(), .outclk(clk_o) );
`endif
endmodule

module cps2_ss_top(
    input           clk, clk48, clk24,
    input           sdram_rst, rst, rst96, rst48, rst24, eng_rst,
    input           rst_d,          // value that rst takes at the next falling edge of clk
    output          pxl2_cen, pxl_cen,
    output   [7:0]  red, green, blue,
    output          LHBL, LVBL, HS, VS,
    input    [3:0]  cab_1p, coin,
    input    [9:0]  joystick1, joystick2, joystick3, joystick4,
    input   [15:0]  joyana_l1, joyana_l2, joyana_l3, joyana_l4, joyana_r1, joyana_r2, joyana_r3, joyana_r4,
    input    [1:0]  dial_x, dial_y,
    input           ioctl_rom, ioctl_cart, ioctl_wr, ioctl_ram,
    input   [25:0]  ioctl_addr,
    input    [7:0]  ioctl_dout,
    output   [7:0]  ioctl_din,
    output          dwnld_busy,
    input   [31:0]  status, dipsw,
    input           service, tilt, dip_test, dip_pause,
    output          dip_flip,
    input    [1:0]  dip_fxlevel,
    output [15:0]   snd_left, snd_right,
    output          sample,
    input    [5:0]  snd_en,
    input    [7:0]  snd_vol,
    output   [5:0]  snd_vu,
    output          snd_peak,
    input    [3:0]  gfx_en,
    input    [7:0]  debug_bus,
    output   [7:0]  debug_view,
    output          prog_rdy, sdram_init,
    // SDRAM
    input   [15:0]  SDRAM_DQ_I,
    output reg [15:0] SDRAM_DQ_O,
    output reg      SDRAM_DQ_OE,
    output reg [12:0] SDRAM_A,
    output   [1:0]  SDRAM_DQM,
    output reg [1:0] SDRAM_BA,
    output          SDRAM_nCS, SDRAM_nRAS, SDRAM_nCAS, SDRAM_nWE,
    // DDR3, on clk
    output          ddr_req,
    input           ddr_gnt, ddr_busy, ddr_dout_ready,
    input   [63:0]  ddr_dout,
    output  [ 7:0]  ddr_burstcnt,
    output  [28:0]  ddr_addr,
    output          ddr_rd, ddr_we,
    output  [63:0]  ddr_din,
    // DDR3, video of a net game
    output          vid_req, vid_rd, vid_we,
    input           vid_gnt, vid_busy, vid_ready,
    output  [ 7:0]  vid_burstcnt,
    output  [28:0]  vid_addr,
    output  [63:0]  vid_din
);
wire        en96, en48, clkg, clk48g, ph24, frozen, net, hidden, ss_mode, eng_pins, eng_oe;
wire [11:0] in1, in2;
wire [31:0] si96, si48, so96, so48;
wire [14:0] ss_addr; wire [63:0] ss_wdat, ss_rdat; wire [7:0] ss_we, ss_rea, ss_reb; wire [1:0] ss_rom; wire [3:0] ss_rsel;
wire [ 3:0] core_cmd, eng_cmd; wire [1:0] core_dqm, core_ba; wire [12:0] core_a, eng_a; wire [15:0] core_din, eng_dq; wire core_oe;
reg  [ 3:0] cmd=4'b1111; reg [15:0] dq_in; reg [1:0] dqm;

ss_clkgate u_g96( .clk(clk  ), .en(en96), .clk_o(clkg  ) );
ss_clkgate u_g48( .clk(clk48), .en(en48), .clk_o(clk48g) );

// ---------------- resets. While the core is stopped its registers can be half way along the chains: letting it go like that would send garbage
// to the SDRAM, and the reset of the game does not reach the SDRAM controller. So a reset that comes then is remembered, the engine ends
// what it is doing and releases the core with everything in its place, and only then the core gets the reset, for 256 cycles or more
reg         late_g=0, late_s=0; reg [7:0] late_c=0;
always @(posedge clk) begin
    if( frozen ) begin late_c <= 8'hff; if( eng_rst | rst | rst96 ) late_g <= 1; if( sdram_rst ) late_s <= 1; end
    else if( late_c!=0 ) late_c <= late_c-8'd1;
    else begin late_g <= 0; late_s <= 0; end
end
wire        g_rst = late_g & ~frozen, s_rst = (sdram_rst | late_s) & ~frozen;
wire        e_rst = (eng_rst | late_g) & ~frozen;
// jtframe changes the reset of the game on the falling edge, so it has half a cycle to reach hundreds of registers and there is no time for a gate
// in the way. The gate goes before a register of its own, on the same edge: every rising edge sees (rst | late_g) & ~frozen, no cycle is added
reg         core_rst=0;
always @(negedge clk) core_rst <= (rst_d | late_g) & ~frozen;

// ---------------- pin registers, never stopped
assign {SDRAM_nCS,SDRAM_nRAS,SDRAM_nCAS,SDRAM_nWE} = cmd;
localparam MISTER=`SS_MISTER;
assign SDRAM_DQM = MISTER ? SDRAM_A[12:11] : dqm;
always @(posedge clk) begin
    dq_in       <= SDRAM_DQ_I;
    cmd         <= core_cmd;                    // with eng_pins=1 these three carry the values of the engine (tools/prep.py)
    SDRAM_A     <= core_a;
    SDRAM_BA    <= core_ba;
    SDRAM_DQ_O  <= eng_pins ? eng_dq  : core_din;
    SDRAM_DQ_OE <= eng_pins ? eng_oe  : core_oe;
    dqm         <= eng_pins ? 2'd0    : core_dqm;
end

// ---------------- video and audio: the rest of the machine sees nothing while the core is stopped and in hidden frames
wire        c_cen, c_cen2, c_lhbl, c_lvbl, c_hs, c_vs, c_smp, c_peak; wire [7:0] c_r, c_g, c_b; wire [15:0] c_l, c_rr;
reg         vis=1; reg [27:0] hv; reg [31:0] ha;
wire        show = vis & ~hidden;
always @(posedge clk) begin
    vis <= en96 & ~frozen;                                                  // the core has had an edge
    if( show ) begin hv <= {c_lhbl,c_lvbl,c_hs,c_vs,c_r,c_g,c_b}; ha <= {c_l,c_rr}; end
end
// in a net game picture and sound come from ss_vid and ss_aud, that never stop; otherwise from the core, with no delay
wire        al, n_cen, n_cen2, n_lhbl, n_lvbl, n_hs, n_vs, n_smp; wire [23:0] n_rgb; wire [15:0] n_l, n_r;
ss_vid u_vid( .clk(clk), .net(net), .off(eng_rst | g_rst), .core_cen(c_cen & vis), .core_cap(c_cen & show), .lhbl(c_lhbl), .lvbl(c_lvbl), .hs(c_hs), .vs(c_vs), .rgb({c_r,c_g,c_b}),
    .cen(n_cen), .cen2(n_cen2), .al(al), .o_lhbl(n_lhbl), .o_lvbl(n_lvbl), .o_hs(n_hs), .o_vs(n_vs), .o_rgb(n_rgb),
    .req(vid_req), .gnt(vid_gnt), .busy(vid_busy), .ready(vid_ready), .burstcnt(vid_burstcnt), .addr(vid_addr), .dout(ddr_dout), .rd(vid_rd), .we(vid_we), .din(vid_din) );
ss_aud u_aud( .clk(clk), .net(net), .run(show), .il(c_l), .ir(c_rr), .ol(n_l), .or_(n_r), .smp(n_smp) );
assign {LHBL,LVBL,HS,VS,red,green,blue} = net ? {n_lhbl,n_lvbl,n_hs,n_vs,n_rgb} : show ? {c_lhbl,c_lvbl,c_hs,c_vs,c_r,c_g,c_b} : hv;
assign {snd_left,snd_right} = net ? {n_l,n_r} : show ? {c_l,c_rr} : ha;
// status signals: while the core is stopped its registers hold anything (they move along the chains), and jtframe resets the game with some of these
wire        c_busy, c_prdy, c_sinit, c_flip; wire [7:0] c_iodin, c_dbg; wire [5:0] c_vu; reg [22:0] stl;
assign dwnld_busy = c_busy & ~frozen, sdram_init = c_sinit & ~frozen, prog_rdy = c_prdy & ~frozen;
always @(posedge clk) if( vis ) stl <= {c_flip,c_iodin,c_dbg,c_vu};
assign {dip_flip,ioctl_din,debug_view,snd_vu} = vis ? {c_flip,c_iodin,c_dbg,c_vu} : stl;
assign pxl_cen = net ? n_cen : c_cen & show, pxl2_cen = net ? n_cen2 : c_cen2 & show, sample = net ? n_smp : c_smp & show, snd_peak = c_peak & show;

// ---------------- inputs: in a net game they only come from the mailbox and change only while the core is stopped
function [9:0] joy( input [11:0] i ); joy = ~i[9:0]; endfunction
cps2_core_ss u_core(
    .clk(clkg), .clk48(clk48g), .clk24(clk24), .ph24(ph24), .sdram_rst(s_rst), .rst(core_rst), .rst96((rst96 & ~frozen) | g_rst), .rst48((rst48 & ~frozen) | g_rst), .rst24((rst24 & ~frozen) | g_rst),
    .pxl2_cen(c_cen2), .pxl_cen(c_cen), .red(c_r), .green(c_g), .blue(c_b), .LHBL(c_lhbl), .LVBL(c_lvbl), .HS(c_hs), .VS(c_vs),
    .cab_1p(net ? {2'b11,~in2[10],~in1[10]} : cab_1p), .coin(net ? {2'b11,~in2[11],~in1[11]} : coin),
    .joystick1(net ? joy(in1) : joystick1), .joystick2(net ? joy(in2) : joystick2), .joystick3(net ? 10'h3ff : joystick3), .joystick4(net ? 10'h3ff : joystick4),
    .joyana_l1(joyana_l1), .joyana_l2(joyana_l2), .joyana_l3(joyana_l3), .joyana_l4(joyana_l4), .joyana_r1(joyana_r1), .joyana_r2(joyana_r2), .joyana_r3(joyana_r3), .joyana_r4(joyana_r4),
    .dial_x(net ? 2'd0 : dial_x), .dial_y(net ? 2'd0 : dial_y),
    .ioctl_rom(ioctl_rom), .ioctl_cart(ioctl_cart), .ioctl_wr(ioctl_wr), .ioctl_ram(ioctl_ram), .ioctl_addr(ioctl_addr), .ioctl_dout(ioctl_dout), .ioctl_din(c_iodin), .dwnld_busy(c_busy),
    .status(net ? 32'd0 : status), .dipsw(dipsw), .service(service | net), .tilt(tilt | net), .dip_test(dip_test | net), .dip_pause(dip_pause | net), .dip_flip(c_flip), .dip_fxlevel(dip_fxlevel),
    .snd_left(c_l), .snd_right(c_rr), .sample(c_smp), .snd_en(net ? 6'h3f : snd_en), .snd_vol(snd_vol), .snd_vu(c_vu), .snd_peak(c_peak),
    .gfx_en(net ? 4'hf : gfx_en), .debug_bus(net ? 8'd0 : debug_bus), .debug_view(c_dbg), .prog_rdy(c_prdy), .sdram_init(c_sinit),
    .eng_sel(eng_pins), .eng_cmd(eng_cmd), .eng_a(eng_a),
    .sdram_dq(dq_in), .sdram_din(core_din), .sdram_oe(core_oe), .sdram_a(core_a), .sdram_dqm(core_dqm), .sdram_ba(core_ba), .sdram_cmd(core_cmd),
    .ss_mode(ss_mode), .ss_si96(si96), .ss_so96(so96), .ss_si48(si48), .ss_so48(so48), .ss_addr(ss_addr), .ss_wdat(ss_wdat), .ss_we(ss_we), .ss_rea(ss_rea), .ss_reb(ss_reb),
    .ss_rom(ss_rom), .ss_rsel(ss_rsel), .ss_rdat(ss_rdat)
);

// ---------------- for the match program: the pads of this machine (not what the game sees in net mode) and the CRC-32 of the ROM file
reg  [31:0] romcrc=0; reg wr_l=0, rom_l=0; reg [25:0] ad_l=0;
function [31:0] crc8( input [31:0] c, input [7:0] d ); integer i; begin crc8 = c ^ {24'd0,d}; for( i=0; i<8; i=i+1 ) crc8 = {1'b0,crc8[31:1]} ^ (crc8[0] ? 32'hEDB88320 : 32'd0); end endfunction
always @(posedge clk) begin
    rom_l <= ioctl_rom; wr_l <= ioctl_wr; ad_l <= ioctl_addr;
    if( ioctl_rom && !rom_l ) romcrc <= 32'hffffffff; else if( ioctl_rom && ioctl_wr && (!wr_l || ioctl_addr!=ad_l) ) romcrc <= crc8( romcrc, ioctl_dout );
end

ss_engine u_engine(
    .loc({~coin[0],~cab_1p[0],~joystick1}), .dips(dipsw), .romcrc(~romcrc),
    .clk(clk), .clk24(clk24), .rst(e_rst), .quit(late_g), .en96(en96), .en48(en48), .ph24(ph24), .frozen(frozen), .al(al), .net(net), .hidden(hidden), .in1(in1), .in2(in2),
    .lvbl(c_lvbl), .core_cmd(core_cmd), .pin_cmd(cmd), .pin_ba(SDRAM_BA), .pin_a10(SDRAM_A[10]),
    .ss_mode(ss_mode), .ss_si96(si96), .ss_so96(so96), .ss_si48(si48), .ss_so48(so48), .ss_addr(ss_addr), .ss_wdat(ss_wdat), .ss_we(ss_we), .ss_rea(ss_rea), .ss_reb(ss_reb),
    .ss_rom(ss_rom), .ss_rsel(ss_rsel), .ss_rdat(ss_rdat),
    .eng_pins(eng_pins), .eng_cmd(eng_cmd), .eng_a(eng_a), .eng_dq(eng_dq), .eng_oe(eng_oe), .dq_in(dq_in),
    .ddr_req(ddr_req), .ddr_hold(vid_req), .ddr_gnt(ddr_gnt), .ddr_busy(ddr_busy), .ddr_burstcnt(ddr_burstcnt), .ddr_addr(ddr_addr), .ddr_dout(ddr_dout), .ddr_dout_ready(ddr_dout_ready),
    .ddr_rd(ddr_rd), .ddr_we(ddr_we), .ddr_din(ddr_din)
);
endmodule
