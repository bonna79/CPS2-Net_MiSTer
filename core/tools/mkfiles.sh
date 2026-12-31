#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# mkfiles.sh <files.qip of the unmodified MiSTer project> <root it refers to> <jtcores checkout> : list of the RTL files Quartus uses for the
# game and the SDRAM controller. The Z80 is VHDL in Quartus; Yosys gets jtframe's own Verilog version of the same CPU
grep -oE "$2/[^ \"]*\.s?v$" $1 | sed "s|^$2/|$3/|" | grep -vE '/target/|_sdram_stats|lfbuf|jtcps2_game_sdram.v' | sort -u
echo $3/modules/jtframe/hdl/cpu/t80/T80s.v
echo $(dirname $1)/jtcps2_game_sdram.v
