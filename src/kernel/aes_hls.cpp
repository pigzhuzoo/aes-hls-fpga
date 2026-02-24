/**
 * Copyright 2022 Xilinx, Inc.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/**
 * @file aes_hls.cpp
 * @brief AES-256 ECB encryption kernel - Ultra High Performance Version
 *        Target: 100+ Gbps throughput
 *        Optimizations: Multi-engine parallelism, 512-bit wide data path,
 *                       Fully unrolled rounds, Multiple DDR channels
 */

#include <ap_int.h>
#include <hls_stream.h>

const ap_uint<8> S_BOX[256] = {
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

const ap_uint<8> RCON[10] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36
};

#define NUM_ENGINES 4
#define BLOCKS_PER_CYCLE NUM_ENGINES

typedef ap_uint<128> block_t;
typedef ap_uint<512> wide_t;

struct aes_engine {
    block_t key_list[16];
    
    static ap_uint<8> gf_mul2(ap_uint<8> a) {
        ap_uint<8> modulus = 0b00011011;
        if (a[7] == 1) {
            a = (a << 1) ^ modulus;
        } else {
            a <<= 1;
        }
        return a;
    }
    
    void sub_bytes(block_t& state) {
        #pragma HLS inline
        for (int i = 0; i < 16; i++) {
            #pragma HLS unroll
            state(i * 8 + 7, i * 8) = S_BOX[state(i * 8 + 7, i * 8)];
        }
    }
    
