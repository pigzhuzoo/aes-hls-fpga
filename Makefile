############################################################
# AES-256 HLS 项目 Makefile
# 自动化构建流程：csim -> csynth -> hw_emu -> hw
# 支持加密和解密双内核
# 环境要求：Vitis 2021.2, XRT 2.13.466, Alveo U200
############################################################

.PHONY: all csim csim_encrypt csim_decrypt csynth hw_emu hw clean distclean help
.PHONY: host host_encrypt host_decrypt perf_test perf_test_encrypt perf_test_decrypt
.PHONY: run_emu run_emu_encrypt run_emu_decrypt run_hw run_hw_encrypt run_hw_decrypt
.PHONY: flow_csim flow_emu flow_hw reset_fpga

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
HOST_COMMON_DIR := $(HOST_DIR)/common
HOST_ENCRYPT_DIR := $(HOST_DIR)/encrypt
HOST_DECRYPT_DIR := $(HOST_DIR)/decrypt
SCRIPTS_DIR := $(PROJECT_DIR)/scripts
BUILD_DIR := $(PROJECT_DIR)/build
REPORTS_DIR := $(PROJECT_DIR)/reports

DEVICE := xilinx_u200_gen3x16_xdma_2_202110_1
KERNEL_ENCRYPT := aes256_encrypt
KERNEL_DECRYPT := aes256_decrypt

# ============================================================
# 主要目标
# ============================================================

all: help

csim: csim_encrypt csim_decrypt
	@echo "✅ 全部C仿真完成！"

csim_encrypt: | $(BUILD_DIR)
	@echo "=========================================="
	@echo "开始加密内核C仿真 (C Simulation - Encrypt)"
	@echo "=========================================="
	cd $(BUILD_DIR) && $(VITIS_HLS) -f $(SCRIPTS_DIR)/run_csim_encrypt.tcl
	@echo "✅ 加密内核C仿真完成！"

csim_decrypt: | $(BUILD_DIR)
	@echo "=========================================="
	@echo "开始解密内核C仿真 (C Simulation - Decrypt)"
	@echo "=========================================="
	cd $(BUILD_DIR) && $(VITIS_HLS) -f $(SCRIPTS_DIR)/run_csim_decrypt.tcl
	@echo "✅ 解密内核C仿真完成！"

csynth: | $(BUILD_DIR)
	@echo "=========================================="
	@echo "开始高层次综合 (C Synthesis)"
	@echo "=========================================="
	cd $(BUILD_DIR) && $(VITIS_HLS) -f $(SCRIPTS_DIR)/run_csynth.tcl
	@echo "✅ 高层次综合完成！"

hw_emu: $(BUILD_DIR)/aes256.hw_emu.xclbin
	@emconfigutil --platform $(DEVICE) --od $(BUILD_DIR) 2>/dev/null || true
	@echo "✅ 双内核硬件仿真xclbin已生成: $<$"

hw_emu_encrypt: $(BUILD_DIR)/aes256_encrypt.hw_emu.xclbin
	@emconfigutil --platform $(DEVICE) --od $(BUILD_DIR) 2>/dev/null || true
	@echo "✅ 加密硬件仿真xclbin已生成: $<"

hw_emu_decrypt: $(BUILD_DIR)/aes256_decrypt.hw_emu.xclbin
	@emconfigutil --platform $(DEVICE) --od $(BUILD_DIR) 2>/dev/null || true
	@echo "✅ 解密硬件仿真xclbin已生成: $<"

hw: $(BUILD_DIR)/aes256.hw.xclbin
	@echo "✅ 双内核硬件xclbin已生成: $<"

hw_encrypt: $(BUILD_DIR)/aes256_encrypt.hw.xclbin
	@echo "✅ 加密硬件xclbin已生成: $<"

hw_decrypt: $(BUILD_DIR)/aes256_decrypt.hw.xclbin
	@echo "✅ 解密硬件xclbin已生成: $<"

# ============================================================
# 完整流程目标
# ============================================================

flow_csim: csim
	@echo "✅ C仿真流程完成"

flow_emu: csim hw_emu host run_emu
	@echo "✅ 硬件仿真流程完成"

