/* Simulation top: save engine + core + DDR3 arbiter, exactly the modules of the FPGA build. Only pins and a few read-only probes. GPL-3.0-or-later */
module ss_tb(
    input clk, clk48, clk24, sdram_rst, rst, rst_d, eng_rst,
    output pxl_cen, output [7:0] red, green, blue, output LHBL, LVBL, HS, VS,
    input [3:0] cab_1p, coin, input [9:0] joystick1, joystick2,
    input ioctl_rom, ioctl_wr, ioctl_ram, input [25:0] ioctl_addr, input [7:0] ioctl_dout, output dwnld_busy,
    output [15:0] snd_left, snd_right, output sample, output sdram_init,
    input [15:0] dq_i, output [15:0] dq_o, output dq_oe, output [12:0] sd_a, output [1:0] sd_dqm, sd_ba, output [3:0] sd_cmd,
    // DDR3 pins of emu
    input DDRAM_BUSY, DDRAM_DOUT_READY, input [63:0] DDRAM_DOUT, output [7:0] DDRAM_BURSTCNT, DDRAM_BE, output [28:0] DDRAM_ADDR, output DDRAM_RD, DDRAM_WE, output [63:0] DDRAM_DIN,
    // another user of the DDR3 port, in the place of jtframe
    input fr_rd, fr_we, input [7:0] fr_burstcnt, input [28:0] fr_addr, input [63:0] fr_din, output fr_busy, fr_ready,
    // probes
    output p_en, p_frozen, p_eng, p_net, p_hidden, p_cen, p_lhbl, p_lvbl, p_hs, p_vs, output [23:0] p_rgb, output [31:0] p_snd, output [3:0] p_core_cmd, output [4:0] p_k, output [31:0] p_dbg, output [4:0] p_ras, output [10:0] p_fill, output [5:0] p_aud,
    output [6:0] p_rom       // output register of each ROM = contents at the address kept in the chain
);
wire eng_req, eng_gnt, eng_busy, eng_rd, eng_we; wire [7:0] eng_bc; wire [28:0] eng_addr; wire [63:0] eng_din;
wire        vid_req, vid_gnt, vid_busy, vid_ready, vid_rd, vid_we; wire [7:0] vid_bc; wire [28:0] vid_addr; wire [63:0] vid_din;
cps2_ss_top u_game(
    .clk(clk), .clk48(clk48), .clk24(clk24), .sdram_rst(sdram_rst), .rst(rst), .rst_d(rst_d), .rst96(rst), .rst48(rst), .rst24(rst), .eng_rst(eng_rst),
    .pxl2_cen(), .pxl_cen(pxl_cen), .red(red), .green(green), .blue(blue), .LHBL(LHBL), .LVBL(LVBL), .HS(HS), .VS(VS),
    .cab_1p(cab_1p), .coin(coin), .joystick1(joystick1), .joystick2(joystick2), .joystick3(10'h3ff), .joystick4(10'h3ff),
    .joyana_l1(16'd0), .joyana_l2(16'd0), .joyana_l3(16'd0), .joyana_l4(16'd0), .joyana_r1(16'd0), .joyana_r2(16'd0), .joyana_r3(16'd0), .joyana_r4(16'd0), .dial_x(2'd0), .dial_y(2'd0),
    .ioctl_rom(ioctl_rom), .ioctl_cart(1'b0), .ioctl_wr(ioctl_wr), .ioctl_ram(ioctl_ram), .ioctl_addr(ioctl_addr), .ioctl_dout(ioctl_dout), .ioctl_din(), .dwnld_busy(dwnld_busy),
    .status(32'd0), .dipsw(32'hffffffff), .service(1'b1), .tilt(1'b1), .dip_test(1'b1), .dip_pause(1'b1), .dip_flip(), .dip_fxlevel(2'd0),
    .snd_left(snd_left), .snd_right(snd_right), .sample(sample), .snd_en(6'h3f), .snd_vol(8'h80), .snd_vu(), .snd_peak(), .gfx_en(4'hf), .debug_bus(8'd0), .debug_view(),
    .prog_rdy(), .sdram_init(sdram_init), .SDRAM_DQ_I(dq_i), .SDRAM_DQ_O(dq_o), .SDRAM_DQ_OE(dq_oe), .SDRAM_A(sd_a), .SDRAM_DQM(sd_dqm), .SDRAM_BA(sd_ba),
    .SDRAM_nCS(sd_cmd[3]), .SDRAM_nRAS(sd_cmd[2]), .SDRAM_nCAS(sd_cmd[1]), .SDRAM_nWE(sd_cmd[0]),
    .ddr_req(eng_req), .ddr_gnt(eng_gnt), .ddr_busy(eng_busy), .ddr_dout_ready(DDRAM_DOUT_READY), .ddr_dout(DDRAM_DOUT),
    .ddr_burstcnt(eng_bc), .ddr_addr(eng_addr), .ddr_rd(eng_rd), .ddr_we(eng_we), .ddr_din(eng_din),
    .vid_req(vid_req), .vid_gnt(vid_gnt), .vid_busy(vid_busy), .vid_ready(vid_ready), .vid_burstcnt(vid_bc), .vid_addr(vid_addr), .vid_rd(vid_rd), .vid_we(vid_we), .vid_din(vid_din)
);
ss_ddrarb u_ddrarb(
    .clk(clk), .DDRAM_BUSY(DDRAM_BUSY), .DDRAM_DOUT_READY(DDRAM_DOUT_READY), .DDRAM_BURSTCNT(DDRAM_BURSTCNT), .DDRAM_BE(DDRAM_BE), .DDRAM_ADDR(DDRAM_ADDR),
    .DDRAM_RD(DDRAM_RD), .DDRAM_WE(DDRAM_WE), .DDRAM_DIN(DDRAM_DIN),
    .fr_busy(fr_busy), .fr_ready(fr_ready), .fr_burstcnt(fr_burstcnt), .fr_be(8'hff), .fr_addr(fr_addr), .fr_rd(fr_rd), .fr_we(fr_we), .fr_din(fr_din),
    .en_req(eng_req), .en_gnt(eng_gnt), .en_busy(eng_busy), .en_burstcnt(eng_bc), .en_addr(eng_addr), .en_rd(eng_rd), .en_we(eng_we), .en_din(eng_din),
    .vi_req(vid_req), .vi_gnt(vid_gnt), .vi_busy(vid_busy), .vi_ready(vid_ready), .vi_burstcnt(vid_bc), .vi_addr(vid_addr), .vi_rd(vid_rd), .vi_we(vid_we), .vi_din(vid_din)
);
assign p_en = u_game.u_g96.q, p_frozen = u_game.frozen, p_eng = u_game.eng_pins, p_net = u_game.net, p_hidden = u_game.hidden, p_cen = u_game.c_cen, p_core_cmd = u_game.core_cmd, p_k = u_game.u_engine.k;
assign {p_lhbl,p_lvbl,p_hs,p_vs,p_rgb} = {u_game.c_lhbl,u_game.c_lvbl,u_game.c_hs,u_game.c_vs,u_game.c_b,u_game.c_g,u_game.c_r};
assign p_dbg = {u_game.u_engine.c, u_game.u_engine.d, u_game.u_engine.m, 2'd0, u_game.u_engine.pend, u_game.u_engine.armed, u_game.u_engine.nidle, u_game.u_engine.ddr_req, eng_gnt, u_game.u_engine.mr_req, u_game.u_engine.mw_req, u_game.u_engine.rst, u_game.u_engine.open, u_game.u_engine.rbusy};
assign p_rom = {u_game.u_core.u_game_u_game_u_main_u_cpu_u_cpu_nanoRom_u_ss.q == u_game.u_core.u_game_u_game_u_main_u_cpu_u_cpu_nanoRom_u_ss.mem[u_game.u_core.u_game_u_game_u_main_u_cpu_u_cpu_nanoRom_u_ss.ash],
    u_game.u_core.u_game_u_game_u_main_u_cpu_u_cpu_uRom_u_ss.q == u_game.u_core.u_game_u_game_u_main_u_cpu_u_cpu_uRom_u_ss.mem[u_game.u_core.u_game_u_game_u_main_u_cpu_u_cpu_uRom_u_ss.ash],
    u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_lsb_u_ssa.q == u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_lsb_u_ssa.mem[u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_lsb_u_ssa.ash],
    u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_lsb_u_ssb.q == u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_lsb_u_ssb.mem[u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_lsb_u_ssb.ash],
    u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_msb_u_ssa.q == u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_msb_u_ssa.mem[u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_msb_u_ssa.ash],
    u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_msb_u_ssb.q == u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_msb_u_ssb.mem[u_game.u_core.u_game_u_game_u_sound_u_dsp16_u_rom_u_msb_u_ssb.ash],
    u_game.u_core.u_game_u_game_u_video_u_pal_u_lut_rom_u_ss.q == u_game.u_core.u_game_u_game_u_video_u_pal_u_lut_rom_u_ss.mem[u_game.u_core.u_game_u_game_u_video_u_pal_u_lut_rom_u_ss.ash]};
assign p_ras = {u_game.n_cen,u_game.n_lhbl,u_game.n_lvbl,u_game.n_hs,u_game.n_vs}; assign p_fill = u_game.u_aud.fill; assign p_aud = {u_game.u_aud.fade,u_game.u_aud.loops,u_game.u_aud.stalled};
assign p_snd = {u_game.c_rr,u_game.c_l};
endmodule
