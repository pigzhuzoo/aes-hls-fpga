#include <iostream>
#include <iomanip>
#include <cstring>
#include <cstdlib>
#include <ap_int.h>

using namespace std;

const ap_uint<8> S_BOX_TB[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16
};

const ap_uint<8> RCON_TB[10] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
};

extern "C" void aes256_hls(
    ap_uint<512> *in_buffer,
    ap_uint<512> *out_buffer,
    ap_uint<256> *key_buffer,
    unsigned int size
);

class aes256_ref {
public:
    ap_uint<128> key_list[16];
    
    static ap_uint<8> gf_mul2(ap_uint<8> a) {
        ap_uint<8> modulus = 0b00011011;
        if (a[7] == 1) {
            a = (a << 1) ^ modulus;
        } else {
            a <<= 1;
        }
        return a;
    }
    
    void sub_bytes(ap_uint<128>& state) {
        for (int i = 0; i < 16; i++) {
            state(i * 8 + 7, i * 8) = S_BOX_TB[state(i * 8 + 7, i * 8)];
        }
    }
    
    void shift_rows(ap_uint<128>& state) {
        ap_uint<8> tmp;
        
        tmp = state(15, 8);
        state(15, 8) = state(47, 40);
        state(47, 40) = state(79, 72);
        state(79, 72) = state(111, 104);
        state(111, 104) = tmp;
        
        tmp = state(23, 16);
        state(23, 16) = state(87, 80);
        state(87, 80) = tmp;
        
        tmp = state(55, 48);
        state(55, 48) = state(119, 112);
        state(119, 112) = tmp;
        
        tmp = state(127, 120);
        state(127, 120) = state(95, 88);
        state(95, 88) = state(63, 56);
        state(63, 56) = state(31, 24);
        state(31, 24) = tmp;
    }
    
    void mix_columns(ap_uint<128>& state, ap_uint<128>& state_1) {
        for (int i = 0; i < 4; i++) {
            ap_uint<8> s0 = state_1(i * 32 + 7, i * 32);
            ap_uint<8> s1 = state_1(i * 32 + 15, i * 32 + 8);
            ap_uint<8> s2 = state_1(i * 32 + 23, i * 32 + 16);
            ap_uint<8> s3 = state_1(i * 32 + 31, i * 32 + 24);
            
            ap_uint<8> s0_2 = gf_mul2(s0);
            ap_uint<8> s1_2 = gf_mul2(s1);
            ap_uint<8> s2_2 = gf_mul2(s2);
            ap_uint<8> s3_2 = gf_mul2(s3);
            
            state(i * 32 + 7, i * 32) = s0_2 ^ s1_2 ^ s1 ^ s2 ^ s3;
            state(i * 32 + 15, i * 32 + 8) = s0 ^ s1_2 ^ s2_2 ^ s2 ^ s3;
            state(i * 32 + 23, i * 32 + 16) = s0 ^ s1 ^ s2_2 ^ s3_2 ^ s3;
            state(i * 32 + 31, i * 32 + 24) = s0_2 ^ s0 ^ s1 ^ s2 ^ s3_2;
        }
    }
    