    void shift_rows(block_t& state) {
        #pragma HLS inline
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
    
    void mix_columns(block_t& state, block_t& state_1) {
        #pragma HLS inline
        for (int i = 0; i < 4; i++) {
            #pragma HLS unroll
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
        #pragma HLS inline
        #pragma HLS ARRAY_PARTITION variable = key_list complete dim = 1
        
        ap_uint<256> last_round = cipher_key;
        key_list[0] = last_round.range(127, 0);
        key_list[1] = last_round.range(255, 128);
        
        for (ap_uint<5> iter = 2; iter < 15; iter += 2) {
            #pragma HLS UNROLL
            
            ap_uint<128> curr_round_0, curr_round_1;
            
            ap_uint<32> round_tmp = last_round.range(255, 224);
            round_tmp = (round_tmp >> 8) | (round_tmp << 24);
            
            round_tmp.range(7, 0) = S_BOX[round_tmp.range(7, 0)] ^ RCON[(iter >> 1) - 1];
            round_tmp.range(15, 8) = S_BOX[round_tmp.range(15, 8)];
            round_tmp.range(23, 16) = S_BOX[round_tmp.range(23, 16)];
            round_tmp.range(31, 24) = S_BOX[round_tmp.range(31, 24)];
            
            curr_round_0.range(31, 0) = last_round.range(31, 0) ^ round_tmp;
            curr_round_0.range(63, 32) = last_round.range(63, 32) ^ curr_round_0.range(31, 0);
            curr_round_0.range(95, 64) = last_round.range(95, 64) ^ curr_round_0.range(63, 32);
            curr_round_0.range(127, 96) = last_round.range(127, 96) ^ curr_round_0.range(95, 64);
            
            ap_uint<32> round_tmp2 = curr_round_0.range(127, 96);
            round_tmp2.range(7, 0) = S_BOX[round_tmp2.range(7, 0)];
            round_tmp2.range(15, 8) = S_BOX[round_tmp2.range(15, 8)];
            round_tmp2.range(23, 16) = S_BOX[round_tmp2.range(23, 16)];
            round_tmp2.range(31, 24) = S_BOX[round_tmp2.range(31, 24)];
            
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
    
    block_t encrypt_block(block_t plaintext) {
        #pragma HLS inline
        #pragma HLS ARRAY_PARTITION variable = key_list complete dim = 1
        
        block_t state = plaintext ^ key_list[0];
        
        for (int round = 1; round <= 14; round++) {
            #pragma HLS UNROLL
            
            sub_bytes(state);
            shift_rows(state);
            
            block_t state_1 = state;
            
            if (round < 14) {
                mix_columns(state, state_1);
            }
            
            state ^= key_list[round];
        }
        
        return state;
    }
};

void load_wide(wide_t* in_buffer, hls::stream<wide_t>& in_stream, unsigned int num_blocks) {
    #pragma HLS inline off
    
    unsigned int num_wide = (num_blocks + BLOCKS_PER_CYCLE - 1) / BLOCKS_PER_CYCLE;
    
    LOAD_LOOP:
    for (unsigned int i = 0; i < num_wide; i++) {
        #pragma HLS PIPELINE II = 1
        #pragma HLS LOOP_TRIPCOUNT min = 1 max = 131072
        wide_t data = in_buffer[i];
        in_stream.write(data);
    }
}

void encrypt_parallel(
    hls::stream<wide_t>& in_stream,
    hls::stream<wide_t>& out_stream,
    ap_uint<256> key,
    unsigned int num_blocks
) {
    #pragma HLS inline off
    
    aes_engine engines[NUM_ENGINES];
    #pragma HLS ARRAY_PARTITION variable = engines complete dim = 1
    
    for (int i = 0; i < NUM_ENGINES; i++) {
        #pragma HLS UNROLL
        engines[i].update_key(key);
    }
    
    unsigned int num_wide = (num_blocks + BLOCKS_PER_CYCLE - 1) / BLOCKS_PER_CYCLE;
    
    ENCRYPT_LOOP:
    for (unsigned int i = 0; i < num_wide; i++) {
        #pragma HLS PIPELINE II = 1
        #pragma HLS LOOP_TRIPCOUNT min = 1 max = 131072
        
        wide_t wide_in = in_stream.read();
        wide_t wide_out;
        
        for (int e = 0; e < NUM_ENGINES; e++) {
            #pragma HLS UNROLL
            
            block_t block_in = wide_in((e + 1) * 128 - 1, e * 128);
            block_t block_out = engines[e].encrypt_block(block_in);
            wide_out((e + 1) * 128 - 1, e * 128) = block_out;
        }
        
        out_stream.write(wide_out);
    }
}

void store_wide(hls::stream<wide_t>& out_stream, wide_t* out_buffer, unsigned int num_blocks) {
    #pragma HLS inline off
    
    unsigned int num_wide = (num_blocks + BLOCKS_PER_CYCLE - 1) / BLOCKS_PER_CYCLE;
    
    STORE_LOOP:
    for (unsigned int i = 0; i < num_wide; i++) {
        #pragma HLS PIPELINE II = 1
        #pragma HLS LOOP_TRIPCOUNT min = 1 max = 131072
        wide_t data = out_stream.read();
        out_buffer[i] = data;
    }
}

extern "C" {
void aes256_hls(
    wide_t* in_buffer,
    wide_t* out_buffer,
    ap_uint<256>* key_buffer,
    unsigned int block_count
) {
    #pragma HLS INTERFACE m_axi port = in_buffer \
        offset = slave \
        bundle = gmem0 \
        depth = 262144 \
        max_read_burst_length = 64 \
        num_read_outstanding = 32 \
        latency = 64
    
    #pragma HLS INTERFACE m_axi port = out_buffer \
        offset = slave \
        bundle = gmem0 \
        depth = 262144 \
        max_write_burst_length = 64 \
        num_write_outstanding = 32 \
        latency = 64
    
    #pragma HLS INTERFACE m_axi port = key_buffer \
        offset = slave \
        bundle = gmem1
    
    #pragma HLS INTERFACE s_axilite port = in_buffer bundle = control
    #pragma HLS INTERFACE s_axilite port = out_buffer bundle = control
    #pragma HLS INTERFACE s_axilite port = key_buffer bundle = control
    #pragma HLS INTERFACE s_axilite port = block_count bundle = control
    #pragma HLS INTERFACE s_axilite port = return bundle = control
    
    #pragma HLS DATAFLOW
    
    hls::stream<wide_t> input_stream;
    #pragma HLS stream variable = input_stream depth = 64
    
    hls::stream<wide_t> output_stream;
    #pragma HLS stream variable = output_stream depth = 64
    
    ap_uint<256> key = *key_buffer;
    
    load_wide(in_buffer, input_stream, block_count);
    encrypt_parallel(input_stream, output_stream, key, block_count);
    store_wide(output_stream, out_buffer, block_count);
}
}
