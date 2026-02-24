# AES-256 HLS 完整流程脚本
set project_name "aes_hls_project"
set src_dir "../src/kernel"
set top_func "aes256_hls"

# 从环境变量获取模式
set mode "csim"
if {[info exists ::env(HLS_MODE)]} {
    set mode $::env(HLS_MODE)
}

# 创建项目
open_project -reset ${project_name}
set_top ${top_func}
add_files ${src_dir}/aes_hls.cpp
add_files -tb ${src_dir}/testbench.cpp

open_solution "solution1"
set_part "xcu200-fsgd2104-2-e"
create_clock -period 3.33 -name default

# 根据参数执行不同流程
puts "INFO: Running in mode: $mode"

if {$mode == "csim"} {
    puts "INFO: Running C Simulation only"
    csim_design -clean
} elseif {$mode == "csynth"} {
    puts "INFO: Running C Simulation and C Synthesis"
    csim_design -clean
    csynth_design
} elseif {$mode == "cosim"} {
    puts "INFO: Running C Simulation, C Synthesis, and Co-Simulation"
    csim_design -clean
    csynth_design
    cosim_design -trace_level all
} elseif {$mode == "all"} {
    puts "INFO: Running complete HLS flow"
    csim_design -clean
    csynth_design
    cosim_design -trace_level all
} else {
    puts "INFO: Unknown mode '$mode', running C Simulation only"
    csim_design -clean
}

close_project
exit
