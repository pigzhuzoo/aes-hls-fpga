# AES-256 HLS FPGA 加速器

基于 Vitis HLS 2021.2 的高性能 AES-256 ECB 加密内核，面向 Xilinx Alveo U200 平台。

## 特性

- **独立实现**: 不依赖 Vitis Security Library
- **4引擎并行**: 每周期处理4个AES块
- **512位宽数据路径**: 优化内存带宽利用率
- **DATAFLOW流水线**: 读-加密-写操作重叠
- **高吞吐量**: 在 Alveo U200 上达到 8.38 GB/s

## 性能数据

| 数据大小 | 吞吐量 | 数据块处理速度 |
|---------|--------|---------------|
| 4KB | 0.03 GB/s | 171万/秒 |
| 16KB | 0.15 GB/s | 953万/秒 |
| 64KB | 0.56 GB/s | 3500万/秒 |
| 256KB | 1.66 GB/s | 1.04亿/秒 |
| 1MB | 4.35 GB/s | 2.72亿/秒 |
| 4MB | 6.04 GB/s | 3.78亿/秒 |
| 16MB | **8.38 GB/s** | **5.24亿/秒** |

## 环境要求

- Vitis HLS 2021.2
- XRT 2.13.466
- Xilinx Alveo U200
- OpenSSL (用于主机端验证)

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

# 完整流程
make flow_hw
```

## 项目结构

```
aes_hls/
├── src/
│   ├── kernel/         # HLS内核源代码
│   │   ├── aes_hls.cpp
│   │   └── testbench.cpp
│   └── host/           # 主机程序
│       ├── host.cpp
│       ├── perf_test.cpp
│       └── xcl2.cpp
├── scripts/            # 构建脚本
├── build/              # 构建输出
└── reports/            # 性能报告
```

## 架构设计

```
┌─────────────────────────────────────────────┐
│            4引擎并行 AES 加密                │
├─────────────────────────────────────────────┤
│  引擎0: SubBytes → ShiftRows → MixColumns  │
│  引擎1: SubBytes → ShiftRows → MixColumns  │
│  引擎2: SubBytes → ShiftRows → MixColumns  │
│  引擎3: SubBytes → ShiftRows → MixColumns  │
├─────────────────────────────────────────────┤
│         DATAFLOW流水线 (II=1)               │
│  加载 → 加密 → 存储 (重叠执行)              │
└─────────────────────────────────────────────┘
```

## Makefile 命令

| 命令 | 说明 |
|------|------|
| `make csim` | C仿真验证 |
| `make csynth` | C综合生成RTL |
| `make cosim` | 协同仿真 |
| `make hw_emu` | 构建硬件仿真xclbin |
| `make hw` | 构建硬件xclbin |
| `make run_emu` | 运行硬件仿真 |
| `make run_hw` | 运行硬件测试 |
| `make run_perf_test` | 运行性能测试 |
| `make flow_hw` | 完整硬件部署流程 |
| `make clean` | 清理构建文件 |
| `make help` | 显示帮助信息 |

## 许可证

Apache License 2.0

## 参考资料

- [FIPS 197: Advanced Encryption Standard (AES)](https://csrc.nist.gov/publications/detail/fips/197/final)
- [Vitis HLS 用户指南](https://docs.xilinx.com/r/zh-CN/ug1399-vitis-hls)
