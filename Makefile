############################################################
# AES-256 HLS 项目 Makefile
# 自动化构建流程：csim -> csynth -> cosim -> hw_emu -> hw
# 环境要求：Vitis 2021.2, XRT 2.13.466, Alveo U200
############################################################

.PHONY: all csim csynth cosim hw_emu hw clean distclean help
.PHONY: host perf_test run_emu run_hw run_perf_test
.PHONY: flow_csim flow_emu flow_hw reset_fpga open_report

# ============================================================
# 环境变量配置
# ============================================================

VITIS_HLS ?= vitis_hls
VPP ?= v++
XILINX_XRT ?= /opt/xilinx/xrt

PROJECT_DIR := $(CURDIR)
SRC_DIR := $(PROJECT_DIR)/src
KERNEL_DIR := $(SRC_DIR)/kernel
HOST_DIR := $(SRC_DIR)/host
SCRIPTS_DIR := $(PROJECT_DIR)/scripts
BUILD_DIR := $(PROJECT_DIR)/build
REPORTS_DIR := $(PROJECT_DIR)/reports

DEVICE := xilinx_u200_gen3x16_xdma_2_202110_1
KERNEL_NAME := aes256_hls
TARGET ?= hw
XCLBIN = $(BUILD_DIR)/$(KERNEL_NAME).$(TARGET).xclbin

# ============================================================
# 主要目标
# ============================================================

all: help

csim: | $(BUILD_DIR)
	@echo "=========================================="
	@echo "开始C仿真 (C Simulation)"
	@echo "=========================================="
	cd $(BUILD_DIR) && $(VITIS_HLS) -f $(SCRIPTS_DIR)/run_csim.tcl
	@echo "✅ C仿真完成！"

csynth: | $(BUILD_DIR)
	@echo "=========================================="
	@echo "开始高层次综合 (C Synthesis)"
	@echo "=========================================="
	cd $(BUILD_DIR) && $(VITIS_HLS) -f $(SCRIPTS_DIR)/run_csynth.tcl
	@echo "✅ 高层次综合完成！"

cosim: | $(BUILD_DIR)
	@echo "=========================================="
	@echo "开始协同仿真 (Co-Simulation)"
	@echo "=========================================="
	cd $(BUILD_DIR) && bash $(SCRIPTS_DIR)/run_cosim_wrapper.sh -f $(SCRIPTS_DIR)/run_cosim.tcl
	@echo "✅ 协同仿真完成！"

hw_emu: TARGET = hw_emu
hw_emu: $(XCLBIN)
	@emconfigutil --platform $(DEVICE) --od $(BUILD_DIR) 2>/dev/null || true
	@echo "✅ 硬件仿真xclbin已生成: $(XCLBIN)"

hw: TARGET = hw
hw: $(XCLBIN)
	@echo "✅ 硬件xclbin已生成: $(XCLBIN)"

# ============================================================
# 完整流程目标
# ============================================================

flow_csim: csim
	@echo "✅ C仿真流程完成"

flow_emu: csim hw_emu host run_emu
	@echo "✅ 硬件仿真流程完成"

flow_hw: csim hw perf_test run_perf_test
	@echo "✅ 硬件部署流程完成"

# ============================================================
# xclbin构建规则
# ============================================================

