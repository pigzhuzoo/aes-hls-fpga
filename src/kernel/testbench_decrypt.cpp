/**
 * AES-256 解密内核测试平台
 * 使用OpenSSL进行参考验证
 */

#include <iostream>
#include <iomanip>
#include <cstring>
#include <cstdlib>
#include <ap_int.h>
#include <openssl/evp.h>

using namespace std;

extern "C" void aes256_decrypt(
    ap_uint<512> *in_buffer,
    ap_uint<512> *out_buffer,
    ap_uint<256> *key_buffer,
    unsigned int size
);

bool aes256_encrypt_openssl(const unsigned char* plaintext,
                              const unsigned char* key,
                              unsigned char* ciphertext,
                              int block_count) {
    EVP_CIPHER_CTX* ctx;
    int len;
    int ciphertext_len;

    if (!(ctx = EVP_CIPHER_CTX_new())) {
        return false;
    }

    if (1 != EVP_EncryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    EVP_CIPHER_CTX_set_padding(ctx, 0);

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
        return false;
    }

    if (1 != EVP_DecryptInit_ex(ctx, EVP_aes_256_ecb(), NULL, key, NULL)) {
        EVP_CIPHER_CTX_free(ctx);
        return false;
    }

    EVP_CIPHER_CTX_set_padding(ctx, 0);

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

    EVP_CIPHER_CTX_free(ctx);
    return (plaintext_len == total_len);
}

void print_block(const char *label, const unsigned char* data) {
    cout << label << ": 0x";
    for (int i = 0; i < 16; i++) {
        cout << hex << setfill('0') << setw(2) << (int)data[i];
    }
    cout << dec << endl;
}

