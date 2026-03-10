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
 * @file aes_encrypt.h
 * @brief AES-256 ECB 加密内核接口
 *        Ultra High Performance Version
 */

#ifndef AES_ENCRYPT_H_
#define AES_ENCRYPT_H_

#include <ap_int.h>

#ifdef __cplusplus
extern "C" {
#endif

void aes256_encrypt(
    ap_uint<128> *in_buffer,
    ap_uint<128> *out_buffer,
    ap_uint<256> *key_buffer,
    unsigned int size
);

#ifdef __cplusplus
}
#endif

#endif
