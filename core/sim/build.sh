#!/bin/bash
# build.sh <gen folder made by tools/gen.sh> <output folder> [rtl folder] : Verilator model of the engine + core + bench
set -e
H=$(cd $(dirname $0); pwd); G=$1; O=$2; R=${3:-$H/../rtl}; M=$(grep -h SS_MISTER $G/macros.txt | tail -1); mkdir -p $O
verilator -cc -DSS_SIM -D$M -I$G $H/ss_tb.v $R/ss_top.v $R/ss_engine.v $R/ss_mem.v $R/ss_ddrarb.v $R/ss_vid.v $R/ss_aud.v $G/core_ss.v --top-module ss_tb --prefix Vss_tb -Wno-fatal -Wno-lint -Wno-style -Wno-MULTIDRIVEN --x-assign fast --x-initial unique -O3 --threads 1 --Mdir $O > $O/verilator.log 2>&1 || { grep -m5 Error $O/verilator.log; exit 1; }
make -s -C $O -f Vss_tb.mk OPT_FAST="-O3 -march=native -fno-stack-protector" OPT_SLOW="-O1" -j${J:-3} Vss_tb__ALL.a verilated.o verilated_threads.o >> $O/verilator.log 2>&1
I="-I$O -I$H -I/usr/share/verilator/include -I/usr/share/verilator/include/vltstd"
g++ -std=c++17 -O2 -march=native -DJTFRAME_VERILATOR_HAS_UUT=0 $I $H/hw.cpp $H/sdram.cpp $O/Vss_tb__ALL.a $O/verilated.o $O/verilated_threads.o -o $O/hw -lpthread -latomic
ln -sf ${MEMS:?folder with the .mem and .hex files of jtcores}/*.mem $MEMS/*.hex $O/
