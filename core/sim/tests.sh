#!/bin/bash
# tests.sh <folder with the built bench> <converted state> <log folder> [names] : every test of the engine, one log each. The state comes from the game: it stays in /tmp
B=$1; S=$2; L=$3; shift 3; ROM=${ROM:?your own ROM file}; REF=${REF:?log of the unmodified core}; cd $B
t(){ n=$1; shift; [ -n "$ONLY" ] && [[ " $ONLY " != *" $n "* ]] && return; echo "\$ $*" > $L/$n.log; ( env ${E} nice "$@" ) >> $L/$n.log 2>&1; echo "$n $(tail -n 1 $L/$n.log)"; }
ONLY="$*"
E="LAT=30"                              t cont        ./hw cont $ROM $S $REF
E="LAT=60 BUSY=0.3 GAP=0.2 FR=1 EACH=1 SEED=5" t cont_each ./hw cont $ROM $S $REF
E="LAT=30 DEPTH=1"                      t roll1       ./hw roll $ROM $S $REF
E="LAT=45 BUSY=0.2 DEPTH=2 SEED=9"      t roll2       ./hw roll $ROM $S $REF
E="LAT=100 BUSY=0.5 GAP=0.3 FR=1 DEPTH=7 SEED=21" t roll7 ./hw roll $ROM $S $REF 21
E="LAT=30 SEED=3"                       t free        ./hw free $ROM $S $REF
for h in 0.13 0.5 0.93; do E="LAT=30 HOLD=$h" t join_$h ./hw free $ROM $S $REF 3; done   # end of a net game at other points of the raster
E="LAT=30"                              t errors      ./hw errors $ROM $S $REF
E="LAT=30"                              t budget      ./hw budget $ROM $S $REF
E="LAT=50 BUSY=0.3 GAP=0.1 FR=1"         t abort       ./hw abort $ROM $S $REF 16
E="FR=0"                                t speed       ./hw speed $ROM $S $REF
E="LAT=30"                              t omit        ./hw omit $ROM $S $REF 3 0 1
E="SEED=0"                              t reset_engine_idle ./hw reset $ROM - - 40
cmp0(){ n=$(diff <(grep -E "^ *[0-9]+ video" $1) <(grep -E "^ *[0-9]+ video" $L/reset_original.log | head -n $2) | grep -c "^<"); [ $(grep -cE "^ *[0-9]+ video" $1) = $2 ] && [ $n = 0 ] && echo "$2 frames from reset identical to the original RTL: PASSED" || echo "$n of $2 frames from reset differ from the original RTL: FAILED"; }
{ [ -z "$ONLY" ] || [[ " $ONLY " == *" reset_engine_idle "* ]]; } && cmp0 $L/reset_engine_idle.log 40 | tee -a $L/reset_engine_idle.log
# netlist of the FPGA build (MISTER=1: DQM shared with A[12:11]): the reference has other values on those two address lines, so commands are not compared
[ -n "$HWB" ] && { cd $HWB; E="NOBUS=1 LAT=40 BUSY=0.2 FR=1 EACH=1" t hwnet ./hw cont $ROM $S $REF; }
