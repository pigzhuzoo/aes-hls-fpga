# C仿真脚本
set project_name "aes_hls_project"
set top_func "aes256_hls"

# 获取HLS安装路径和项目根目录
set hls_root $::env(XILINX_HLS)
set project_root [file dirname [file dirname [file normalize [info script]]]]
set src_dir "${project_root}/src/kernel"

open_project -reset ${project_name}
set_top ${top_func}

# 添加源文件，设置编译标志解决mpfr.h与系统GMP库兼容性问题
set cflags "-I${hls_root}/include -I${src_dir} -D__gmp_const=const -std=c++14"
add_files ${src_dir}/aes_hls.cpp -cflags $cflags
add_files -tb ${src_dir}/testbench.cpp -cflags $cflags

open_solution "solution1"
set_part "xcu200-fsgd2104-2-e"
create_clock -period 3.33 -name default

csim_design -clean

close_project
exit
