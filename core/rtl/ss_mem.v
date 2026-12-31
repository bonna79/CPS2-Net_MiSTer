/* Memory cells with an access port for the save/load engine. GPL-3.0-or-later
   Hardware behaviour kept on purpose: M10K outputs are registers that nothing but a read of the memory can change,
   so the engine restores them by reading (see ss_engine.v), never by writing them.
   ss_mode=1 : the port of the core is disconnected, addresses/data/enables come from the engine and the outputs
               only change when the engine asks for a read. ss_mode only changes while the clock of the core is stopped. */

// ---- true dual port, one clock. Same port read during write: new data. Other port: old data
module ss_tdp #(parameter DW=8, AW=10)(
    input               clk,
    input      [AW-1:0] a0, a1,
    input      [DW-1:0] d0, d1,
    input               we0, we1,
    output     [DW-1:0] q0, q1,
    input               ss_mode, ss_we, ss_re0, ss_re1,
    input      [AW-1:0] ss_a,
    input      [DW-1:0] ss_d
);
wire [AW-1:0] ma0 = ss_mode ? ss_a  : a0;
wire [AW-1:0] ma1 = ss_mode ? ss_a  : a1;
wire [DW-1:0] md0 = ss_mode ? ss_d  : d0;
wire          mw0 = ss_mode ? ss_we : we0;
wire          mw1 = we1 & ~ss_mode;
wire          re0 = ~ss_mode | ss_re0;
wire          re1 = ~ss_mode | ss_re1;
`ifdef SS_SIM
    reg [DW-1:0] mem[0:(1<<AW)-1], r0, r1; assign q0=r0; assign q1=r1;
    integer i; initial for(i=0;i<(1<<AW);i=i+1) mem[i]=0;
    always @(posedge clk) begin
        if(mw0) mem[ma0] <= md0;
        if(mw1) mem[ma1] <= d1;
        if(re0) r0 <= mw0 ? md0 : mem[ma0];
        if(re1) r1 <= mw1 ? d1  : mem[ma1];
    end
`else
    altsyncram #(
        .operation_mode("BIDIR_DUAL_PORT"), .lpm_type("altsyncram"), .intended_device_family("Cyclone V"),
        .width_a(DW), .widthad_a(AW), .numwords_a(1<<AW), .width_b(DW), .widthad_b(AW), .numwords_b(1<<AW),
        .width_byteena_a(1), .width_byteena_b(1), .ram_block_type("M10K"), .power_up_uninitialized("FALSE"),
        .address_reg_b("CLOCK0"), .indata_reg_b("CLOCK0"), .wrcontrol_wraddress_reg_b("CLOCK0"), .rdcontrol_reg_b("CLOCK0"),
        .outdata_reg_a("UNREGISTERED"), .outdata_reg_b("UNREGISTERED"),
        .read_during_write_mode_port_a("NEW_DATA_NO_NBE_READ"), .read_during_write_mode_port_b("NEW_DATA_NO_NBE_READ"),
        .read_during_write_mode_mixed_ports("OLD_DATA")
    ) u_ram(
        .clock0(clk), .address_a(ma0), .data_a(md0), .wren_a(mw0), .rden_a(re0), .q_a(q0),
        .address_b(ma1), .data_b(d1), .wren_b(mw1), .rden_b(re1), .q_b(q1),
        .clock1(1'b1), .clocken0(1'b1), .clocken1(1'b1), .clocken2(1'b1), .clocken3(1'b1), .aclr0(1'b0), .aclr1(1'b0),
        .byteena_a(1'b1), .byteena_b(1'b1), .addressstall_a(1'b0), .addressstall_b(1'b0), .eccstatus()
    );
`endif
endmodule

// ---- one write port, one read port, one clock. Read during write: old data
module ss_sdp #(parameter DW=8, AW=10, DIRECT=0)(             // DIRECT: d already carries the data of the engine in ss_mode (tools/fastpath.py)
    input               clk,
    input      [AW-1:0] wa, ra,
    input      [DW-1:0] d,
    input               we,
    output     [DW-1:0] q,
    input               ss_mode, ss_we, ss_re,
    input      [AW-1:0] ss_a,
    input      [DW-1:0] ss_d
);
wire [AW-1:0] mwa = ss_mode ? ss_a  : wa;
wire [AW-1:0] mra = ss_mode ? ss_a  : ra;
wire [DW-1:0] md  = ss_mode && DIRECT==0 ? ss_d  : d;
wire          mw  = ss_mode ? ss_we : we;
wire          re  = ~ss_mode | ss_re;
`ifdef SS_SIM
    reg [DW-1:0] mem[0:(1<<AW)-1], r; assign q=r;
    integer i; initial for(i=0;i<(1<<AW);i=i+1) mem[i]=0;
    always @(posedge clk) begin
        if(mw) mem[mwa] <= md;
        if(re) r <= mem[mra];
    end
`else
    altsyncram #(
        .operation_mode("DUAL_PORT"), .lpm_type("altsyncram"), .intended_device_family("Cyclone V"),
        .width_a(DW), .widthad_a(AW), .numwords_a(1<<AW), .width_b(DW), .widthad_b(AW), .numwords_b(1<<AW),
        .width_byteena_a(1), .ram_block_type("M10K"), .power_up_uninitialized("FALSE"),
        .address_reg_b("CLOCK0"), .rdcontrol_reg_b("CLOCK0"), .outdata_reg_b("UNREGISTERED"),
        .read_during_write_mode_mixed_ports("OLD_DATA")
    ) u_ram(
        .clock0(clk), .address_a(mwa), .data_a(md), .wren_a(mw), .address_b(mra), .rden_b(re), .q_b(q),
        .rden_a(1'b1), .wren_b(1'b0), .data_b({DW{1'b1}}), .q_a(),
        .clock1(1'b1), .clocken0(1'b1), .clocken1(1'b1), .clocken2(1'b1), .clocken3(1'b1), .aclr0(1'b0), .aclr1(1'b0),
        .byteena_a(1'b1), .byteena_b(1'b1), .addressstall_a(1'b0), .addressstall_b(1'b0), .eccstatus()
    );
`endif
endmodule

// ---- one port. Read during write: new data
module ss_spr #(parameter DW=8, AW=10)(
    input               clk,
    input      [AW-1:0] a,
    input      [DW-1:0] d,
    input               we,
    output     [DW-1:0] q,
    input               ss_mode, ss_we, ss_re,
    input      [AW-1:0] ss_a,
    input      [DW-1:0] ss_d
);
wire [AW-1:0] ma = ss_mode ? ss_a  : a;
wire [DW-1:0] md = ss_mode ? ss_d  : d;
wire          mw = ss_mode ? ss_we : we;
wire          re = ~ss_mode | ss_re;
`ifdef SS_SIM
    reg [DW-1:0] mem[0:(1<<AW)-1], r; assign q=r;
    integer i; initial for(i=0;i<(1<<AW);i=i+1) mem[i]=0;
    always @(posedge clk) begin
        if(mw) mem[ma] <= md;
        if(re) r <= mw ? md : mem[ma];
    end
`else
    altsyncram #(
        .operation_mode("SINGLE_PORT"), .lpm_type("altsyncram"), .intended_device_family("Cyclone V"),
        .width_a(DW), .widthad_a(AW), .numwords_a(1<<AW),
        .width_byteena_a(1), .ram_block_type("M10K"), .power_up_uninitialized("FALSE"),
        .outdata_reg_a("UNREGISTERED"), .read_during_write_mode_port_a("NEW_DATA_NO_NBE_READ")
    ) u_ram(
        .clock0(clk), .address_a(ma), .data_a(md), .wren_a(mw), .rden_a(re), .q_a(q),
        .address_b(1'b1), .rden_b(1'b1), .wren_b(1'b0), .data_b(1'b1), .q_b(),
        .clock1(1'b1), .clocken0(1'b1), .clocken1(1'b1), .clocken2(1'b1), .clocken3(1'b1), .aclr0(1'b0), .aclr1(1'b0),
        .byteena_a(1'b1), .byteena_b(1'b1), .addressstall_a(1'b0), .addressstall_b(1'b0), .eccstatus()
    );
`endif
endmodule

// ---- memory that is constant once the ROM is loaded. Contents are not part of the state; the output is restored by
//      reading again the last address, which the wrapper keeps in ordinary registers (ash)
module ss_prom #(parameter DW=8, AW=12)(
    input               clk,
    input      [AW-1:0] wa, a, ash,
    input      [DW-1:0] d,
    input               we,
    output     [DW-1:0] q,
    input               ss_mode, ss_rom
);
wire [AW-1:0] ma = ss_mode ? ash : a;
wire          re = ~ss_mode | ss_rom;
wire          mw = we & ~ss_mode;
`ifdef SS_SIM
    reg [DW-1:0] mem[0:(1<<AW)-1], r; assign q=r;
    integer i; initial for(i=0;i<(1<<AW);i=i+1) mem[i]=0;
    always @(posedge clk) begin
        if(mw) mem[wa] <= d;
        if(re) r <= mem[ma];
    end
`else
    altsyncram #(
        .operation_mode("DUAL_PORT"), .lpm_type("altsyncram"), .intended_device_family("Cyclone V"),
        .width_a(DW), .widthad_a(AW), .numwords_a(1<<AW), .width_b(DW), .widthad_b(AW), .numwords_b(1<<AW),
        .width_byteena_a(1), .ram_block_type("M10K"), .power_up_uninitialized("FALSE"),
        .address_reg_b("CLOCK0"), .rdcontrol_reg_b("CLOCK0"), .outdata_reg_b("UNREGISTERED"),
        .read_during_write_mode_mixed_ports("OLD_DATA")
    ) u_ram(
        .clock0(clk), .address_a(wa), .data_a(d), .wren_a(mw), .address_b(ma), .rden_b(re), .q_b(q),
        .rden_a(1'b1), .wren_b(1'b0), .data_b({DW{1'b1}}), .q_a(),
        .clock1(1'b1), .clocken0(1'b1), .clocken1(1'b1), .clocken2(1'b1), .clocken3(1'b1), .aclr0(1'b0), .aclr1(1'b0),
        .byteena_a(1'b1), .byteena_b(1'b1), .addressstall_a(1'b0), .addressstall_b(1'b0), .eccstatus()
    );
`endif
endmodule

// ---- true ROM initialised from a file. KIND: 0 fx68k microcode, 1 fx68k nanocode, 2 CPS palette table
module ss_rom #(parameter DW=8, AW=8, DEPTH=256, KIND=0)(
    input               clk,
    input      [AW-1:0] a, ash,
    output reg [DW-1:0] q,
    input               ss_mode, ss_rom
);
wire [AW-1:0] ma = ss_mode ? ash : a;
wire          re = ~ss_mode | ss_rom;
reg  [DW-1:0] mem[0:DEPTH-1];
initial begin
    if( KIND==0 ) $readmemb("microrom.mem", mem);
    if( KIND==1 ) $readmemb("nanorom.mem",  mem);
    if( KIND==2 ) $readmemh("pal_lut.hex",  mem);
end
always @(posedge clk) if(re) q <= mem[ma];
endmodule
