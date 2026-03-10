/**
 * AES-256 HLS 主机程序
 * 用于控制FPGA内核执行 - 支持加密和解密操作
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

enum class OperationMode {
    ENCRYPT,
    DECRYPT,
    BOTH
};

struct PerformanceStats {
    double kernel_time_ms;
    double h2d_time_ms;
    double d2h_time_ms;
    double total_time_ms;
    double throughput_gbps;
    double bandwidth_gbps;
    double blocks_per_sec;
};

bool aes256_encrypt_openssl(const unsigned char* plaintext,
                              const unsigned char* key,
                              unsigned char* ciphertext,
                              int block_count) {
    EVP_CIPHER_CTX* ctx;
    int len;
    int ciphertext_len;

    if (!(ctx = EVP_CIPHER_CTX_new())) {
        std::cerr << "错误: 无法创建EVP上下文" << std::endl;
        return false;
    }

    if (1 != EVP_EncryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        std::cerr << "错误: 无法初始化加密" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    EVP_CIPHER_CTX_set_padding(ctx, 0);

    int total_len = block_count * 16;
    if (1 != EVP_EncryptUpdate(ctx, ciphertext, &len, plaintext, total_len)) {
        std::cerr << "错误: 加密失败" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    ciphertext_len = len;

    if (1 != EVP_EncryptFinal_ex(ctx, ciphertext + len, &len)) {
        std::cerr << "错误: 加密完成失败" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    ciphertext_len += len;

    EVP_CIPHER_CTX_free(ctx);

    return (ciphertext_len == total_len);
}

bool aes256_decrypt_openssl(const unsigned char* ciphertext,
                              const unsigned char* key,
                              unsigned char* plaintext,
                              int block_count) {
    EVP_CIPHER_CTX* ctx;
    int len;
    int plaintext_len;

    if (!(ctx = EVP_CIPHER_CTX_new())) {
        std::cerr << "错误: 无法创建EVP上下文" << std::endl;
        return false;
    }

    if (1 != EVP_DecryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        std::cerr << "错误: 无法初始化解密" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    EVP_CIPHER_CTX_set_padding(ctx, 0);

    int total_len = block_count * 16;
    if (1 != EVP_DecryptUpdate(ctx, plaintext, &len, ciphertext, total_len)) {
        std::cerr << "错误: 解密失败" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    plaintext_len = len;

    if (1 != EVP_DecryptFinal_ex(ctx, plaintext + len, &len)) {
        std::cerr << "错误: 解密完成失败" << std::endl;
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    plaintext_len += len;

    EVP_CIPHER_CTX_free(ctx);

    return (plaintext_len == total_len);
}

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

void generate_test_data(std::vector<unsigned char>& plaintext,
                       std::vector<unsigned char>& key,
                       int block_count) {
    plaintext.resize(block_count * 16);
    key.resize(32);
    
    memcpy(key.data(), nist_key, 32);
    
    for (int i = 0; i < block_count; i++) {
        memcpy(plaintext.data() + i * 16, nist_plaintext, 16);
    }
}

cl_ulong getEventDuration(cl::Event& event) {
    cl_ulong start, end;
    event.getProfilingInfo(CL_PROFILING_COMMAND_START, &start);
    event.getProfilingInfo(CL_PROFILING_COMMAND_END, &end);
    return end - start;
}

void printPerformanceReport(const PerformanceStats& stats, int block_count, size_t data_size, const std::string& op_name) {
    std::cout << "\n==========================================" << std::endl;
    std::cout << "           " << op_name << " 性能测试报告" << std::endl;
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

PerformanceStats runKernel(cl::CommandQueue& queue, cl::Kernel& kernel,
                           cl::Buffer& buffer_in, cl::Buffer& buffer_out, cl::Buffer& buffer_key,
                           std::vector<unsigned char>& input, std::vector<unsigned char>& key,
                           std::vector<unsigned char>& output,
                           int block_count, size_t data_size) {
    PerformanceStats stats;
    cl::Event h2d_event_in, h2d_event_key, kernel_event, d2h_event;
    
    queue.enqueueWriteBuffer(buffer_in, CL_FALSE, 0, data_size, input.data(), nullptr, &h2d_event_in);
    queue.enqueueWriteBuffer(buffer_key, CL_FALSE, 0, 32, key.data(), nullptr, &h2d_event_key);
    queue.finish();
    
    cl_ulong h2d_time = getEventDuration(h2d_event_in) + getEventDuration(h2d_event_key);
    stats.h2d_time_ms = h2d_time / 1e6;
    
    queue.enqueueTask(kernel, nullptr, &kernel_event);
    queue.finish();
    
    cl_ulong kernel_time = getEventDuration(kernel_event);
    stats.kernel_time_ms = kernel_time / 1e6;
    
    queue.enqueueReadBuffer(buffer_out, CL_FALSE, 0, data_size, output.data(), nullptr, &d2h_event);
    queue.finish();
    
    cl_ulong d2h_time = getEventDuration(d2h_event);
    stats.d2h_time_ms = d2h_time / 1e6;
    
    stats.total_time_ms = stats.h2d_time_ms + stats.kernel_time_ms + stats.d2h_time_ms;
    
    double total_bits = block_count * 128.0;
    stats.throughput_gbps = (total_bits / stats.kernel_time_ms) / 1e6;
    
    double total_bytes = data_size + 32 + data_size;
    stats.bandwidth_gbps = (total_bytes / (stats.h2d_time_ms + stats.d2h_time_ms)) / 1e6;
    
    stats.blocks_per_sec = block_count / (stats.kernel_time_ms / 1000.0);
    
    return stats;
}

bool verify_result(const std::vector<unsigned char>& output,
                   const std::vector<unsigned char>& expected,
                   int block_count, const std::string& op_name) {
    int mismatch_count = 0;
    int first_mismatch = -1;
    
    for (int i = 0; i < block_count * 16; i++) {
        if (output[i] != expected[i]) {
            mismatch_count++;
            if (first_mismatch == -1) {
                first_mismatch = i;
            }
        }
    }
    
    if (mismatch_count == 0) {
        std::cout << "\n✓ " << op_name << "验证通过！所有块处理正确。" << std::endl;
        return true;
    } else {
        std::cout << "\n✗ " << op_name << "验证失败！发现 " << mismatch_count << " 个字节不匹配。" << std::endl;
        if (first_mismatch != -1) {
            std::cout << "  第一个不匹配位置: 字节 " << first_mismatch << std::endl;
            std::cout << "  HLS输出:  ";
            for (int i = 0; i < 16; i++) {
                int idx = first_mismatch / 16 * 16 + i;
                printf("%02x ", output[idx]);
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

void printUsage(const char* prog_name) {
    std::cout << "使用方法: " << prog_name << " <XCLBIN文件> [选项]" << std::endl;
    std::cout << "选项:" << std::endl;
    std::cout << "  --encrypt         仅执行加密测试" << std::endl;
    std::cout << "  --decrypt         仅执行解密测试" << std::endl;
    std::cout << "  --both            执行加密和解密测试（默认）" << std::endl;
    std::cout << "  --blocks <N>      设置数据块数（默认: 1024）" << std::endl;
    std::cout << "  --iterations <N>  设置测试批次（默认: 1）" << std::endl;
    std::cout << std::endl;
    std::cout << "示例:" << std::endl;
    std::cout << "  " << prog_name << " aes.xclbin --encrypt --blocks 4096" << std::endl;
    std::cout << "  " << prog_name << " aes.xclbin --both --iterations 10" << std::endl;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage(argv[0]);
        return EXIT_FAILURE;
    }
    
    std::string binaryFile = argv[1];
    OperationMode mode = OperationMode::BOTH;
    int block_count = 1024;
    int num_iterations = 1;
    
    for (int i = 2; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--encrypt") {
            mode = OperationMode::ENCRYPT;
        } else if (arg == "--decrypt") {
            mode = OperationMode::DECRYPT;
        } else if (arg == "--both") {
            mode = OperationMode::BOTH;
        } else if (arg == "--blocks" && i + 1 < argc) {
            block_count = std::atoi(argv[++i]);
        } else if (arg == "--iterations" && i + 1 < argc) {
            num_iterations = std::atoi(argv[++i]);
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return EXIT_SUCCESS;
        }
    }
    
    size_t data_size = block_count * 16;
    
    std::cout << "==========================================" << std::endl;
    std::cout << "AES-256 HLS 主机程序（加密/解密版）" << std::endl;
    std::cout << "XCLBIN文件: " << binaryFile << std::endl;
    std::cout << "数据块数: " << block_count << std::endl;
    std::cout << "总数据量: " << data_size << " 字节 (" << (data_size / 1024.0 / 1024.0) << " MB)" << std::endl;
    std::cout << "测试批次: " << num_iterations << std::endl;
    std::string mode_str;
    switch (mode) {
        case OperationMode::ENCRYPT: mode_str = "仅加密"; break;
        case OperationMode::DECRYPT: mode_str = "仅解密"; break;
        case OperationMode::BOTH: mode_str = "加密+解密"; break;
    }
    std::cout << "操作模式: " << mode_str << std::endl;
    std::cout << "==========================================" << std::endl;
    
    try {
        std::vector<unsigned char> plaintext, key;
        generate_test_data(plaintext, key, block_count);
        
        std::vector<unsigned char> ciphertext(data_size);
        std::vector<unsigned char> decrypted(data_size);
        std::vector<unsigned char> expected_ciphertext(data_size);
        std::vector<unsigned char> expected_plaintext(data_size);
        
        if (mode == OperationMode::ENCRYPT || mode == OperationMode::BOTH) {
            std::cout << "\n生成OpenSSL参考加密结果..." << std::endl;
            aes256_encrypt_openssl(plaintext.data(), key.data(), expected_ciphertext.data(), block_count);
            std::cout << "参考加密结果生成完成。" << std::endl;
        }
        
        if (mode == OperationMode::DECRYPT || mode == OperationMode::BOTH) {
            std::cout << "\n生成OpenSSL参考解密结果..." << std::endl;
            aes256_encrypt_openssl(plaintext.data(), key.data(), ciphertext.data(), block_count);
            aes256_decrypt_openssl(ciphertext.data(), key.data(), expected_plaintext.data(), block_count);
            std::cout << "参考解密结果生成完成。" << std::endl;
        }
        
        cl::Context context;
        cl::CommandQueue queue;
        cl::Program program;
        
        auto devices = xcl::get_xil_devices();
        auto device = devices[0];
        
        context = cl::Context(device);
        queue = cl::CommandQueue(context, device, CL_QUEUE_PROFILING_ENABLE);
        
        auto fileBuf = xcl::read_binary_file(binaryFile);
        cl::Program::Binaries bins;
        bins.push_back({fileBuf.data(), fileBuf.size()});
        devices.resize(1);
        program = cl::Program(context, devices, bins);
        
        cl::Kernel kernel_encrypt, kernel_decrypt;
        if (mode == OperationMode::ENCRYPT || mode == OperationMode::BOTH) {
            kernel_encrypt = cl::Kernel(program, "aes256_encrypt");
        }
        if (mode == OperationMode::DECRYPT || mode == OperationMode::BOTH) {
            kernel_decrypt = cl::Kernel(program, "aes256_decrypt");
        }
        
        cl::Buffer buffer_in(context, CL_MEM_READ_ONLY, data_size);
        cl::Buffer buffer_out(context, CL_MEM_WRITE_ONLY, data_size);
        cl::Buffer buffer_key(context, CL_MEM_READ_ONLY, 32);
        
        bool encrypt_passed = true;
        bool decrypt_passed = true;
        std::vector<PerformanceStats> encrypt_stats_list;
        std::vector<PerformanceStats> decrypt_stats_list;
        
        if (mode == OperationMode::ENCRYPT || mode == OperationMode::BOTH) {
            kernel_encrypt.setArg(0, buffer_in);
            kernel_encrypt.setArg(1, buffer_out);
            kernel_encrypt.setArg(2, buffer_key);
            kernel_encrypt.setArg(3, block_count);
            
            for (int iter = 0; iter < num_iterations; iter++) {
                if (num_iterations > 1) {
                    std::cout << "\n--- 加密测试批次 " << (iter + 1) << "/" << num_iterations << " ---" << std::endl;
                }
                
                PerformanceStats stats = runKernel(queue, kernel_encrypt, buffer_in, buffer_out, buffer_key,
                                                   plaintext, key, ciphertext, block_count, data_size);
                encrypt_stats_list.push_back(stats);
                
                if (num_iterations == 1) {
                    printPerformanceReport(stats, block_count, data_size, "加密");
                }
                
                if (iter == 0) {
                    encrypt_passed = verify_result(ciphertext, expected_ciphertext, block_count, "加密");
                }
            }
        }
        
        if (mode == OperationMode::DECRYPT || mode == OperationMode::BOTH) {
            kernel_decrypt.setArg(0, buffer_in);
            kernel_decrypt.setArg(1, buffer_out);
            kernel_decrypt.setArg(2, buffer_key);
            kernel_decrypt.setArg(3, block_count);
            
            if (mode == OperationMode::BOTH) {
                aes256_encrypt_openssl(plaintext.data(), key.data(), ciphertext.data(), block_count);
            }
            
            for (int iter = 0; iter < num_iterations; iter++) {
                if (num_iterations > 1) {
                    std::cout << "\n--- 解密测试批次 " << (iter + 1) << "/" << num_iterations << " ---" << std::endl;
                }
                
                PerformanceStats stats = runKernel(queue, kernel_decrypt, buffer_in, buffer_out, buffer_key,
                                                   ciphertext, key, decrypted, block_count, data_size);
                decrypt_stats_list.push_back(stats);
                
                if (num_iterations == 1) {
                    printPerformanceReport(stats, block_count, data_size, "解密");
                }
                
                if (iter == 0) {
                    decrypt_passed = verify_result(decrypted, plaintext, block_count, "解密");
                }
            }
        }
        
        auto computeAvgStats = [](const std::vector<PerformanceStats>& stats_list) -> PerformanceStats {
            PerformanceStats avg = {0, 0, 0, 0, 0, 0, 0};
            for (const auto& s : stats_list) {
                avg.kernel_time_ms += s.kernel_time_ms;
                avg.h2d_time_ms += s.h2d_time_ms;
                avg.d2h_time_ms += s.d2h_time_ms;
                avg.total_time_ms += s.total_time_ms;
                avg.throughput_gbps += s.throughput_gbps;
                avg.bandwidth_gbps += s.bandwidth_gbps;
                avg.blocks_per_sec += s.blocks_per_sec;
            }
            int n = stats_list.size();
            avg.kernel_time_ms /= n;
            avg.h2d_time_ms /= n;
            avg.d2h_time_ms /= n;
            avg.total_time_ms /= n;
            avg.throughput_gbps /= n;
            avg.bandwidth_gbps /= n;
            avg.blocks_per_sec /= n;
            return avg;
        };
        
        if (num_iterations > 1) {
            if (mode == OperationMode::ENCRYPT || mode == OperationMode::BOTH) {
                std::cout << "\n==========================================" << std::endl;
                std::cout << "        加密平均性能报告（" << num_iterations << "次测试）" << std::endl;
                PerformanceStats avg = computeAvgStats(encrypt_stats_list);
                printPerformanceReport(avg, block_count, data_size, "加密");
            }
            if (mode == OperationMode::DECRYPT || mode == OperationMode::BOTH) {
                std::cout << "\n==========================================" << std::endl;
                std::cout << "        解密平均性能报告（" << num_iterations << "次测试）" << std::endl;
                PerformanceStats avg = computeAvgStats(decrypt_stats_list);
                printPerformanceReport(avg, block_count, data_size, "解密");
            }
        }
        
        std::cout << "\n==========================================" << std::endl;
        std::cout << "测试总结" << std::endl;
        std::cout << "==========================================" << std::endl;
        if (mode == OperationMode::ENCRYPT || mode == OperationMode::BOTH) {
            std::cout << (encrypt_passed ? "✓ 加密验证通过" : "✗ 加密验证失败") << std::endl;
        }
        if (mode == OperationMode::DECRYPT || mode == OperationMode::BOTH) {
            std::cout << (decrypt_passed ? "✓ 解密验证通过" : "✗ 解密验证失败") << std::endl;
        }
        std::cout << "==========================================" << std::endl;
        
        bool all_passed = true;
        if (mode == OperationMode::ENCRYPT) all_passed = encrypt_passed;
        else if (mode == OperationMode::DECRYPT) all_passed = decrypt_passed;
        else all_passed = encrypt_passed && decrypt_passed;
        
        return all_passed ? EXIT_SUCCESS : EXIT_FAILURE;
        
    } catch (const std::exception& e) {
        std::cerr << "错误: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
