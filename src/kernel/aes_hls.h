#ifndef AES_HLS_H_
#define AES_HLS_H_

#include <ap_int.h>

#ifdef __cplusplus
extern "C" {
#endif

void aes256_hls(
    ap_uint<128> *in_buffer,
    ap_uint<128> *out_buffer,
    ap_uint<256> *key_buffer,
    unsigned int size
);

#ifdef __cplusplus
}
#endif

#endif