bool test_nist_vectors() {
    cout << "\n========================================" << endl;
    cout << "测试1: NIST标准测试向量验证 (解密)" << endl;
    cout << "========================================" << endl;

    struct TestVector {
        const char *name;
        unsigned char plaintext[16];
        unsigned char key[32];
    };

    TestVector tests[] = {
        {
            "NIST FIPS 197 Appendix C (AES-256)",
            {0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff},
            {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
             0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f}
        },
        {
            "All zeros",
            {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
            {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
             0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}
        },
        {
            "All ones",
            {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff},
            {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
             0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}
        }
    };

    int num_tests = sizeof(tests) / sizeof(tests[0]);
    int passed = 0;
    
    for (int i = 0; i < num_tests; i++) {
        const TestVector &tv = tests[i];
        cout << "\n测试向量 " << i+1 << ": " << tv.name << endl;

        unsigned char ciphertext[16];
        aes256_encrypt_openssl(tv.plaintext, tv.key, ciphertext, 1);

        unsigned char openssl_pt[16];
        aes256_decrypt_openssl(ciphertext, tv.key, openssl_pt, 1);

        ap_uint<512> input_buffer[1];
        ap_uint<512> output_buffer[1];
        ap_uint<256> key_buffer[1];
        
        input_buffer[0] = 0;
        for (int j = 0; j < 16; j++) {
            input_buffer[0](j * 8 + 7, j * 8) = ciphertext[j];
        }
        for (int j = 0; j < 32; j++) {
            key_buffer[0](j * 8 + 7, j * 8) = tv.key[j];
        }
        
        aes256_decrypt(input_buffer, output_buffer, key_buffer, 1);
        
        unsigned char hls_pt[16];
        for (int j = 0; j < 16; j++) {
            hls_pt[j] = output_buffer[0](j * 8 + 7, j * 8);
        }

        bool match = true;
        for (int j = 0; j < 16; j++) {
            if (hls_pt[j] != tv.plaintext[j]) {
                match = false;
                break;
            }
        }

        if (match) {
            cout << "  ✓ 通过" << endl;
            passed++;
        } else {
            cout << "  ✗ 失败" << endl;
            print_block("  原始明文", tv.plaintext);
            print_block("  OpenSSL解密", openssl_pt);
            print_block("  HLS解密", hls_pt);
        }
    }

    cout << "\n----------------------------------------" << endl;
    cout << "NIST向量测试结果: " << passed << "/" << num_tests << " 通过" << endl;
    return (passed == num_tests);
}

bool test_random_blocks(int num_tests = 10) {
    cout << "\n========================================" << endl;
    cout << "测试2: 随机数据块解密测试 (" << num_tests << " 次)" << endl;
    cout << "========================================" << endl;

    int passed = 0;
    for (int test = 0; test < num_tests; test++) {
        unsigned char plaintext[16];
        unsigned char key[32];
        
        for (int i = 0; i < 16; i++) {
            plaintext[i] = rand() & 0xFF;
        }
        for (int i = 0; i < 32; i++) {
            key[i] = rand() & 0xFF;
        }

        unsigned char ciphertext[16];
        aes256_encrypt_openssl(plaintext, key, ciphertext, 1);

        ap_uint<512> input_buffer[1];
        ap_uint<512> output_buffer[1];
        ap_uint<256> key_buffer[1];
        
        input_buffer[0] = 0;
        for (int j = 0; j < 16; j++) {
            input_buffer[0](j * 8 + 7, j * 8) = ciphertext[j];
        }
        for (int j = 0; j < 32; j++) {
            key_buffer[0](j * 8 + 7, j * 8) = key[j];
        }
        
        aes256_decrypt(input_buffer, output_buffer, key_buffer, 1);
        
        unsigned char hls_pt[16];
        for (int j = 0; j < 16; j++) {
            hls_pt[j] = output_buffer[0](j * 8 + 7, j * 8);
        }

        bool match = true;
        for (int j = 0; j < 16; j++) {
            if (hls_pt[j] != plaintext[j]) {
                match = false;
                break;
            }
        }

        if (match) {
            cout << "测试 " << test+1 << ": ✓ 通过" << endl;
            passed++;
        } else {
            cout << "测试 " << test+1 << ": ✗ 失败" << endl;
            print_block("  原始明文", plaintext);
            print_block("  HLS解密", hls_pt);
        }
    }

    cout << "\n随机块测试结果: " << passed << "/" << num_tests << " 通过" << endl;
    return (passed == num_tests);
}

bool test_multiple_blocks() {
    cout << "\n========================================" << endl;
    cout << "测试3: 多数据块并行解密测试 (4引擎并行)" << endl;
    cout << "========================================" << endl;

    int block_sizes[] = {4, 8, 16, 32};
    int num_tests = sizeof(block_sizes) / sizeof(block_sizes[0]);
    int total_passed = 0;

    for (int t = 0; t < num_tests; t++) {
        int num_blocks = block_sizes[t];
        int num_wide = (num_blocks + 3) / 4;
        cout << "\n测试 " << t+1 << ": " << num_blocks << " 个数据块" << endl;

        unsigned char key[32];
        for (int i = 0; i < 32; i++) {
            key[i] = rand() & 0xFF;
        }

        ap_uint<512> input_buffer[128];
        ap_uint<512> output_buffer[128];
        ap_uint<256> key_buffer[1];
        
        for (int j = 0; j < 32; j++) {
            key_buffer[0](j * 8 + 7, j * 8) = key[j];
        }

        unsigned char all_plaintext[128 * 16];
        unsigned char all_ciphertext[128 * 16];
        
        for (int w = 0; w < num_wide; w++) {
            input_buffer[w] = 0;
            for (int e = 0; e < 4; e++) {
                int block_idx = w * 4 + e;
                if (block_idx >= num_blocks) break;
                
                for (int j = 0; j < 16; j++) {
                    all_plaintext[block_idx * 16 + j] = rand() & 0xFF;
                }
            }
        }

        aes256_encrypt_openssl(all_plaintext, key, all_ciphertext, num_blocks);
        
        for (int w = 0; w < num_wide; w++) {
            input_buffer[w] = 0;
            for (int e = 0; e < 4; e++) {
                int block_idx = w * 4 + e;
                if (block_idx >= num_blocks) break;
                
                for (int j = 0; j < 16; j++) {
                    input_buffer[w](e * 128 + j * 8 + 7, e * 128 + j * 8) = all_ciphertext[block_idx * 16 + j];
                }
            }
        }
        
        aes256_decrypt(input_buffer, output_buffer, key_buffer, num_blocks);

        int block_passed = 0;
        for (int w = 0; w < num_wide; w++) {
            for (int e = 0; e < 4; e++) {
                int block_idx = w * 4 + e;
                if (block_idx >= num_blocks) break;
                
                bool match = true;
                for (int j = 0; j < 16; j++) {
                    unsigned char hls_byte = output_buffer[w](e * 128 + j * 8 + 7, e * 128 + j * 8);
                    if (hls_byte != all_plaintext[block_idx * 16 + j]) {
                        match = false;
                        break;
                    }
                }
                if (match) block_passed++;
            }
        }

        if (block_passed == num_blocks) {
            cout << "  ✓ 全部 " << num_blocks << " 个块通过" << endl;
            total_passed++;
        } else {
            cout << "  ✗ " << block_passed << "/" << num_blocks << " 个块通过" << endl;
        }
    }

    cout << "\n----------------------------------------" << endl;
    cout << "多块并行测试结果: " << total_passed << "/" << num_tests << " 通过" << endl;
    return (total_passed == num_tests);
}

int main() {
    cout << "========================================" << endl;
    cout << "AES-256 解密内核测试平台" << endl;
    cout << "使用OpenSSL进行参考验证" << endl;
    cout << "编译时间: " << __DATE__ << " " << __TIME__ << endl;
    cout << "========================================" << endl;

    srand(0x12345678);

    bool test1_result = test_nist_vectors();
    bool test2_result = test_random_blocks(10);
    bool test3_result = test_multiple_blocks();

    cout << "\n\n========================================" << endl;
    cout << "测试汇总" << endl;
    cout << "========================================" << endl;
    cout << "测试1 (NIST标准向量): " << (test1_result ? "✓ 通过" : "✗ 失败") << endl;
    cout << "测试2 (随机单块): " << (test2_result ? "✓ 通过" : "✗ 失败") << endl;
    cout << "测试3 (多块并行): " << (test3_result ? "✓ 通过" : "✗ 失败") << endl;
    cout << "----------------------------------------" << endl;
    cout << "总计: " << (test1_result + test2_result + test3_result) << "/3 项测试通过" << endl;
    cout << "========================================" << endl;

    if (test1_result && test2_result && test3_result) {
        cout << "\n🎉 所有测试通过! 解密HLS内核实现正确。" << endl;
        return 0;
    } else {
        cout << "\n⚠️  部分测试失败，请检查AES-256解密HLS内核实现。" << endl;
        return 1;
    }
}