    void update_key(ap_uint<256> cipher_key) {
        ap_uint<256> last_round = cipher_key;
        key_list[0] = last_round.range(127, 0);
        key_list[1] = last_round.range(255, 128);
        
        for (ap_uint<5> iter = 2; iter < 15; iter += 2) {
            ap_uint<128> curr_round_0, curr_round_1;
            
            ap_uint<32> round_tmp = last_round.range(255, 224);
            round_tmp = (round_tmp >> 8) | (round_tmp << 24);
            
            round_tmp.range(7, 0) = S_BOX_TB[round_tmp.range(7, 0)] ^ RCON_TB[(iter >> 1) - 1];
            round_tmp.range(15, 8) = S_BOX_TB[round_tmp.range(15, 8)];
            round_tmp.range(23, 16) = S_BOX_TB[round_tmp.range(23, 16)];
            round_tmp.range(31, 24) = S_BOX_TB[round_tmp.range(31, 24)];
            
            curr_round_0.range(31, 0) = last_round.range(31, 0) ^ round_tmp;
            curr_round_0.range(63, 32) = last_round.range(63, 32) ^ curr_round_0.range(31, 0);
            curr_round_0.range(95, 64) = last_round.range(95, 64) ^ curr_round_0.range(63, 32);
            curr_round_0.range(127, 96) = last_round.range(127, 96) ^ curr_round_0.range(95, 64);
            
            ap_uint<32> round_tmp2 = curr_round_0.range(127, 96);
            round_tmp2.range(7, 0) = S_BOX_TB[round_tmp2.range(7, 0)];
            round_tmp2.range(15, 8) = S_BOX_TB[round_tmp2.range(15, 8)];
            round_tmp2.range(23, 16) = S_BOX_TB[round_tmp2.range(23, 16)];
            round_tmp2.range(31, 24) = S_BOX_TB[round_tmp2.range(31, 24)];
            
            curr_round_1.range(31, 0) = last_round.range(159, 128) ^ round_tmp2;
            curr_round_1.range(63, 32) = last_round.range(191, 160) ^ curr_round_1.range(31, 0);
            curr_round_1.range(95, 64) = last_round.range(223, 192) ^ curr_round_1.range(63, 32);
            curr_round_1.range(127, 96) = last_round.range(255, 224) ^ curr_round_1.range(95, 64);
            
            last_round.range(127, 0) = curr_round_0;
            last_round.range(255, 128) = curr_round_1;
            key_list[iter] = curr_round_0;
            key_list[iter + 1] = curr_round_1;
        }
    }
    
    void process(ap_uint<128> plaintext, ap_uint<256> cipher_key, ap_uint<128>& ciphertext) {
        ap_uint<128> state, state_1;
        ap_uint<4> round_counter;
        
        state = plaintext ^ key_list[0];
        
        for (round_counter = 1; round_counter <= 14; round_counter++) {
            sub_bytes(state);
            shift_rows(state);
            
            for (int i = 0; i < 16; i++) {
                state_1(i * 8 + 7, i * 8) = state(i * 8 + 7, i * 8);
            }
            
            if (round_counter < 14) {
                mix_columns(state, state_1);
            } else {
                state = state_1;
            }
            
            state ^= key_list[round_counter];
        }
        
        ciphertext = state;
    }
};

void print_block(const char *label, ap_uint<128> block) {
    cout << label << ": 0x" << hex << setfill('0');
    for (int i = 15; i >= 0; i--) {
        cout << setw(2) << (int)block(i * 8 + 7, i * 8);
    }
    cout << dec << endl;
}

bool test_nist_vectors() {
    cout << "\n========================================" << endl;
    cout << "测试1: NIST标准测试向量验证" << endl;
    cout << "========================================" << endl;

    struct TestVector {
        const char *name;
        uint8_t plaintext[16];
        uint8_t key[32];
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

        ap_uint<128> plaintext = 0;
        ap_uint<256> key = 0;
        for (int j = 0; j < 16; j++) {
            plaintext(j * 8 + 7, j * 8) = tv.plaintext[j];
        }
        for (int j = 0; j < 32; j++) {
            key(j * 8 + 7, j * 8) = tv.key[j];
        }

        aes256_ref ref_aes;
        ref_aes.update_key(key);
        ap_uint<128> ref_ciphertext;
        ref_aes.process(plaintext, key, ref_ciphertext);

        ap_uint<512> input_buffer[1];
        ap_uint<512> output_buffer[1];
        ap_uint<256> key_buffer[1] = {key};
        
        input_buffer[0] = 0;
        input_buffer[0].range(127, 0) = plaintext;
        
        aes256_hls(input_buffer, output_buffer, key_buffer, 1);
        
        ap_uint<128> hls_ciphertext = output_buffer[0].range(127, 0);

        if (hls_ciphertext == ref_ciphertext) {
            cout << "  ✓ 通过" << endl;
            passed++;
        } else {
            cout << "  ✗ 失败" << endl;
            print_block("  HLS输出", hls_ciphertext);
            print_block("  参考输出", ref_ciphertext);
        }
    }

    cout << "\n----------------------------------------" << endl;
    cout << "NIST向量测试结果: " << passed << "/" << num_tests << " 通过" << endl;
    return (passed == num_tests);
}

