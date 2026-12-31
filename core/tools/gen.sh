#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# gen.sh <hw|sim> <work dir> : RTL of jtcores -> core_ss.v (core with the access for the save engine) + map
# hw: MISTER=1 (DQM shared with A[12:11], as in the MiSTer build). sim: same netlist source, MISTER=0 like jtframe's own simulations,
# so that SDRAM commands can be compared with the reference bit by bit. sim-hw = hw netlist for simulation
set -e
H=$(cd $(dirname $0)/..; pwd); K=$1; W=$2; mkdir -p $W; JT=${JT:?jtcores checkout}; GEN=${GEN:?folder cores/cps2/mister of a jtcores tree where jtcore has already run}; SV2V=${SV2V:-sv2v}
$H/tools/mkfiles.sh ${QIP:-$GEN/files.qip} ${QROOT:?root of the paths written in files.qip} $JT > $W/files.txt
cp $H/quartus/macros.txt $W/macros.txt; [ $K = sim ] && echo SS_MISTER=0 >> $W/macros.txt || echo SS_MISTER=1 >> $W/macros.txt
python3 -I $H/tools/prep.py $JT $GEN $SV2V $W/macros.txt $W
cd $W
yosys -q -p "read_verilog -lib $H/rtl/ss_blackbox.v; read_verilog -defer core.v; read_verilog -defer $H/rtl/ss_wrappers.v; hierarchy -check -top cps2_wrap; proc; flatten; opt -keepdc; opt_clean -purge; memory_collect; memory_map c:*regs68* c:*u_star*cache*; opt_clean; setundef -zero; opt_clean; write_json plain.json" > yosys.log 2>&1 || { tail -5 yosys.log; exit 1; }
python3 -I $H/tools/instrument.py plain.json tmp.json map.json
yosys -q -p 'read_json tmp.json; write_verilog -noattr tmp.v' > yosys2.log 2>&1 || { tail -5 yosys2.log; exit 1; }
python3 -I $H/tools/instrument.py --text tmp.v map.json core_ss.v
python3 -I $H/tools/fastpath.py core_ss.v
