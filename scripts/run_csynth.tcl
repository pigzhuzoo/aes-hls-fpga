# C综合脚本 (C仿真 + C综合)
set project_name "aes_hls_project"
set src_dir "../src/kernel"
set top_func "aes256_hls"

open_project -reset ${project_name}
set_top ${top_func}
add_files ${src_dir}/aes_hls.cpp
add_files -tb ${src_dir}/testbench.cpp

open_solution "solution1"
set_part "xcu200-fsgd2104-2-e"
create_clock -period 3.33 -name default

puts "INFO: Running C Simulation..."
csim_design -clean

puts "INFO: Running C Synthesis..."
csynth_design

close_project
exit