bool test_random_blocks(int num_tests = 10) {
    cout << "\n========================================" << endl;
    cout << "测试2: 单数据块随机测试 (" << num_tests << " 次)" << endl;
    cout << "========================================" << endl;

    int passed = 0;
    for (int test = 0; test < num_tests; test++) {
        ap_uint<128> plaintext = 0;
        ap_uint<256> key = 0;
        for (int i = 0; i < 16; i++) {
            plaintext(i * 8 + 7, i * 8) = rand() & 0xFF;
        }
        for (int i = 0; i < 32; i++) {
            key(i * 8 + 7, i * 8) = rand() & 0xFF;
        }

        aes256_ref ref_aes;
        ref_aes.update_key(key);
        ap_uint<128> ref_ciphertext;
        ref_aes.process(plaintext, key, ref_ciphertext);

        ap_uint<512> input_buffer[1];
        ap_uint<512> output_buffer[1];
        ap_uint<256> key_buffer[1] = {key};
        
        input_buffer[0] = 0;
        input_buffer[0].range(127, 0) = plaintext;
        
        aes256_hls(input_buffer, output_buffer, key_buffer, 1);
        
        ap_uint<128> hls_ciphertext = output_buffer[0].range(127, 0);

        if (hls_ciphertext == ref_ciphertext) {
            cout << "测试 " << test+1 << ": ✓ 通过" << endl;
            passed++;
        } else {
            cout << "测试 " << test+1 << ": ✗ 失败" << endl;
            print_block("  明文", plaintext);
            print_block("  HLS密文", hls_ciphertext);
            print_block("  参考密文", ref_ciphertext);
        }
    }

    cout << "\n随机单块测试结果: " << passed << "/" << num_tests << " 通过" << endl;
    return (passed == num_tests);
}

bool test_multiple_blocks() {
    cout << "\n========================================" << endl;
    cout << "测试3: 多数据块并行测试 (4引擎并行)" << endl;
    cout << "========================================" << endl;

    int block_sizes[] = {4, 8, 16, 32};
    int num_tests = sizeof(block_sizes) / sizeof(block_sizes[0]);
    int total_passed = 0;

    for (int t = 0; t < num_tests; t++) {
        int num_blocks = block_sizes[t];
        int num_wide = (num_blocks + 3) / 4;
        cout << "\n测试 " << t+1 << ": " << num_blocks << " 个数据块 (" << num_wide << " wide transactions)" << endl;

        ap_uint<512> input_buffer[128];
        ap_uint<512> output_buffer[128];
        ap_uint<256> key_buffer[1];

        ap_uint<256> key = 0;
        for (int i = 0; i < 32; i++) {
            key(i * 8 + 7, i * 8) = rand() & 0xFF;
        }
        key_buffer[0] = key;

        for (int w = 0; w < num_wide; w++) {
            input_buffer[w] = 0;
            for (int e = 0; e < 4; e++) {
                ap_uint<128> block = 0;
                for (int j = 0; j < 16; j++) {
                    block(j * 8 + 7, j * 8) = rand() & 0xFF;
                }
                input_buffer[w].range((e+1)*128-1, e*128) = block;
            }
        }

        aes256_hls(input_buffer, output_buffer, key_buffer, num_blocks);

        aes256_ref ref_aes;
        ref_aes.update_key(key);

        int block_passed = 0;
        for (int w = 0; w < num_wide; w++) {
            for (int e = 0; e < 4; e++) {
                int block_idx = w * 4 + e;
                if (block_idx >= num_blocks) break;
                
                ap_uint<128> pt = input_buffer[w].range((e+1)*128-1, e*128);
                ap_uint<128> ct = output_buffer[w].range((e+1)*128-1, e*128);
                
                ap_uint<128> ref_ct;
                ref_aes.process(pt, key, ref_ct);

                if (ct == ref_ct) {
                    block_passed++;
                }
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
    cout << "AES-256 HLS 内核测试平台" << endl;
    cout << "Ultra High Performance Version (4 engines)" << endl;
    cout << "编译时间: " << __DATE__ << " " << __TIME__ << endl;
    cout << "========================================" << endl;

    srand(0x12345678);

    int tests_passed = 0;
    int total_tests = 3;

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
    cout << "总计: " << (test1_result + test2_result + test3_result) << "/" << total_tests << " 项测试通过" << endl;
    cout << "========================================" << endl;

    if (test1_result && test2_result && test3_result) {
        cout << "\n🎉 所有测试通过! HLS内核实现正确。" << endl;
        return 0;
    } else {
        cout << "\n⚠️  部分测试失败，请检查AES-256 HLS内核实现。" << endl;
        return 1;
    }
}
