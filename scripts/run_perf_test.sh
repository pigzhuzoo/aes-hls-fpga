#!/bin/bash
# 设置XRT环境变量并运行性能测试

source /opt/xilinx/xrt/setup.sh
export LD_LIBRARY_PATH=/opt/xilinx/xrt/lib:$LD_LIBRARY_PATH

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$(dirname "$SCRIPT_DIR")/build"

echo "=========================================="
echo "运行真实硬件性能测试"
echo "=========================================="

cd "$BUILD_DIR" && ./perf_test aes256_hls.hw.xclbin
