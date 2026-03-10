# AES-256 HLS FPGA 加速器

基于 Vitis HLS 2021.2 的高性能 AES-256 ECB 加密/解密内核，面向 Xilinx Alveo U200 平台。

## 特性

- **独立实现**: 不依赖 Vitis Security Library
- **4引擎并行**: 每周期处理4个AES块
- **512位宽数据路径**: 优化内存带宽利用率
- **DATAFLOW流水线**: 读-加密/解密-写操作重叠执行
- **高吞吐量**: 在 Alveo U200 上达到 8.38 GB/s 加密、8.30 GB/s 解密
- **OpenSSL对比**: 内置与 OpenSSL EVP AES-NI 的性能对比测试

## 性能数据

### 加密性能

| 数据大小 | FPGA内核 | FPGA总时间 | OpenSSL | 内核加速比 | 总时间加速比 |
|---------|----------|------------|---------|-----------|-------------|
| 16KB | 0.033 ms | 0.156 ms | ~0.05 ms | 1.5x | 0.3x |
| 64KB | 0.044 ms | 0.174 ms | ~0.08 ms | 1.8x | 0.5x |
| 256KB | 0.065 ms | 0.355 ms | ~0.15 ms | 2.3x | 0.4x |
| 1MB | 0.171 ms | 1.344 ms | ~0.5 ms | 2.9x | 0.4x |
| 4MB | 0.585 ms | 4.550 ms | ~2.0 ms | 3.4x | 0.4x |
| 16MB | 1.996 ms | 15.049 ms | ~8.0 ms | **4.0x** | **0.5x** |

**峰值吞吐量**: 8.38 GB/s (FPGA内核), ~4 GB/s (OpenSSL AES-NI)

### 解密性能

| 数据大小 | FPGA内核 | FPGA总时间 | OpenSSL | 内核加速比 | 总时间加速比 |
|---------|----------|------------|---------|-----------|-------------|
| 16KB | 0.026 ms | 0.157 ms | ~0.05 ms | 1.9x | 0.3x |
| 64KB | 0.041 ms | 0.193 ms | ~0.08 ms | 2.0x | 0.4x |
| 256KB | 0.070 ms | 0.408 ms | ~0.15 ms | 2.1x | 0.4x |
| 1MB | 0.157 ms | 1.291 ms | ~0.5 ms | 3.2x | 0.4x |
| 4MB | 0.534 ms | 4.017 ms | ~2.0 ms | 3.7x | 0.5x |
| 16MB | 2.022 ms | 15.484 ms | ~8.0 ms | **4.0x** | **0.5x** |

**峰值吞吐量**: 8.30 GB/s (FPGA内核), ~4 GB/s (OpenSSL AES-NI)

### 关键发现

- **FPGA内核**: 对于大数据块，比 OpenSSL AES-NI 快 4 倍
- **PCIe开销**: 数据传输（H2D/D2H）占用总时间的 ~87%
- **实际性能**: 考虑PCIe开销后，FPGA与OpenSSL性能相当
- **优化建议**: 为获得最佳性能，数据应保留在FPGA上（如SmartNIC架构）

## 环境要求

- Vitis HLS 2021.2
- XRT 2.13.466
- Xilinx Alveo U200
- OpenSSL（用于主机端验证和性能对比）

## 快速开始

```bash
# C仿真验证
make csim

# 构建硬件仿真
make hw_emu
make run_emu

# 构建硬件并运行性能测试
make hw
make run_perf_test

# 运行与OpenSSL的性能对比测试
make run_perf_test_encrypt
make run_perf_test_decrypt

# 完整流程
make flow_hw
```

## 项目结构

```
aes_hls/
├── src/
│   ├── kernel/         # HLS内核源代码
│   │   ├── aes_encrypt.cpp      # 加密内核
│   │   ├── aes_decrypt.cpp      # 解密内核
│   │   └── aes.h                # 公共头文件
│   └── host/           # 主机程序
│       ├── common/              # 公共工具
│       │   ├── aes_utils.hpp
│       │   └── xcl2.cpp
│       ├── encrypt/
│       │   ├── host_encrypt.cpp
│       │   └── perf_test_encrypt.cpp
│       └── decrypt/
│           ├── host_decrypt.cpp
│           └── perf_test_decrypt.cpp
├── scripts/            # 构建脚本
├── build/              # 构建输出
└── reports/            # 性能报告
```

## 架构设计

### 加密/解密引擎

```
┌─────────────────────────────────────────────┐
│            4引擎并行 AES 加密/解密           │
├─────────────────────────────────────────────┤
│  引擎0: SubBytes → ShiftRows → MixColumns  │
│  引擎1: SubBytes → ShiftRows → MixColumns  │
│  引擎2: SubBytes → ShiftRows → MixColumns  │
│  引擎3: SubBytes → ShiftRows → MixColumns  │
├─────────────────────────────────────────────┤
│         DATAFLOW流水线 (II=1)               │
│  加载 → 加密/解密 → 存储 (重叠执行)         │
└─────────────────────────────────────────────┘
```

### 性能瓶颈分析

```
FPGA处理流程 (16MB示例):
┌──────────┬──────────┬──────────┐
│ H2D传输  │ 内核计算 │ D2H传输  │
│ 5.6 ms   │ 2.0 ms   │ 7.7 ms   │
│ (37%)    │ (13%)    │ (50%)    │
└──────────┴──────────┴──────────┘
总时间: 15.3 ms

OpenSSL处理流程:
┌────────────────────────────────┐
│ 内存中处理                     │
│ ~8.0 ms                        │
└────────────────────────────────┘
```

## Makefile 命令

| 命令 | 说明 |
|------|------|
| `make csim` | C仿真验证 |
| `make csynth` | C综合生成RTL |
| `make cosim` | 协同仿真 |
| `make hw_emu_encrypt` | 构建加密硬件仿真xclbin |
| `make hw_emu_decrypt` | 构建解密硬件仿真xclbin |
| `make hw_encrypt` | 构建加密硬件xclbin |
| `make hw_decrypt` | 构建解密硬件xclbin |
| `make run_emu_encrypt` | 运行加密硬件仿真 |
| `make run_emu_decrypt` | 运行解密硬件仿真 |
| `make run_hw_encrypt` | 运行加密硬件测试 |
| `make run_hw_decrypt` | 运行解密硬件测试 |
| `make run_perf_test_encrypt` | 运行加密性能对比测试（含OpenSSL对比） |
| `make run_perf_test_decrypt` | 运行解密性能对比测试（含OpenSSL对比） |
| `make flow_hw` | 完整硬件部署流程 |
| `make clean` | 清理构建文件 |
| `make help` | 显示帮助信息 |

## 性能测试报告

运行性能测试后，报告将生成在 `reports/` 目录：

- `performance_report_encrypt.html` - 加密性能对比报告（可视化）
- `performance_report_encrypt.md` - 加密性能对比报告（Markdown）
- `performance_report_decrypt.html` - 解密性能对比报告（可视化）
- `performance_report_decrypt.md` - 解密性能对比报告（Markdown）

## 许可证

Apache License 2.0

## 参考资料

- [FIPS 197: Advanced Encryption Standard (AES)](https://csrc.nist.gov/publications/detail/fips/197/final)
- [Vitis HLS 用户指南](https://docs.xilinx.com/r/zh-CN/ug1399-vitis-hls)
- [XRT 文档](https://xilinx.github.io/XRT/)
