# Extra margin that only the fitter sees, so that it does not stop as soon as a path is met on its own estimate. The Timing Analyzer (quartus_sta,
# the reports) uses the real constraints: this can not hide a violation
if { $::quartus(nameofexecutable) eq "quartus_fit" } {
    set_clock_uncertainty -add -setup -from [get_clocks {*emu|pll|*general[4]*}] -to [get_clocks {*emu|pll|*general[4]*}] 0.400
    set_clock_uncertainty -add -setup -from [get_clocks {pll_hdmi|*}] -to [get_clocks {pll_hdmi|*}] 0.200
    # the tightest path of the framework on this clock: luminance for the adaptive filter of the scaler. It failed with seed 2. A larger margin on the whole clock made the rest worse
    set_max_delay -from [get_keepers {*ascal|o_vpix_inner*}] -to [get_keepers {*ascal|o_poly_lum*}] 6.4
    # the SDRAM command and address registers sit in the pads, far from the controller: the longest wires of the design
    set_max_delay -from [get_keepers {*u_core|q_SSFF_* *u_engine|eng_*}] -to [get_keepers {*u_game|cmd[*] *u_game|SDRAM_A[*] *u_game|SDRAM_BA[*]}] 9.6
    # SDRAM read data: from the input register in the pad, on the free clock, to the memories of the caches, on the gated clock that arrives 1.5 ns earlier
    set_max_delay -from [get_keepers {*u_game|dq_in[*]}] -to [get_keepers {*u_core|*}] 9.4
}
