# SPDX-License-Identifier: GPL-3.0-or-later
# quartus_sta -t corners.tcl <project> : worst slack of every clock at every operating condition of the device, after a full compile
load_package report
project_open [lindex $quartus(args) 0]
create_timing_netlist
read_sdc
foreach oc [get_available_operating_conditions] {
  set_operating_conditions $oc
  update_timing_netlist
  foreach t {setup hold recovery removal mpw} {
    foreach d [get_clock_domain_info -$t] { puts "CORNER|$oc|$t|[lindex $d 0]|slack [lindex $d 1]|TNS [lindex $d 2]" }
  }
  foreach f [get_clock_fmax_info] { puts "CORNER|$oc|fmax|[lindex $f 0]|[lindex $f 1]|restricted [lindex $f 2]" }
}
# the paths this design adds: enables of the clock gates, ss_mode (multicycle), DDR3 port; worst slow corner and worst fast corner for hold
foreach {oc t} {7_slow_1100mv_100c setup MIN_fast_1100mv_-40c hold} {
  set_operating_conditions $oc
  update_timing_netlist
  foreach n {en96 en48 ss_mode} {
    if { [get_collection_size [get_keepers -nowarn "*u_engine|$n"]] } { puts "GATE $oc $t from $n"; report_timing -$t -from [get_keepers "*u_engine|$n"] -npaths 3 -detail summary -stdout }
  }
  report_timing -$t -npaths 10 -detail summary -to_clock [get_clocks {*general[4]*}] -stdout
}
# arrival at the clock gates themselves (enable taken on the falling edge)
foreach_in_collection k [get_keepers -nowarn {*u_ena* *u_g96* *u_g48*}] { puts "GATECELL keeper [get_node_info -name $k]" }
foreach_in_collection k [get_pins -nowarn -compatibility_mode {*u_ena*|* *u_g96*|* *u_g48*|*}] { puts "GATECELL pin [get_node_info -name $k]" }
foreach {oc t} {7_slow_1100mv_100c setup MIN_fast_1100mv_-40c hold} {
  set_operating_conditions $oc
  update_timing_netlist
  foreach g {u_g96 u_g48} { puts "GATE $oc $t to $g"; catch { report_timing -$t -to "*$g*" -npaths 2 -detail full_path -stdout } m; puts "GATE end $m" }
}
project_close
