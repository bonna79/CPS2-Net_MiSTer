// SPDX-License-Identifier: GPL-3.0-or-later
// port lists only, for Yosys
(* blackbox *) module ss_tdp #(parameter DW=8, AW=10)(input clk, input [AW-1:0] a0,a1, input [DW-1:0] d0,d1, input we0,we1, output [DW-1:0] q0,q1); endmodule
(* blackbox *) module ss_sdp #(parameter DW=8, AW=10)(input clk, input [AW-1:0] wa,ra, input [DW-1:0] d, input we, output [DW-1:0] q); endmodule
(* blackbox *) module ss_spr #(parameter DW=8, AW=10)(input clk, input [AW-1:0] a, input [DW-1:0] d, input we, output [DW-1:0] q); endmodule
(* blackbox *) module ss_prom #(parameter DW=8, AW=12)(input clk, input [AW-1:0] wa,a,ash, input [DW-1:0] d, input we, output [DW-1:0] q); endmodule
(* blackbox *) module ss_rom #(parameter DW=8, AW=8, DEPTH=256, KIND=0)(input clk, input [AW-1:0] a,ash, output [DW-1:0] q); endmodule
(* blackbox, keep *) module ss_sameclk(input a,b); endmodule
(* blackbox, keep *) module ss_constant0(input a); endmodule