flow_hw: csim hw host run_hw
	@echo "✅ 硬件部署流程完成"

# ============================================================
# xclbin构建规则 - 双内核
# ============================================================

# 编译内核对象文件 - hw_emu
$(BUILD_DIR)/$(KERNEL_ENCRYPT).hw_emu.xo: $(KERNEL_DIR)/aes_encrypt.cpp $(KERNEL_DIR)/aes_common.h $(SCRIPTS_DIR)/vitis_compile.cfg | $(BUILD_DIR)
	@echo "构建加密内核 $(KERNEL_ENCRYPT) (hw_emu)..."
	$(VPP) -t hw_emu --platform $(DEVICE) \
		-c -k $(KERNEL_ENCRYPT) -I$(KERNEL_DIR) \
		--config $(SCRIPTS_DIR)/vitis_compile.cfg \
		-o $@ $<
	@echo "✅ 加密内核编译完成"

$(BUILD_DIR)/$(KERNEL_DECRYPT).hw_emu.xo: $(KERNEL_DIR)/aes_decrypt.cpp $(KERNEL_DIR)/aes_common.h $(SCRIPTS_DIR)/vitis_compile.cfg | $(BUILD_DIR)
	@echo "构建解密内核 $(KERNEL_DECRYPT) (hw_emu)..."
	$(VPP) -t hw_emu --platform $(DEVICE) \
		-c -k $(KERNEL_DECRYPT) -I$(KERNEL_DIR) \
		--config $(SCRIPTS_DIR)/vitis_compile.cfg \
		-o $@ $<
	@echo "✅ 解密内核编译完成"

# 编译内核对象文件 - hw
$(BUILD_DIR)/$(KERNEL_ENCRYPT).hw.xo: $(KERNEL_DIR)/aes_encrypt.cpp $(KERNEL_DIR)/aes_common.h $(SCRIPTS_DIR)/vitis_compile.cfg | $(BUILD_DIR)
	@echo "构建加密内核 $(KERNEL_ENCRYPT) (hw)..."
	$(VPP) -t hw --platform $(DEVICE) \
		-c -k $(KERNEL_ENCRYPT) -I$(KERNEL_DIR) \
		--config $(SCRIPTS_DIR)/vitis_compile.cfg \
		-o $@ $<
	@echo "✅ 加密内核编译完成"

$(BUILD_DIR)/$(KERNEL_DECRYPT).hw.xo: $(KERNEL_DIR)/aes_decrypt.cpp $(KERNEL_DIR)/aes_common.h $(SCRIPTS_DIR)/vitis_compile.cfg | $(BUILD_DIR)
	@echo "构建解密内核 $(KERNEL_DECRYPT) (hw)..."
	$(VPP) -t hw --platform $(DEVICE) \
		-c -k $(KERNEL_DECRYPT) -I$(KERNEL_DIR) \
		--config $(SCRIPTS_DIR)/vitis_compile.cfg \
		-o $@ $<
	@echo "✅ 解密内核编译完成"

# 链接加密内核xclbin - hw_emu
$(BUILD_DIR)/aes256_encrypt.hw_emu.xclbin: $(BUILD_DIR)/$(KERNEL_ENCRYPT).hw_emu.xo $(SCRIPTS_DIR)/vitis_encrypt.cfg
	@echo "链接加密内核 (hw_emu)..."
	$(VPP) -t hw_emu --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_encrypt.cfg \
		-o $@ $<
	@echo "✅ 加密xclbin构建完成: $@"

# 链接解密内核xclbin - hw_emu
$(BUILD_DIR)/aes256_decrypt.hw_emu.xclbin: $(BUILD_DIR)/$(KERNEL_DECRYPT).hw_emu.xo $(SCRIPTS_DIR)/vitis_decrypt.cfg
	@echo "链接解密内核 (hw_emu)..."
	$(VPP) -t hw_emu --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_decrypt.cfg \
		-o $@ $<
	@echo "✅ 解密xclbin构建完成: $@"

