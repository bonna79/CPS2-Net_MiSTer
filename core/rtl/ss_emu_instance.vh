// replaces jtframe_game_instance.v in jtframe_emu.sv. GPL-3.0-or-later
wire [15:0] sdq_o; wire sdq_oe; wire [1:0] sdqm;
wire        eng_req, eng_gnt, eng_busy, eng_rd, eng_we; wire [7:0] eng_bc; wire [28:0] eng_addr; wire [63:0] eng_din;
reg         eng_rst=1;
always @(posedge clk96) eng_rst <= rst96 | ioctl_rom | ioctl_cart | dwnld_busy;
assign SDRAM_DQ = sdq_oe ? sdq_o : 16'hzzzz;
assign {SDRAM_DQMH,SDRAM_DQML} = sdqm;
assign SDRAM_CKE = 1'b1;

wire        vid_req, vid_gnt, vid_busy, vid_ready, vid_rd, vid_we; wire [7:0] vid_bc; wire [28:0] vid_addr; wire [63:0] vid_din;
cps2_ss_top u_game(
    .clk(clk96), .clk48(clk48), .clk24(clk24), .sdram_rst(rst), .rst(game_rst), .rst_d(game_rst_d), .rst96(rst96), .rst48(rst48), .rst24(rst24), .eng_rst(eng_rst),
    .pxl2_cen(pxl2_cen), .pxl_cen(pxl_cen), .red(red), .green(green), .blue(blue), .LHBL(LHBL), .LVBL(LVBL), .HS(hs), .VS(vs),
    .cab_1p(game_start), .coin(game_coin), .joystick1(game_joy1), .joystick2(game_joy2), .joystick3(game_joy3), .joystick4(game_joy4),
    .joyana_l1(joyana_l1), .joyana_l2(joyana_l2), .joyana_l3(joyana_l3), .joyana_l4(joyana_l4), .joyana_r1(joyana_r1), .joyana_r2(joyana_r2), .joyana_r3(joyana_r3), .joyana_r4(joyana_r4),
    .dial_x(dial_x), .dial_y(dial_y),
    .ioctl_rom(ioctl_rom), .ioctl_cart(ioctl_cart), .ioctl_wr(ioctl_wr), .ioctl_ram(ioctl_ram), .ioctl_addr(ioctl_addr[25:0]), .ioctl_dout(ioctl_dout), .ioctl_din(ioctl_din), .dwnld_busy(dwnld_busy),
    .status(status[31:0]), .dipsw(dipsw), .service(game_service), .tilt(game_tilt), .dip_test(dip_test), .dip_pause(dip_pause), .dip_flip(dip_flip), .dip_fxlevel(dip_fxlevel),
    .snd_left(snd_left), .snd_right(snd_right), .sample(sample), .snd_en(snd_en), .snd_vol(snd_vol), .snd_vu(snd_vu), .snd_peak(snd_peak),
    .gfx_en(gfx_en), .debug_bus(debug_bus), .debug_view(debug_view), .prog_rdy(prog_rdy), .sdram_init(ss_sdram_init),
    .SDRAM_DQ_I(SDRAM_DQ), .SDRAM_DQ_O(sdq_o), .SDRAM_DQ_OE(sdq_oe), .SDRAM_A(SDRAM_A), .SDRAM_DQM(sdqm), .SDRAM_BA(SDRAM_BA),
    .SDRAM_nCS(SDRAM_nCS), .SDRAM_nRAS(SDRAM_nRAS), .SDRAM_nCAS(SDRAM_nCAS), .SDRAM_nWE(SDRAM_nWE),
    .ddr_req(eng_req), .ddr_gnt(eng_gnt), .ddr_busy(eng_busy), .ddr_dout_ready(DDRAM_DOUT_READY), .ddr_dout(DDRAM_DOUT),
    .ddr_burstcnt(eng_bc), .ddr_addr(eng_addr), .ddr_rd(eng_rd), .ddr_we(eng_we), .ddr_din(eng_din),
    .vid_req(vid_req), .vid_gnt(vid_gnt), .vid_busy(vid_busy), .vid_ready(vid_ready), .vid_burstcnt(vid_bc), .vid_addr(vid_addr), .vid_rd(vid_rd), .vid_we(vid_we), .vid_din(vid_din)
);
ss_ddrarb u_ddrarb(
    .clk(clk96), .DDRAM_BUSY(DDRAM_BUSY), .DDRAM_DOUT_READY(DDRAM_DOUT_READY), .DDRAM_BURSTCNT(DDRAM_BURSTCNT), .DDRAM_BE(DDRAM_BE), .DDRAM_ADDR(DDRAM_ADDR),
    .DDRAM_RD(DDRAM_RD), .DDRAM_WE(DDRAM_WE), .DDRAM_DIN(DDRAM_DIN),
    .fr_busy(fr_busy), .fr_ready(fr_ready), .fr_burstcnt(fr_burstcnt), .fr_be(fr_be), .fr_addr(fr_addr), .fr_rd(fr_rd), .fr_we(fr_we), .fr_din(fr_din),
    .en_req(eng_req), .en_gnt(eng_gnt), .en_busy(eng_busy), .en_burstcnt(eng_bc), .en_addr(eng_addr), .en_rd(eng_rd), .en_we(eng_we), .en_din(eng_din),
    .vi_req(vid_req), .vi_gnt(vid_gnt), .vi_busy(vid_busy), .vi_ready(vid_ready), .vi_burstcnt(vid_bc), .vi_addr(vid_addr), .vi_rd(vid_rd), .vi_we(vid_we), .vi_din(vid_din)
);
