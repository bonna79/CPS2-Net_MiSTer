/* jtframe_dual_ram, unchanged, from jtframe/hdl/ram/jtframe_dual_ram.v (GPL-3.0-or-later, Jose Tejada Gomez) */
module jtframe_dual_ram #(parameter DW=8, AW=10,
    SIMFILE="", SIMHEXFILE="",
    SIMFILE_BYTE=0, SIMFILE_DW=8,
    SYNFILE="",
    ASCII_BIN=0,  // set to 1 to read the ASCII file as binary
    DUMPFILE="dump.hex",
    LATCH0_IN=0,  // latch: inputs on port 0; adds one clock cycle
    LATCH0_OUT=0, // latch: outputs on port 0; adds one clock cycle
    LATCH1_IN=0,  // latch: inputs on port 1; adds one clock cycle
    LATCH1_OUT=0  // latch: outputs on port 1; adds one clock cycle
)(
    // Port 0
    input   clk0,
    input   [DW-1:0] data0,
    input   [AW-1:0] addr0,
    input   we0,
    output  [DW-1:0] q0,
    // Port 1
    input   clk1,
    input   [DW-1:0] data1,
    input   [AW-1:0] addr1,
    input   we1,
    output  [DW-1:0] q1
    `ifdef JTFRAME_DUAL_RAM_DUMP
    ,input dump
    `endif
);

    jtframe_dual_ram_cen #(
        .DW         ( DW        ),
        .AW         ( AW        ),
        .SIMFILE    ( SIMFILE   ),
        .SIMHEXFILE ( SIMHEXFILE),
        .SIMFILE_BYTE( SIMFILE_BYTE ),
        .SIMFILE_DW ( SIMFILE_DW ),
        .SYNFILE    ( SYNFILE   ),
        .ASCII_BIN  ( ASCII_BIN ),
        .DUMPFILE   ( DUMPFILE  ),
        .LATCH0_IN  ( LATCH0_IN ),
        .LATCH0_OUT ( LATCH0_OUT),
        .LATCH1_IN  ( LATCH1_IN ),
        .LATCH1_OUT ( LATCH1_OUT)
    ) u_ram (
        .clk0   ( clk0  ),
        .cen0   ( 1'b1  ),
        .clk1   ( clk1  ),
        .cen1   ( 1'b1  ),
        // Port 0
        .data0  ( data0 ),
        .addr0  ( addr0 ),
        .we0    ( we0   ),
        .q0     ( q0    ),
        // Port 1
        .data1  ( data1 ),
        .addr1  ( addr1 ),
        .we1    ( we1   ),
        .q1     ( q1    )
        `ifdef JTFRAME_DUAL_RAM_DUMP
        ,.dump  ( dump  )
        `endif
    );
endmodule