# 链接加密内核xclbin - hw
$(BUILD_DIR)/aes256_encrypt.hw.xclbin: $(BUILD_DIR)/$(KERNEL_ENCRYPT).hw.xo $(SCRIPTS_DIR)/vitis_encrypt.cfg
	@echo "链接加密内核 (hw)..."
	$(VPP) -t hw --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_encrypt.cfg \
		-o $@ $<
	@echo "✅ 加密xclbin构建完成: $@"

# 链接解密内核xclbin - hw
$(BUILD_DIR)/aes256_decrypt.hw.xclbin: $(BUILD_DIR)/$(KERNEL_DECRYPT).hw.xo $(SCRIPTS_DIR)/vitis_decrypt.cfg
	@echo "链接解密内核 (hw)..."
	$(VPP) -t hw --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_decrypt.cfg \
		-o $@ $<
	@echo "✅ 解密xclbin构建完成: $@"

# 链接双内核xclbin - hw_emu
$(BUILD_DIR)/aes256.hw_emu.xclbin: $(BUILD_DIR)/$(KERNEL_ENCRYPT).hw_emu.xo $(BUILD_DIR)/$(KERNEL_DECRYPT).hw_emu.xo $(SCRIPTS_DIR)/vitis_both.cfg
	@echo "链接双内核 (hw_emu)..."
	$(VPP) -t hw_emu --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_both.cfg \
		-o $@ $(BUILD_DIR)/$(KERNEL_ENCRYPT).hw_emu.xo $(BUILD_DIR)/$(KERNEL_DECRYPT).hw_emu.xo
	@echo "✅ 双内核xclbin构建完成: $@"

# 链接双内核xclbin - hw
$(BUILD_DIR)/aes256.hw.xclbin: $(BUILD_DIR)/$(KERNEL_ENCRYPT).hw.xo $(BUILD_DIR)/$(KERNEL_DECRYPT).hw.xo $(SCRIPTS_DIR)/vitis_both.cfg
	@echo "链接双内核 (hw)..."
	$(VPP) -t hw --platform $(DEVICE) -l \
		--config $(SCRIPTS_DIR)/vitis_both.cfg \
		-o $@ $(BUILD_DIR)/$(KERNEL_ENCRYPT).hw.xo $(BUILD_DIR)/$(KERNEL_DECRYPT).hw.xo
	@echo "✅ 双内核xclbin构建完成: $@"

# ============================================================
# 主机程序构建
# ============================================================

host: host_encrypt host_decrypt
	@echo "✅ 全部主机程序编译完成！"

host_encrypt: | $(BUILD_DIR)
	@echo "编译加密主机程序..."
	g++ -std=c++14 -O2 \
		-I$(XILINX_XRT)/include -I$(HOST_COMMON_DIR) \
		$(HOST_ENCRYPT_DIR)/host_encrypt.cpp $(HOST_COMMON_DIR)/xcl2.cpp \
		-o $(BUILD_DIR)/host_encrypt \
		-L$(XILINX_XRT)/lib \
		-lxilinxopencl -lcrypto -lrt -lpthread -lstdc++
	@echo "✅ 加密主机程序编译完成: $(BUILD_DIR)/host_encrypt"

host_decrypt: | $(BUILD_DIR)
	@echo "编译解密主机程序..."
	g++ -std=c++14 -O2 \
		-I$(XILINX_XRT)/include -I$(HOST_COMMON_DIR) \
		$(HOST_DECRYPT_DIR)/host_decrypt.cpp $(HOST_COMMON_DIR)/xcl2.cpp \
		-o $(BUILD_DIR)/host_decrypt \
		-L$(XILINX_XRT)/lib \
		-lxilinxopencl -lcrypto -lrt -lpthread -lstdc++
	@echo "✅ 解密主机程序编译完成: $(BUILD_DIR)/host_decrypt"

# ============================================================
# 运行与测试
# ============================================================

