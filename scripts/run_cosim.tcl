# 协同仿真脚本 (C仿真 + C综合 + 协同仿真)
set project_name "aes_hls_project"
set src_dir "../src/kernel"
set top_func "aes256_hls"

# 获取HLS安装路径
set hls_root $::env(XILINX_HLS)

open_project -reset ${project_name}
set_top ${top_func}

# 添加源文件，并设置编译标志确保使用HLS自带的头文件
# 关键：添加-D__gmp_const=const解决mpfr.h与系统GMP库兼容性问题
set cflags "-I${hls_root}/include -D__gmp_const=const -std=c++14"
add_files ${src_dir}/aes_hls.cpp -cflags $cflags
add_files -tb ${src_dir}/testbench.cpp -cflags $cflags

open_solution "solution1"
set_part "xcu200-fsgd2104-2-e"
create_clock -period 3.33 -name default

puts "INFO: Running C Simulation..."
csim_design -clean

puts "INFO: Running C Synthesis..."
csynth_design

puts "INFO: Running Co-Simulation..."
cosim_design -trace_level all

close_project
exit
