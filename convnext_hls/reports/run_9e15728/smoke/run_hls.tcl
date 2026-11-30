# Called by run_hls.ps1 from an ASCII-only staging directory.
# The wrapper writes run_config.tcl. Direct invocation defaults to C simulation.
set mode csim
set variant optimized
set part xc7z020clg400-1
set clock_ns 25
set run_csim 1
if {[file exists run_config.tcl]} {source run_config.tcl}
if {$variant ni {baseline optimized}} {error "Unknown variant $variant"}
if {$mode ni {csim synth cosim smoke export impl}} {error "Unknown mode $mode"}
if {$mode eq "csim"} {set run_csim 1}
set opt [expr {$variant eq "optimized" ? 1 : 0}]
set flags "-std=c++11 -DCN_OPT=$opt"
if {$mode eq "smoke"} {
    append flags " -DCN_C=8 -DCN_H=5 -DCN_W=6 -DCN_TB_QUICK"
}
set project "project_${variant}"
if {$mode eq "smoke"} {append project "_smoke"}
file delete -force "${mode}_${variant}.ok"
open_project $project
set_top convnext_top
add_files convnext.cpp -cflags $flags
add_files convnext.h -cflags $flags
add_files -tb test_convnext.cpp -cflags $flags
open_solution solution1 -flow_target vivado
set_part $part
create_clock -period $clock_ns -name default
# Prevent automatic pipelining from obscuring the baseline comparison.
config_compile -pipeline_loops 0
if {$run_csim} {csim_design -clean}
if {$mode ne "csim"} {csynth_design}
if {$mode in {cosim smoke}} {cosim_design -rtl verilog -tool xsim -trace_level none}
if {$mode eq "export"} {export_design -format ip_catalog -rtl verilog}
if {$mode eq "impl"} {export_design -format ip_catalog -rtl verilog -flow impl}
set marker [open "${mode}_${variant}.ok" w]
puts $marker "Completed mode=$mode variant=$variant part=$part clock_ns=$clock_ns csim=$run_csim"
close $marker
exit
