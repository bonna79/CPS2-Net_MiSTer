/* The part of the core that is saved: game + SDRAM controller, everything in the clock domains that the engine stops.
   Same connections as jtframe_emu.sv + jtframe_board.v (synthesis) and game_test.v (simulation). GPL-3.0-or-later */
module cps2_wrap(
    input           clk, clk48, clk24, ph24,
    input           sdram_rst, rst, rst96, rst48, rst24,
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
    // SDRAM pins, one cycle ahead of their registers
    input   [15:0]  sdram_dq,
    output  [15:0]  sdram_din,
    output          sdram_oe,
    output  [12:0]  sdram_a,
    output   [1:0]  sdram_dqm, sdram_ba,
    // the save engine takes the command and address outputs when eng_sel=1
    input           eng_sel,
    input    [3:0]  eng_cmd,
    input   [12:0]  eng_a,
    output   [3:0]  sdram_cmd
);
localparam SDRAMW=23;
wire [SDRAMW-1:0] ba0_addr, ba1_addr, ba2_addr, ba3_addr, prog_addr;
wire [15:0] ba0_din, ba1_din, ba2_din, ba3_din, prog_data, data_read;
wire [ 1:0] ba0_dsn, ba1_dsn, ba2_dsn, ba3_dsn, prog_mask, prog_ba;
wire [ 3:0] ba_rd, ba_wr, ba_ack, ba_dst, ba_dok, ba_rdy;
wire        prog_we, prog_rd, prog_ack, prog_dst, prog_dok;

jtframe_pxlcen u_pxlcen( .clk(clk), .ph24(ph24), .pxl_cen(pxl_cen), .pxl2_cen(pxl2_cen) );

jtframe_board_sdram #( .SDRAMW(SDRAMW), .MISTER(`SS_MISTER) ) u_sdram(
    .rst(sdram_rst), .clk(clk), .clk_dq(clk), .lvbl(LVBL), .init(sdram_init), .prog_en(ioctl_rom | dwnld_busy),
    .ba0_addr(ba0_addr), .ba1_addr(ba1_addr), .ba2_addr(ba2_addr), .ba3_addr(ba3_addr),
    .burst_addr({SDRAMW{1'b0}}), .burst_ba(2'd0), .burst_rd(1'b0), .burst_wr(1'b0), .burst_din(16'd0),
    .burst_ack(), .burst_rdy(), .burst_dst(), .burst_dok(),
    .ba_rd(ba_rd), .ba_wr(ba_wr), .ba0_din(ba0_din), .ba0_dsn(ba0_dsn), .ba1_din(ba1_din), .ba1_dsn(ba1_dsn),
    .ba2_din(ba2_din), .ba2_dsn(ba2_dsn), .ba3_din(ba3_din), .ba3_dsn(ba3_dsn),
    .ba_rdy(ba_rdy), .ba_ack(ba_ack), .ba_dok(ba_dok), .ba_dst(ba_dst),
    .prog_addr(prog_addr), .prog_ba(prog_ba), .prog_rd(prog_rd), .prog_we(prog_we), .prog_data(prog_data), .prog_dsn(prog_mask),
    .prog_rdy(prog_rdy), .prog_dst(prog_dst), .prog_dok(prog_dok), .prog_ack(prog_ack),
    /* sdram_din, sdram_oe: added by prep.py */ .sdram_dq(sdram_dq), .sdram_a(sdram_a), .sdram_dqml(sdram_dqm[0]), .sdram_dqmh(sdram_dqm[1]),
    .sdram_nwe(sdram_cmd[0]), .sdram_ncas(sdram_cmd[1]), .sdram_nras(sdram_cmd[2]), .sdram_ncs(sdram_cmd[3]), .sdram_ba(sdram_ba), .sdram_cke(),
    .dout(data_read)
);

jtcps2_game_sdram u_game(
    .rst(rst), .clk(clk), .rst96(rst96), .clk96(clk), .rst48(rst48), .clk48(clk48), .rst24(rst24), .clk24(clk24),
    .pxl2_cen(pxl2_cen), .pxl_cen(pxl_cen), .red(red), .green(green), .blue(blue), .LHBL(LHBL), .LVBL(LVBL), .HS(HS), .VS(VS),
    .cab_1p(cab_1p), .coin(coin), .joystick1(joystick1), .joystick2(joystick2), .joystick3(joystick3), .joystick4(joystick4),
    .joyana_l1(joyana_l1), .joyana_l2(joyana_l2), .joyana_l3(joyana_l3), .joyana_l4(joyana_l4),
    .joyana_r1(joyana_r1), .joyana_r2(joyana_r2), .joyana_r3(joyana_r3), .joyana_r4(joyana_r4), .dial_x(dial_x), .dial_y(dial_y),
    .ioctl_addr(ioctl_addr), .ioctl_dout(ioctl_dout), .ioctl_wr(ioctl_wr), .ioctl_ram(ioctl_ram), .ioctl_cart(ioctl_cart), .ioctl_din(ioctl_din),
    .ioctl_rom(ioctl_rom), .dwnld_busy(dwnld_busy), .data_read(data_read),
    .ba0_addr(ba0_addr), .ba1_addr(ba1_addr), .ba2_addr(ba2_addr), .ba3_addr(ba3_addr), .ba_rd(ba_rd), .ba_wr(ba_wr),
    .ba_dst(ba_dst), .ba_dok(ba_dok), .ba_rdy(ba_rdy), .ba_ack(ba_ack),
    .ba0_din(ba0_din), .ba0_dsn(ba0_dsn), .ba1_din(ba1_din), .ba1_dsn(ba1_dsn), .ba2_din(ba2_din), .ba2_dsn(ba2_dsn), .ba3_din(ba3_din), .ba3_dsn(ba3_dsn),
    .prog_ba(prog_ba), .prog_rdy(prog_rdy), .prog_ack(prog_ack), .prog_dok(prog_dok), .prog_dst(prog_dst), .prog_data(prog_data),
    .prog_addr(prog_addr), .prog_rd(prog_rd), .prog_we(prog_we), .prog_mask(prog_mask),
    .status(status), .dipsw(dipsw), .service(service), .tilt(tilt), .dip_pause(dip_pause), .dip_flip(dip_flip), .dip_test(dip_test), .dip_fxlevel(dip_fxlevel),
    .snd_left(snd_left), .snd_right(snd_right), .sample(sample), .snd_en(snd_en), .snd_vol(snd_vol), .snd_vu(snd_vu), .snd_peak(snd_peak),
    .gfx_en(gfx_en), .debug_bus(debug_bus), .debug_view(debug_view)
);
endmodule
