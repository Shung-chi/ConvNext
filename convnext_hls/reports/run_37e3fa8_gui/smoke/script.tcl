############################################################
## This file is generated automatically by Vitis HLS.
## Please DO NOT edit it.
## Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
############################################################
open_project cn37_smoke
set_top convnext_top
add_files ConvNext/convnext_hls/convnext.cpp -cflags "-std=c++11 -DCN_OPT=1 -DCN_C=8 -DCN_H=5 -DCN_W=6 -DCN_TB_QUICK"
add_files -tb ConvNext/convnext_hls/test_convnext.cpp -cflags "-std=c++11 -DCN_OPT=1 -DCN_C=8 -DCN_H=5 -DCN_W=6 -DCN_TB_QUICK -Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
open_solution "solution1" -flow_target vivado
set_part {xc7z020-clg400-1}
create_clock -period 25 -name default
config_compile -pipeline_loops 0
#source "./cn37_smoke/solution1/directives.tcl"
csim_design
csynth_design
cosim_design
export_design -format ip_catalog