$(XCLBIN): $(KERNEL_DIR)/*.cpp $(SCRIPTS_DIR)/vitis_build.cfg | $(BUILD_DIR)
	@echo "构建xclbin (目标: $(TARGET))..."
	$(VPP) -t $(TARGET) --platform $(DEVICE) \
		-c -k $(KERNEL_NAME) -I$(KERNEL_DIR) \
		--config $(SCRIPTS_DIR)/vitis_build.cfg \
		-o $(BUILD_DIR)/$(KERNEL_NAME).$(TARGET).xo \
		$(KERNEL_DIR)/aes_hls.cpp
	$(VPP) -t $(TARGET) --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_build.cfg \
		-o $(XCLBIN) \
		$(BUILD_DIR)/$(KERNEL_NAME).$(TARGET).xo
	@echo "✅ xclbin构建完成: $(XCLBIN)"

# ============================================================
# 主机程序构建
# ============================================================

host: | $(BUILD_DIR)
	@echo "编译主机程序..."
	g++ -std=c++14 -O2 \
		-I$(XILINX_XRT)/include -I$(HOST_DIR) \
		$(HOST_DIR)/host.cpp $(HOST_DIR)/xcl2.cpp \
		-o $(BUILD_DIR)/host \
		-L$(XILINX_XRT)/lib \
		-lxilinxopencl -lcrypto -lrt -lpthread -lstdc++
	@echo "✅ 主机程序编译完成"

perf_test: | $(BUILD_DIR)
	@echo "编译性能测试程序..."
	g++ -std=c++14 -O2 \
		-I$(XILINX_XRT)/include -I$(HOST_DIR) \
		$(HOST_DIR)/perf_test.cpp $(HOST_DIR)/xcl2.cpp \
		-o $(BUILD_DIR)/perf_test \
		-L$(XILINX_XRT)/lib \
		-lxilinxopencl -lcrypto -lrt -lpthread -lstdc++
	@echo "✅ 性能测试程序编译完成"

# ============================================================
# 运行与测试
# ============================================================

run_emu: host
	@if [ ! -f "$(BUILD_DIR)/$(KERNEL_NAME).hw_emu.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_emu'"; exit 1; \
	fi
	@echo "运行硬件仿真..."
	cd $(BUILD_DIR) && XCL_EMULATION_MODE=hw_emu ./host $(KERNEL_NAME).hw_emu.xclbin

run_hw: host
	@if [ ! -f "$(BUILD_DIR)/$(KERNEL_NAME).hw.xclbin" ]; then \
		echo "错误: 请先运行 'make hw'"; exit 1; \
	fi
	@echo "运行硬件测试..."
	cd $(BUILD_DIR) && sudo ./host $(KERNEL_NAME).hw.xclbin

run_perf_test: perf_test
	@if [ ! -f "$(BUILD_DIR)/$(KERNEL_NAME).hw.xclbin" ]; then \
		echo "错误: 请先运行 'make hw'"; exit 1; \
	fi
	@echo "运行性能测试..."
	cd $(BUILD_DIR) && sudo $(SCRIPTS_DIR)/run_perf_test.sh

reset_fpga:
	@echo "重置FPGA..."
	-sudo xbutil reset --device 0000:5e:00.1 --force 2>/dev/null || \
	sudo xbutil reset --device 0000:5e:00.0 --force 2>/dev/null || \
	echo "请手动重置FPGA: sudo xbutil reset --device <bdf>"
	@echo "✅ FPGA已重置"

open_report:
	@if [ -f "$(REPORTS_DIR)/performance_report.html" ]; then \
		xdg-open $(REPORTS_DIR)/performance_report.html 2>/dev/null || \
		echo "报告位置: $(REPORTS_DIR)/performance_report.html"; \
	else \
		echo "报告不存在，请先运行性能测试"; \
	fi

# ============================================================
# 目录创建
# ============================================================

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(REPORTS_DIR):
	@mkdir -p $(REPORTS_DIR)

# ============================================================
# 清理
# ============================================================

clean:
	@echo "清理构建文件..."
	rm -rf $(BUILD_DIR) _x .Xil
	rm -f *.log *.jou xcd.log xrc.log
	rm -f device_trace_*.csv summary.csv xrt.run_summary
	rm -f v++_*.backup.log
	@echo "✅ 清理完成 (reports/ 保留)"

distclean: clean
	@echo "完全清理..."
	rm -rf $(REPORTS_DIR)
	rm -f test_endian test_hls_endian test_openssl
	@echo "✅ 完全清理完成"

# ============================================================
# 帮助
# ============================================================

help:
	@echo "=========================================="
	@echo "AES-256 HLS 项目构建系统"
	@echo "=========================================="
	@echo ""
	@echo "【开发流程】"
	@echo "  make csim        - C仿真 (验证算法)"
	@echo "  make csynth      - C综合 (生成RTL)"
	@echo "  make cosim       - 协同仿真 (C/RTL验证)"
	@echo "  make hw_emu      - 构建硬件仿真xclbin"
	@echo "  make hw          - 构建硬件xclbin"
	@echo ""
	@echo "【完整流程】"
	@echo "  make flow_csim   - C仿真流程"
	@echo "  make flow_emu    - 硬件仿真流程"
	@echo "  make flow_hw     - 硬件部署+性能测试"
	@echo ""
	@echo "【运行测试】"
	@echo "  make host        - 编译主机程序"
	@echo "  make perf_test   - 编译性能测试程序"
	@echo "  make run_emu     - 运行硬件仿真"
	@echo "  make run_hw      - 运行硬件测试"
	@echo "  make run_perf_test - 运行性能测试"
	@echo ""
	@echo "【工具】"
	@echo "  make reset_fpga  - 重置FPGA"
	@echo "  make open_report - 打开性能报告"
	@echo "  make clean       - 清理构建文件"
	@echo "  make distclean   - 完全清理"
	@echo ""
	@echo "【项目结构】"
	@echo "  src/kernel/      - 内核源代码"
	@echo "  src/host/        - 主机程序"
	@echo "  scripts/         - 构建脚本"
	@echo "  build/           - 构建输出"
	@echo "  reports/         - 性能报告"
	@echo "=========================================="
