/**
 * AES-256 Host 公共工具头文件
 * 加密和解密主机程序共用
 */

#ifndef AES_UTILS_HPP_
#define AES_UTILS_HPP_

#include <iostream>
#include <vector>
#include <cstring>
#include <iomanip>
#include <openssl/evp.h>
#include "xcl2.hpp"

struct PerformanceStats {
    double kernel_time_ms;
    double h2d_time_ms;
    double d2h_time_ms;
    double total_time_ms;
    double throughput_gbps;
    double bandwidth_gbps;
    double blocks_per_sec;
};

// NIST测试向量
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

inline void generate_test_data(std::vector<unsigned char>& plaintext,
                                std::vector<unsigned char>& key,
                                int block_count) {
    plaintext.resize(block_count * 16);
    key.resize(32);
    
    memcpy(key.data(), nist_key, 32);
    
    for (int i = 0; i < block_count; i++) {
        memcpy(plaintext.data() + i * 16, nist_plaintext, 16);
    }
}

inline bool aes256_encrypt_openssl(const unsigned char* plaintext,
                                    const unsigned char* key,
                                    unsigned char* ciphertext,
                                    int block_count) {
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;

    if (1 != EVP_EncryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    EVP_CIPHER_CTX_set_padding(ctx, 0);

    int len, ciphertext_len;
    int total_len = block_count * 16;
    
    if (1 != EVP_EncryptUpdate(ctx, ciphertext, &len, plaintext, total_len)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    ciphertext_len = len;

    if (1 != EVP_EncryptFinal_ex(ctx, ciphertext + len, &len)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    ciphertext_len += len;

    EVP_CIPHER_CTX_free(ctx);
    return (ciphertext_len == total_len);
}

inline bool aes256_decrypt_openssl(const unsigned char* ciphertext,
                                    const unsigned char* key,
                                    unsigned char* plaintext,
                                    int block_count) {
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;

    if (1 != EVP_DecryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    EVP_CIPHER_CTX_set_padding(ctx, 0);

    int len, plaintext_len;
    int total_len = block_count * 16;
    
    if (1 != EVP_DecryptUpdate(ctx, plaintext, &len, ciphertext, total_len)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    plaintext_len = len;

    if (1 != EVP_DecryptFinal_ex(ctx, plaintext + len, &len)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }
    plaintext_len += len;

    EVP_CIPHER_CTX_free(ctx);
    return (plaintext_len == total_len);
}

inline cl_ulong getEventDuration(cl::Event& event) {
    cl_ulong start, end;
    event.getProfilingInfo(CL_PROFILING_COMMAND_START, &start);
    event.getProfilingInfo(CL_PROFILING_COMMAND_END, &end);
    return end - start;
}

inline void printPerformanceReport(const PerformanceStats& stats, 
                                   int block_count, 
                                   size_t data_size, 
                                   const std::string& op_name) {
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

inline bool verify_result(const std::vector<unsigned char>& output,
                          const std::vector<unsigned char>& expected,
                          int block_count, 
                          const std::string& op_name) {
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

#endif
