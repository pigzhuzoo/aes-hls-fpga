# AES-256 HLS FPGA Accelerator

A high-performance AES-256 ECB encryption/decryption kernel for Xilinx Alveo U200, implemented with Vitis HLS 2021.2.

## Features

- **Standalone Implementation**: No dependency on Vitis Security Library
- **4-Engine Parallel**: Processes 4 AES blocks per cycle
- **512-bit Data Path**: Optimized memory bandwidth utilization
- **DATAFLOW Pipeline**: Overlapped read-encrypt/decrypt-write operations
- **High Throughput**: Up to 8.38 GB/s encryption, 8.30 GB/s decryption on Alveo U200
- **OpenSSL Comparison**: Built-in performance comparison with OpenSSL EVP AES-NI

## Performance

### Encryption Performance

| Data Size | FPGA Kernel | FPGA Total | OpenSSL | Kernel Speedup | Total Speedup |
|-----------|-------------|------------|---------|----------------|---------------|
| 16KB | 0.033 ms | 0.156 ms | ~0.05 ms | 1.5x | 0.3x |
| 64KB | 0.044 ms | 0.174 ms | ~0.08 ms | 1.8x | 0.5x |
| 256KB | 0.065 ms | 0.355 ms | ~0.15 ms | 2.3x | 0.4x |
| 1MB | 0.171 ms | 1.344 ms | ~0.5 ms | 2.9x | 0.4x |
| 4MB | 0.585 ms | 4.550 ms | ~2.0 ms | 3.4x | 0.4x |
| 16MB | 1.996 ms | 15.049 ms | ~8.0 ms | **4.0x** | **0.5x** |

**Peak Throughput**: 8.38 GB/s (FPGA kernel), ~4 GB/s (OpenSSL AES-NI)

### Decryption Performance

| Data Size | FPGA Kernel | FPGA Total | OpenSSL | Kernel Speedup | Total Speedup |
|-----------|-------------|------------|---------|----------------|---------------|
| 16KB | 0.026 ms | 0.157 ms | ~0.05 ms | 1.9x | 0.3x |
| 64KB | 0.041 ms | 0.193 ms | ~0.08 ms | 2.0x | 0.4x |
| 256KB | 0.070 ms | 0.408 ms | ~0.15 ms | 2.1x | 0.4x |
| 1MB | 0.157 ms | 1.291 ms | ~0.5 ms | 3.2x | 0.4x |
| 4MB | 0.534 ms | 4.017 ms | ~2.0 ms | 3.7x | 0.5x |
| 16MB | 2.022 ms | 15.484 ms | ~8.0 ms | **4.0x** | **0.5x** |

**Peak Throughput**: 8.30 GB/s (FPGA kernel), ~4 GB/s (OpenSSL AES-NI)

### Key Findings

- **FPGA Kernel**: 4x faster than OpenSSL AES-NI for large data blocks
- **PCIe Overhead**: Data transfer (H2D/D2H) consumes ~87% of total time
- **Real-world Performance**: With PCIe overhead, FPGA is comparable to OpenSSL
- **Optimization Needed**: For best results, data should stay on FPGA (e.g., SmartNIC architecture)

## Requirements

- Vitis HLS 2021.2
- XRT 2.13.466
- Xilinx Alveo U200
- OpenSSL (for host verification and comparison)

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

# Run performance comparison with OpenSSL
make run_perf_test_encrypt
make run_perf_test_decrypt

# Complete flow
make flow_hw
```

## Project Structure

```
aes_hls/
├── src/
│   ├── kernel/         # HLS kernel source
│   │   ├── aes_encrypt.cpp      # Encryption kernel
│   │   ├── aes_decrypt.cpp      # Decryption kernel
│   │   └── aes.h                # Common header
│   └── host/           # Host programs
│       ├── common/              # Common utilities
│       │   ├── aes_utils.hpp
│       │   └── xcl2.cpp
│       ├── encrypt/
│       │   ├── host_encrypt.cpp
│       │   └── perf_test_encrypt.cpp
│       └── decrypt/
│           ├── host_decrypt.cpp
│           └── perf_test_decrypt.cpp
├── scripts/            # Build scripts
├── build/              # Build output
└── reports/            # Performance reports
```

## Architecture

### Encryption/Decryption Engine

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
│  Load → Encrypt/Decrypt → Store (overlapped)│
└─────────────────────────────────────────────┘
```

### Performance Bottleneck Analysis

```
FPGA Processing Flow (16MB example):
┌──────────┬──────────┬──────────┐
│ H2D      │ Kernel   │ D2H      │
│ 5.6 ms   │ 2.0 ms   │ 7.7 ms   │
│ (37%)    │ (13%)    │ (50%)    │
└──────────┴──────────┴──────────┘
Total: 15.3 ms

OpenSSL Processing Flow:
┌────────────────────────────────┐
│ In-memory processing           │
│ ~8.0 ms                        │
└────────────────────────────────┘
```

## Makefile Commands

| Command | Description |
|---------|-------------|
| `make csim` | C simulation verification |
| `make csynth` | C synthesis to generate RTL |
| `make cosim` | Co-simulation |
| `make hw_emu_encrypt` | Build encryption hardware emulation xclbin |
| `make hw_emu_decrypt` | Build decryption hardware emulation xclbin |
| `make hw_encrypt` | Build encryption hardware xclbin |
| `make hw_decrypt` | Build decryption hardware xclbin |
| `make run_emu_encrypt` | Run encryption hardware emulation |
| `make run_emu_decrypt` | Run decryption hardware emulation |
| `make run_hw_encrypt` | Run encryption hardware test |
| `make run_hw_decrypt` | Run decryption hardware test |
| `make run_perf_test_encrypt` | Run encryption performance test with OpenSSL comparison |
| `make run_perf_test_decrypt` | Run decryption performance test with OpenSSL comparison |
| `make flow_hw` | Complete hardware deployment flow |
| `make clean` | Clean build files |
| `make help` | Display help information |

## Performance Test Reports

After running performance tests, reports are generated in `reports/`:

- `performance_report_encrypt.html` - Encryption performance comparison (visual)
- `performance_report_encrypt.md` - Encryption performance comparison (markdown)
- `performance_report_decrypt.html` - Decryption performance comparison (visual)
- `performance_report_decrypt.md` - Decryption performance comparison (markdown)

## License

Apache License 2.0

## References

- [FIPS 197: Advanced Encryption Standard (AES)](https://csrc.nist.gov/publications/detail/fips/197/final)
- [Vitis HLS User Guide](https://docs.xilinx.com/r/en-US/ug1399-vitis-hls)
- [XRT Documentation](https://xilinx.github.io/XRT/)
