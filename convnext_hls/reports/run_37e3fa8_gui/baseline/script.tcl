############################################################
## This file is generated automatically by Vitis HLS.
## Please DO NOT edit it.
## Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
############################################################
open_project cn37_baseline
set_top convnext_top
add_files ConvNext/convnext_hls/convnext.cpp -cflags "-std=c++11 -DCN_OPT=0"
add_files -tb ConvNext/convnext_hls/test_convnext.cpp -cflags "-std=c++11 -DCN_OPT=0 -Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
open_solution "solution1" -flow_target vivado
set_part {xc7z020-clg400-1}
create_clock -period 25 -name default
config_compile -pipeline_loops 0
#source "./cn37_baseline/solution1/directives.tcl"
csim_design
csynth_design
cosim_design
export_design -format ip_catalog
