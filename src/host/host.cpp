/**
 * AES-256 HLS 主机程序
 * 用于控制FPGA内核执行 - 带性能测试和完整验证功能
 */

#include <iostream>
#include <vector>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <chrono>
#include <numeric>
#include <openssl/aes.h>
#include <openssl/evp.h>
#include "xcl2.hpp"

// 性能统计结构体
struct PerformanceStats {
    double kernel_time_ms;      // 内核执行时间（毫秒）
    double h2d_time_ms;         // 主机到设备传输时间
    double d2h_time_ms;         // 设备到主机传输时间
    double total_time_ms;       // 总时间
    double throughput_gbps;     // AES吞吐量（Gbps）
    double bandwidth_gbps;      // 内存带宽（GB/s）
    double blocks_per_sec;      // 数据块处理速度
};

// 使用OpenSSL进行AES-256 ECB加密（参考实现）
bool aes256_encrypt_openssl(const unsigned char* plaintext,
                              const unsigned char* key,
                              unsigned char* ciphertext,
                              int block_count) {
    EVP_CIPHER_CTX* ctx;
    int len;
    int ciphertext_len;

    // 创建并初始化上下文
    if (!(ctx = EVP_CIPHER_CTX_new())) {
        std::cerr << "错误: 无法创建EVP上下文" << std::endl;
        return false;
    }

    // 初始化加密操作 - AES-256 ECB
    if (1 != EVP_EncryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        std::cerr << "错误: 无法初始化加密" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    // 禁用填充（我们使用16字节对齐的块）
    EVP_CIPHER_CTX_set_padding(ctx, 0);

    // 加密数据
    int total_len = block_count * 16;
    if (1 != EVP_EncryptUpdate(ctx, ciphertext, &len, plaintext, total_len)) {
        std::cerr << "错误: 加密失败" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    ciphertext_len = len;

    // 完成加密（ECB模式下不会有额外数据）
    if (1 != EVP_EncryptFinal_ex(ctx, ciphertext + len, &len)) {
        std::cerr << "错误: 加密完成失败" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    ciphertext_len += len;

    // 清理
    EVP_CIPHER_CTX_free(ctx);

    return (ciphertext_len == total_len);
}

// NIST标准测试向量 - 只使用一个简化的测试向量
static const unsigned char nist_plaintext[16] = {
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
    0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
};
static const unsigned char nist_key[32] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f
};
static const unsigned char nist_expected[16] = {
    0x8e, 0xa2, 0xb7, 0xca, 0x51, 0x67, 0x45, 0xbf,
    0xea, 0xfc, 0x49, 0x90, 0x4b, 0x49, 0x60, 0x89
};

// 测试数据生成 - 使用NIST向量扩展（小端格式，与Vitis库一致）
void generate_test_data(std::vector<unsigned char>& plaintext,
                       std::vector<unsigned char>& key,
                       int block_count) {
    plaintext.resize(block_count * 16);
    key.resize(32);
    
    // 使用NIST向量的密钥
    memcpy(key.data(), nist_key, 32);
    
    // 使用重复的NIST向量填充测试数据
    for (int i = 0; i < block_count; i++) {
        memcpy(plaintext.data() + i * 16, nist_plaintext, 16);
    }
}

// 生成OpenSSL参考加密结果
void generate_expected_result(const std::vector<unsigned char>& plaintext,
                              const std::vector<unsigned char>& key,
                              std::vector<unsigned char>& expected,
                              int block_count) {
    expected.resize(plaintext.size());
    aes256_encrypt_openssl(plaintext.data(), key.data(), expected.data(), block_count);
}

// 获取OpenCL事件执行时间（纳秒）
cl_ulong getEventDuration(cl::Event& event) {
    cl_ulong start, end;
    event.getProfilingInfo(CL_PROFILING_COMMAND_START, &start);
    event.getProfilingInfo(CL_PROFILING_COMMAND_END, &end);
    return end - start;
}

// 打印性能报告
void printPerformanceReport(const PerformanceStats& stats, int block_count, size_t data_size) {
    std::cout << "\n==========================================" << std::endl;
    std::cout << "           性能测试报告" << std::endl;
    std::cout << "==========================================" << std::endl;
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "数据传输:" << std::endl;
    std::cout << "  主机到设备 (H2D): " << stats.h2d_time_ms << " ms" << std::endl;
    std::cout << "  设备到主机 (D2H): " << stats.d2h_time_ms << " ms" << std::endl;
    std::cout << "内核执行:" << std::endl;
    std::cout << "  执行时间: " << stats.kernel_time_ms << " ms" << std::endl;
    std::cout << "  总时间:   " << stats.total_time_ms << " ms" << std::endl;
    std::cout << "\n性能指标:" << std::endl;
    std::cout << "  AES吞吐量: " << std::setprecision(2) << stats.throughput_gbps << " Gbps" << std::endl;
    std::cout << "  内存带宽:  " << std::setprecision(2) << stats.bandwidth_gbps << " GB/s" << std::endl;
    std::cout << "  处理速度:  " << std::setprecision(0) << stats.blocks_per_sec << " blocks/秒" << std::endl;
    std::cout << "==========================================" << std::endl;
}

// 运行单次测试
PerformanceStats runTest(cl::CommandQueue& queue, cl::Kernel& kernel,
                         cl::Buffer& buffer_in, cl::Buffer& buffer_out, cl::Buffer& buffer_key,
                         std::vector<unsigned char>& plaintext, std::vector<unsigned char>& key,
                         std::vector<unsigned char>& ciphertext,
                         int block_count, size_t data_size) {
    PerformanceStats stats;
    cl::Event h2d_event_in, h2d_event_key, kernel_event, d2h_event;
    
    // 传输数据到设备（H2D）- 直接使用原始数据
    queue.enqueueWriteBuffer(buffer_in, CL_FALSE, 0, data_size, plaintext.data(), nullptr, &h2d_event_in);
    queue.enqueueWriteBuffer(buffer_key, CL_FALSE, 0, 32, key.data(), nullptr, &h2d_event_key);
    queue.finish();
    
    cl_ulong h2d_time = getEventDuration(h2d_event_in) + getEventDuration(h2d_event_key);
    stats.h2d_time_ms = h2d_time / 1e6;  // 转换为毫秒
    
    // 执行内核
    queue.enqueueTask(kernel, nullptr, &kernel_event);
    queue.finish();
    
    cl_ulong kernel_time = getEventDuration(kernel_event);
    stats.kernel_time_ms = kernel_time / 1e6;
    
    // 读取结果（D2H）
    queue.enqueueReadBuffer(buffer_out, CL_FALSE, 0, data_size, ciphertext.data(), nullptr, &d2h_event);
    queue.finish();
    
    cl_ulong d2h_time = getEventDuration(d2h_event);
    stats.d2h_time_ms = d2h_time / 1e6;
    
    // 计算总时间
    stats.total_time_ms = stats.h2d_time_ms + stats.kernel_time_ms + stats.d2h_time_ms;
    
    // 计算性能指标
    // AES吞吐量: 每个块128位 = 16字节
    double total_bits = block_count * 128.0;
    stats.throughput_gbps = (total_bits / stats.kernel_time_ms) / 1e6;  // Gbps
    
    // 内存带宽: 读取输入+密钥，写入输出
    double total_bytes = data_size + 32 + data_size;
    stats.bandwidth_gbps = (total_bytes / (stats.h2d_time_ms + stats.d2h_time_ms)) / 1e6;  // GB/s
    
    // 数据块处理速度
    stats.blocks_per_sec = block_count / (stats.kernel_time_ms / 1000.0);
    
    return stats;
}

// 验证结果
bool verify_result(const std::vector<unsigned char>& ciphertext,
                   const std::vector<unsigned char>& expected,
                   int block_count) {
    int mismatch_count = 0;
    int first_mismatch = -1;
    
    for (int i = 0; i < block_count * 16; i++) {
        if (ciphertext[i] != expected[i]) {
            mismatch_count++;
            if (first_mismatch == -1) {
                first_mismatch = i;
            }
        }
    }
    
    if (mismatch_count == 0) {
        std::cout << "\n✓ 验证通过！所有块加密正确。" << std::endl;
        return true;
    } else {
        std::cout << "\n✗ 验证失败！发现 " << mismatch_count << " 个字节不匹配。" << std::endl;
        if (first_mismatch != -1) {
            std::cout << "  第一个不匹配位置: 字节 " << first_mismatch << std::endl;
            std::cout << "  HLS输出:  ";
            for (int i = 0; i < 16; i++) {
                int idx = first_mismatch / 16 * 16 + i;
                printf("%02x ", ciphertext[idx]);
            }
            std::cout << std::endl;
            std::cout << "  预期结果: ";
            for (int i = 0; i < 16; i++) {
                int idx = first_mismatch / 16 * 16 + i;
                printf("%02x ", expected[idx]);
            }
            std::cout << std::endl;
        }
        return false;
    }
}

int main(int argc, char** argv) {
    // 检查参数
    if (argc < 2 || argc > 4) {
        std::cout << "使用方法: " << argv[0] << " <XCLBIN文件> [数据块数] [测试批次]" << std::endl;
        std::cout << "  默认数据块数: 1024" << std::endl;
        std::cout << "  默认测试批次: 1" << std::endl;
        return EXIT_FAILURE;
    }
    
    std::string binaryFile = argv[1];
    int block_count = (argc >= 3) ? std::atoi(argv[2]) : 1024;
    int num_iterations = (argc >= 4) ? std::atoi(argv[3]) : 1;
    size_t data_size = block_count * 16;  // 总字节数
    
    std::cout << "==========================================" << std::endl;
    std::cout << "AES-256 HLS 主机程序（完整验证版）" << std::endl;
    std::cout << "XCLBIN文件: " << binaryFile << std::endl;
    std::cout << "数据块数: " << block_count << std::endl;
    std::cout << "总数据量: " << data_size << " 字节 (" << (data_size / 1024.0 / 1024.0) << " MB)" << std::endl;
    std::cout << "测试批次: " << num_iterations << std::endl;
    std::cout << "==========================================" << std::endl;
    
    try {
        // 生成测试数据
        std::vector<unsigned char> plaintext, key;
        generate_test_data(plaintext, key, block_count);
        std::vector<unsigned char> ciphertext(data_size);
        
        // 生成OpenSSL参考结果
        std::cout << "\n生成OpenSSL参考加密结果..." << std::endl;
        std::vector<unsigned char> expected;
        generate_expected_result(plaintext, key, expected, block_count);
        std::cout << "参考结果生成完成。" << std::endl;
        
        // OpenCL对象
        cl::Context context;
        cl::CommandQueue queue;
        cl::Kernel kernel;
        cl::Program program;
        
        // 获取设备
        auto devices = xcl::get_xil_devices();
        auto device = devices[0];
        
        // 创建上下文和命令队列（启用性能分析）
        context = cl::Context(device);
        queue = cl::CommandQueue(context, device, CL_QUEUE_PROFILING_ENABLE);
        
        // 加载二进制文件
        auto fileBuf = xcl::read_binary_file(binaryFile);
        cl::Program::Binaries bins;
        bins.push_back({fileBuf.data(), fileBuf.size()});
        devices.resize(1);
        program = cl::Program(context, devices, bins);
        
        // 创建内核
        kernel = cl::Kernel(program, "aes256_hls");
        
        // 分配设备内存
        cl::Buffer buffer_in(context, CL_MEM_READ_ONLY, data_size);
        cl::Buffer buffer_out(context, CL_MEM_WRITE_ONLY, data_size);
        cl::Buffer buffer_key(context, CL_MEM_READ_ONLY, 32);
        
        // 设置内核参数
        kernel.setArg(0, buffer_in);
        kernel.setArg(1, buffer_out);
        kernel.setArg(2, buffer_key);
        kernel.setArg(3, block_count);
        
        // 执行多次测试
        std::vector<PerformanceStats> all_stats;
        bool verification_passed = true;
        
        for (int iter = 0; iter < num_iterations; iter++) {
            if (num_iterations > 1) {
                std::cout << "\n--- 测试批次 " << (iter + 1) << "/" << num_iterations << " ---" << std::endl;
            }
            
            PerformanceStats stats = runTest(queue, kernel, buffer_in, buffer_out, buffer_key,
                                             plaintext, key, ciphertext, block_count, data_size);
            all_stats.push_back(stats);
            
            if (num_iterations == 1) {
                printPerformanceReport(stats, block_count, data_size);
            }
            
            // 仅在第一次测试后验证结果
            if (iter == 0) {
                verification_passed = verify_result(ciphertext, expected, block_count);
            }
        }
        
        // 如果有多批次测试，计算并输出平均性能
        if (num_iterations > 1) {
            PerformanceStats avg_stats;
            avg_stats.kernel_time_ms = 0;
            avg_stats.h2d_time_ms = 0;
            avg_stats.d2h_time_ms = 0;
            avg_stats.total_time_ms = 0;
            avg_stats.throughput_gbps = 0;
            avg_stats.bandwidth_gbps = 0;
            avg_stats.blocks_per_sec = 0;
            
            for (const auto& stats : all_stats) {
                avg_stats.kernel_time_ms += stats.kernel_time_ms;
                avg_stats.h2d_time_ms += stats.h2d_time_ms;
                avg_stats.d2h_time_ms += stats.d2h_time_ms;
                avg_stats.total_time_ms += stats.total_time_ms;
                avg_stats.throughput_gbps += stats.throughput_gbps;
                avg_stats.bandwidth_gbps += stats.bandwidth_gbps;
                avg_stats.blocks_per_sec += stats.blocks_per_sec;
            }
            
            avg_stats.kernel_time_ms /= num_iterations;
            avg_stats.h2d_time_ms /= num_iterations;
            avg_stats.d2h_time_ms /= num_iterations;
            avg_stats.total_time_ms /= num_iterations;
            avg_stats.throughput_gbps /= num_iterations;
            avg_stats.bandwidth_gbps /= num_iterations;
            avg_stats.blocks_per_sec /= num_iterations;
            
            std::cout << "\n==========================================" << std::endl;
            std::cout << "        平均性能报告（" << num_iterations << "次测试）" << std::endl;
            printPerformanceReport(avg_stats, block_count, data_size);
        }
        
        // 最终结果汇总
        std::cout << "\n==========================================" << std::endl;
        std::cout << "测试总结" << std::endl;
        std::cout << "==========================================" << std::endl;
        if (verification_passed) {
            std::cout << "✓ 加密验证通过" << std::endl;
        } else {
            std::cout << "✗ 加密验证失败" << std::endl;
        }
        std::cout << "==========================================" << std::endl;
        
        return verification_passed ? EXIT_SUCCESS : EXIT_FAILURE;
        
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
