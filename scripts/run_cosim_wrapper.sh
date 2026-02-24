#!/bin/bash
# AES-256 HLS 协同仿真包装脚本
# 解决Vitis HLS 2021.2与系统GMP库兼容性问题

# 确保XILINX_HLS环境变量已设置
if [ -z "$XILINX_HLS" ]; then
    echo "错误: XILINX_HLS环境变量未设置"
    exit 1
fi

# 设置编译器路径
export CC="${XILINX_HLS}/tps/lnx64/gcc-6.2.0/bin/gcc"
export CXX="${XILINX_HLS}/tps/lnx64/gcc-6.2.0/bin/g++"

# 设置PATH优先使用HLS自带的GCC
export PATH="${XILINX_HLS}/tps/lnx64/gcc-6.2.0/bin:${PATH}"

# 设置库路径
export LD_LIBRARY_PATH="${XILINX_HLS}/tps/lnx64/gcc-6.2.0/lib64:${LD_LIBRARY_PATH}"

# 关键：设置include路径优先级，确保HLS自带的头文件优先
export C_INCLUDE_PATH="${XILINX_HLS}/include"
export CPLUS_INCLUDE_PATH="${XILINX_HLS}/include"
export CPATH="${XILINX_HLS}/include"

# 关键：定义__gmp_const宏解决mpfr.h与系统GMP库兼容性问题
export CFLAGS="-D__gmp_const=const"
export CXXFLAGS="-D__gmp_const=const"

# 移除可能的系统include路径干扰
unset INCLUDE_PATH

echo "环境配置完成:"
echo "  CC = $CC"
echo "  CXX = $CXX"
echo "  CPATH = $CPATH"
echo "  CFLAGS = $CFLAGS"
echo "  CXXFLAGS = $CXXFLAGS"

# 执行Vitis HLS
exec vitis_hls "$@"
