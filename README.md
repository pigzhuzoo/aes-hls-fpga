# AES-256 HLS FPGA Accelerator

A high-performance AES-256 ECB encryption kernel for Xilinx Alveo U200, implemented with Vitis HLS 2021.2.

## Features

- **Standalone Implementation**: No dependency on Vitis Security Library
- **4-Engine Parallel**: Processes 4 AES blocks per cycle
- **512-bit Data Path**: Optimized memory bandwidth utilization
- **DATAFLOW Pipeline**: Overlapped read-encrypt-write operations
- **High Throughput**: Up to 8.38 GB/s on Alveo U200

## Performance

| Data Size | Throughput | Blocks/sec |
|-----------|------------|------------|
| 4KB | 0.03 GB/s | 1.71M |
| 16KB | 0.15 GB/s | 9.53M |
| 64KB | 0.56 GB/s | 35.0M |
| 256KB | 1.66 GB/s | 104M |
| 1MB | 4.35 GB/s | 272M |
| 4MB | 6.04 GB/s | 378M |
| 16MB | **8.38 GB/s** | **524M** |

## Requirements

- Vitis HLS 2021.2
- XRT 2.13.466
- Xilinx Alveo U200
- OpenSSL (for host verification)

## Quick Start

```bash
# C Simulation
make csim

# Build hardware emulation
make hw_emu
make run_emu

# Build hardware and run performance test
make hw
make run_perf_test

# Complete flow
make flow_hw
```

## Project Structure

```
aes_hls/
├── src/
│   ├── kernel/         # HLS kernel source
│   │   ├── aes_hls.cpp
│   │   └── testbench.cpp
│   └── host/           # Host programs
│       ├── host.cpp
│       ├── perf_test.cpp
│       └── xcl2.cpp
├── scripts/            # Build scripts
├── build/              # Build output
└── reports/            # Performance reports
```

## Architecture

```
┌─────────────────────────────────────────────┐
│            4-Engine Parallel AES             │
├─────────────────────────────────────────────┤
│  Engine 0: SubBytes → ShiftRows → MixColumns│
│  Engine 1: SubBytes → ShiftRows → MixColumns│
│  Engine 2: SubBytes → ShiftRows → MixColumns│
│  Engine 3: SubBytes → ShiftRows → MixColumns│
├─────────────────────────────────────────────┤
│         DATAFLOW Pipeline (II=1)            │
│  Load → Encrypt → Store (overlapped)        │
└─────────────────────────────────────────────┘
```

## License

Apache License 2.0

## References

- [FIPS 197: Advanced Encryption Standard (AES)](https://csrc.nist.gov/publications/detail/fips/197/final)
- [Vitis HLS User Guide](https://docs.xilinx.com/r/en-US/ug1399-vitis-hls)
