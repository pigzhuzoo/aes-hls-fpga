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
 * @file aes_decrypt.cpp
 * @brief AES-256 ECB 解密内核实现 - Ultra High Performance Version
 *        Target: 100+ Gbps throughput
 *        Optimizations: Multi-engine parallelism, 512-bit wide data path,
 *                       Fully unrolled rounds, Multiple DDR channels
 */

#include <ap_int.h>
#include <hls_stream.h>
#include "aes_common.h"

struct aes_decrypt_engine {
    block_t key_list[16];
    
    void inv_sub_bytes(block_t& state) {
        #pragma HLS inline
        for (int i = 0; i < 16; i++) {
            #pragma HLS unroll
            state(i * 8 + 7, i * 8) = INV_S_BOX[state(i * 8 + 7, i * 8)];
        }
    }
    
    void inv_shift_rows(block_t& state) {
        #pragma HLS inline
        ap_uint<8> tmp;
        
        tmp = state(111, 104);
        state(111, 104) = state(79, 72);
        state(79, 72) = state(47, 40);
        state(47, 40) = state(15, 8);
        state(15, 8) = tmp;
        
        tmp = state(87, 80);
        state(87, 80) = state(23, 16);
        state(23, 16) = tmp;
        
        tmp = state(119, 112);
        state(119, 112) = state(55, 48);
        state(55, 48) = tmp;
        
        tmp = state(31, 24);
        state(31, 24) = state(63, 56);
        state(63, 56) = state(95, 88);
        state(95, 88) = state(127, 120);
        state(127, 120) = tmp;
    }
    
    void inv_mix_columns(block_t& state, block_t& state_1) {
        #pragma HLS inline
        for (int i = 0; i < 4; i++) {
            #pragma HLS unroll
            ap_uint<8> s0 = state_1(i * 32 + 7, i * 32);
            ap_uint<8> s1 = state_1(i * 32 + 15, i * 32 + 8);
            ap_uint<8> s2 = state_1(i * 32 + 23, i * 32 + 16);
            ap_uint<8> s3 = state_1(i * 32 + 31, i * 32 + 24);
            
            state(i * 32 + 7, i * 32) = gf_mul14(s0) ^ gf_mul11(s1) ^ gf_mul13(s2) ^ gf_mul9(s3);
            state(i * 32 + 15, i * 32 + 8) = gf_mul9(s0) ^ gf_mul14(s1) ^ gf_mul11(s2) ^ gf_mul13(s3);
            state(i * 32 + 23, i * 32 + 16) = gf_mul13(s0) ^ gf_mul9(s1) ^ gf_mul14(s2) ^ gf_mul11(s3);
            state(i * 32 + 31, i * 32 + 24) = gf_mul11(s0) ^ gf_mul13(s1) ^ gf_mul9(s2) ^ gf_mul14(s3);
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
    
    block_t decrypt_block(block_t ciphertext) {
        #pragma HLS inline
        #pragma HLS ARRAY_PARTITION variable = key_list complete dim = 1
        
        block_t state = ciphertext;
        
        // AES-256解密流程 (14轮)
        // 初始轮密钥加
        state ^= key_list[14];
        
        // 第13轮到第1轮
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[13];
        block_t state_13 = state;
        inv_mix_columns(state, state_13);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[12];
        block_t state_12 = state;
        inv_mix_columns(state, state_12);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[11];
        block_t state_11 = state;
        inv_mix_columns(state, state_11);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[10];
        block_t state_10 = state;
        inv_mix_columns(state, state_10);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[9];
        block_t state_9 = state;
        inv_mix_columns(state, state_9);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[8];
        block_t state_8 = state;
        inv_mix_columns(state, state_8);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[7];
        block_t state_7 = state;
        inv_mix_columns(state, state_7);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[6];
        block_t state_6 = state;
        inv_mix_columns(state, state_6);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[5];
        block_t state_5 = state;
        inv_mix_columns(state, state_5);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[4];
        block_t state_4 = state;
        inv_mix_columns(state, state_4);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[3];
        block_t state_3 = state;
        inv_mix_columns(state, state_3);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[2];
        block_t state_2 = state;
        inv_mix_columns(state, state_2);
        
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[1];
        block_t state_1 = state;
        inv_mix_columns(state, state_1);
        
        // 第0轮（最后一轮）没有InvMixColumns
        inv_shift_rows(state);
        inv_sub_bytes(state);
        state ^= key_list[0];
        
        return state;
    }
};

void load_wide_decrypt(wide_t* in_buffer, hls::stream<wide_t>& in_stream, unsigned int num_blocks) {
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

void decrypt_parallel(
    hls::stream<wide_t>& in_stream,
    hls::stream<wide_t>& out_stream,
    ap_uint<256> key,
    unsigned int num_blocks
) {
    #pragma HLS inline off
    
    aes_decrypt_engine engines[NUM_ENGINES];
    #pragma HLS ARRAY_PARTITION variable = engines complete dim = 1
    
    for (int i = 0; i < NUM_ENGINES; i++) {
        #pragma HLS UNROLL
        engines[i].update_key(key);
    }
    
    unsigned int num_wide = (num_blocks + BLOCKS_PER_CYCLE - 1) / BLOCKS_PER_CYCLE;
    
    DECRYPT_LOOP:
    for (unsigned int i = 0; i < num_wide; i++) {
        #pragma HLS PIPELINE II = 1
        #pragma HLS LOOP_TRIPCOUNT min = 1 max = 131072
        
        wide_t wide_in = in_stream.read();
        wide_t wide_out;
        
        for (int e = 0; e < NUM_ENGINES; e++) {
            #pragma HLS UNROLL
            
            block_t block_in = wide_in((e + 1) * 128 - 1, e * 128);
            block_t block_out = engines[e].decrypt_block(block_in);
            wide_out((e + 1) * 128 - 1, e * 128) = block_out;
        }
        
        out_stream.write(wide_out);
    }
}

void store_wide_decrypt(hls::stream<wide_t>& out_stream, wide_t* out_buffer, unsigned int num_blocks) {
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
void aes256_decrypt(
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
    
    load_wide_decrypt(in_buffer, input_stream, block_count);
    decrypt_parallel(input_stream, output_stream, key, block_count);
    store_wide_decrypt(output_stream, out_buffer, block_count);
}
}
