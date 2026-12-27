#ifndef MNN_RATTLE_H
#define MNN_RATTLE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Precondition: inp and out point to readable/writable buffers of at least `len` floats,
 * and do not overlap. Returns sum_in + sum_{i=0}^{len-1} out[i]. */
float mnn_exp_base_ffi(
    const float* inp, size_t inp_len,
    float* out, size_t out_len,
    float a, float b, float c, float sum_in);

float mnn_exp_opt_ffi(
    const float* inp, size_t inp_len,
    float* out, size_t out_len,
    float a, float b, float c, float sum_in);

#ifdef __cplusplus
}
#endif

#endif /* MNN_RATTLE_H */