run_emu_encrypt: host_encrypt hw_emu_encrypt
	@if [ ! -f "$(BUILD_DIR)/aes256_encrypt.hw_emu.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_emu_encrypt'"; exit 1; \
	fi
	@echo "运行加密硬件仿真..."
	cd $(BUILD_DIR) && XCL_EMULATION_MODE=hw_emu ./host_encrypt aes256_encrypt.hw_emu.xclbin

run_emu_decrypt: host_decrypt hw_emu_decrypt
	@if [ ! -f "$(BUILD_DIR)/aes256_decrypt.hw_emu.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_emu_decrypt'"; exit 1; \
	fi
	@echo "运行解密硬件仿真..."
	cd $(BUILD_DIR) && XCL_EMULATION_MODE=hw_emu ./host_decrypt aes256_decrypt.hw_emu.xclbin

run_emu: run_emu_encrypt run_emu_decrypt

run_hw_encrypt: host_encrypt hw_encrypt
	@if [ ! -f "$(BUILD_DIR)/aes256_encrypt.hw.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_encrypt'"; exit 1; \
	fi
	@echo "运行加密硬件测试..."
	cd $(BUILD_DIR) && ./host_encrypt aes256_encrypt.hw.xclbin

run_hw_decrypt: host_decrypt hw_decrypt
	@if [ ! -f "$(BUILD_DIR)/aes256_decrypt.hw.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_decrypt'"; exit 1; \
	fi
	@echo "运行解密硬件测试..."
	cd $(BUILD_DIR) && ./host_decrypt aes256_decrypt.hw.xclbin

run_hw: run_hw_encrypt run_hw_decrypt

# ============================================================
# 性能测试程序构建
# ============================================================

perf_test: perf_test_encrypt perf_test_decrypt
	@echo "✅ 全部性能测试程序编译完成！"

perf_test_encrypt: | $(BUILD_DIR)
	@echo "编译加密性能测试程序..."
	g++ -std=c++14 -O2 \
		-I$(XILINX_XRT)/include -I$(HOST_COMMON_DIR) \
		$(HOST_ENCRYPT_DIR)/perf_test_encrypt.cpp $(HOST_COMMON_DIR)/xcl2.cpp \
		-o $(BUILD_DIR)/perf_test_encrypt \
		-L$(XILINX_XRT)/lib \
		-lxilinxopencl -lcrypto -lrt -lpthread -lstdc++
	@echo "✅ 加密性能测试程序编译完成: $(BUILD_DIR)/perf_test_encrypt"

perf_test_decrypt: | $(BUILD_DIR)
	@echo "编译解密性能测试程序..."
	g++ -std=c++14 -O2 \
		-I$(XILINX_XRT)/include -I$(HOST_COMMON_DIR) \
		$(HOST_DECRYPT_DIR)/perf_test_decrypt.cpp $(HOST_COMMON_DIR)/xcl2.cpp \
		-o $(BUILD_DIR)/perf_test_decrypt \
		-L$(XILINX_XRT)/lib \
		-lxilinxopencl -lcrypto -lrt -lpthread -lstdc++
	@echo "✅ 解密性能测试程序编译完成: $(BUILD_DIR)/perf_test_decrypt"

# ============================================================
# 运行性能测试
# ============================================================

run_perf_test_encrypt: perf_test_encrypt
	@if [ ! -f "$(BUILD_DIR)/aes256_encrypt.hw.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_encrypt'"; exit 1; \
	fi
	@echo "运行加密性能测试..."
	cd $(BUILD_DIR) && ./perf_test_encrypt aes256_encrypt.hw.xclbin

run_perf_test_decrypt: perf_test_decrypt
	@if [ ! -f "$(BUILD_DIR)/aes256_decrypt.hw.xclbin" ]; then \
		echo "错误: 请先运行 'make hw_decrypt'"; exit 1; \
	fi
	@echo "运行解密性能测试..."
	cd $(BUILD_DIR) && ./perf_test_decrypt aes256_decrypt.hw.xclbin

run_perf_test: run_perf_test_encrypt run_perf_test_decrypt

reset_fpga:
	@echo "重置FPGA..."
	-xbutil reset --device 0000:5e:00.1 --force 2>/dev/null || \
	xbutil reset --device 0000:5e:00.0 --force 2>/dev/null || \
	echo "请手动重置FPGA: xbutil reset --device <bdf>"
	@echo "✅ FPGA已重置"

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
	@echo "✅ 完全清理完成"

# ============================================================
# 帮助
# ============================================================

help:
	@echo "=========================================="
	@echo "AES-256 HLS 项目构建系统"
	@echo "支持加密和解密双内核"
	@echo "=========================================="
	@echo ""
	@echo "【C仿真】"
	@echo "  make csim          - 运行加密和解密C仿真"
	@echo "  make csim_encrypt  - 仅运行加密内核C仿真"
	@echo "  make csim_decrypt  - 仅运行解密内核C仿真"
	@echo ""
	@echo "【开发流程】"
	@echo "  make csynth        - C综合 (生成RTL)"
	@echo "  make hw_emu        - 构建双内核硬件仿真xclbin"
	@echo "  make hw_emu_encrypt - 仅构建加密硬件仿真xclbin"
	@echo "  make hw_emu_decrypt - 仅构建解密硬件仿真xclbin"
	@echo "  make hw            - 构建双内核硬件xclbin"
	@echo "  make hw_encrypt    - 仅构建加密硬件xclbin"
	@echo "  make hw_decrypt    - 仅构建解密硬件xclbin"
	@echo ""
	@echo "【完整流程】"
	@echo "  make flow_csim     - C仿真流程"
	@echo "  make flow_emu      - 硬件仿真流程"
	@echo "  make flow_hw       - 硬件部署流程"
	@echo ""
	@echo "【主机程序】"
	@echo "  make host          - 编译加密和解密主机程序"
	@echo "  make host_encrypt  - 仅编译加密主机程序"
	@echo "  make host_decrypt  - 仅编译解密主机程序"
	@echo ""
	@echo "【性能测试程序】"
	@echo "  make perf_test         - 编译加密和解密性能测试程序"
	@echo "  make perf_test_encrypt - 仅编译加密性能测试程序"
	@echo "  make perf_test_decrypt - 仅编译解密性能测试程序"
	@echo ""
	@echo "【运行测试】"
	@echo "  make run_emu       - 运行加密和解密硬件仿真"
	@echo "  make run_emu_encrypt - 仅运行加密硬件仿真"
	@echo "  make run_emu_decrypt - 仅运行解密硬件仿真"
	@echo "  make run_hw        - 运行加密和解密硬件测试"
	@echo "  make run_hw_encrypt  - 仅运行加密硬件测试"
	@echo "  make run_hw_decrypt  - 仅运行解密硬件测试"
	@echo "  make run_perf_test   - 运行加密和解密性能测试"
	@echo "  make run_perf_test_encrypt - 仅运行加密性能测试"
	@echo "  make run_perf_test_decrypt - 仅运行解密性能测试"
	@echo ""
	@echo "【工具】"
	@echo "  make reset_fpga    - 重置FPGA"
	@echo "  make clean         - 清理构建文件"
	@echo "  make distclean     - 完全清理"
	@echo ""
	@echo "【项目结构】"
	@echo "  src/kernel/        - 内核源代码"
	@echo "    aes_common.h     - 共享常量和类型"
	@echo "    aes_encrypt.*    - 加密内核"
	@echo "    aes_decrypt.*    - 解密内核"
	@echo "    testbench_encrypt.cpp  - 加密测试平台"
	@echo "    testbench_decrypt.cpp  - 解密测试平台"
	@echo "  src/host/          - 主机程序"
	@echo "    common/          - 公共工具"
	@echo "      aes_utils.hpp  - 公共头文件"
	@echo "      xcl2.cpp/hpp   - XRT工具"
	@echo "    encrypt/         - 加密主机程序"
	@echo "      host_encrypt.cpp     - 加密测试程序"
	@echo "      perf_test_encrypt.cpp - 加密性能测试"
	@echo "    decrypt/         - 解密主机程序"
	@echo "      host_decrypt.cpp     - 解密测试程序"
	@echo "      perf_test_decrypt.cpp - 解密性能测试"
	@echo "  scripts/           - 构建脚本"
	@echo "  build/             - 构建输出"
	@echo "  reports/           - 性能报告"
	@echo ""
	@echo "【内核说明】"
	@echo "  aes256_encrypt     - AES-256 ECB加密内核"
	@echo "  aes256_decrypt     - AES-256 ECB解密内核"
	@echo "=========================================="
