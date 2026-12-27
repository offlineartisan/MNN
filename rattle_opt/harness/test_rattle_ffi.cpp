#include "mnn_rattle.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <immintrin.h>
#include <vector>

static uint32_t fbits(float x) {
    uint32_t b;
    memcpy(&b, &x, sizeof(b));
    return b;
}

static void mnn_avx_exp_c8_ref(float* dest, const float* source, float* offset, const float* parameters, size_t countC8) {
    auto A = _mm256_broadcast_ss(offset + 0);
    auto B = _mm256_broadcast_ss(offset + 1);
    auto C = _mm256_broadcast_ss(offset + 2);
    auto p0 = _mm256_set1_ps(parameters[0]);
    auto p1 = _mm256_set1_ps(parameters[1]);
    auto p2 = _mm256_set1_ps(0.25f);
    auto p3 = _mm256_set1_ps(1.0f);
    auto p4 = _mm256_set1_ps(parameters[4]);
    auto p5 = _mm256_set1_ps(parameters[5]);
    auto p6 = _mm256_set1_ps(parameters[6]);
    auto p7 = _mm256_set1_ps(parameters[7]);
    auto xMax = _mm256_set1_ps(87);
    auto xMin = _mm256_set1_ps(-87);
    auto basic = _mm256_set1_epi32(1 << 23);
    auto temp127 = _mm256_set1_epi32(127);
    auto summer = _mm256_setzero_ps();
    for (size_t i = 0; i < countC8; ++i) {
        auto x = _mm256_mul_ps(_mm256_loadu_ps(source + i * 8), A);
        x = _mm256_add_ps(x, C);
        x = _mm256_max_ps(x, xMin);
        x = _mm256_min_ps(x, xMax);
        auto div = _mm256_mul_ps(x, p1);
        auto divInt = _mm256_cvtps_epi32(div);
        div = _mm256_cvtepi32_ps(divInt);
        auto div2 = _mm256_add_epi32(divInt, temp127);
        div2 = _mm256_mullo_epi32(div2, basic);
        auto expBasic = _mm256_castsi256_ps(div2);
        auto xRemain = _mm256_sub_ps(x, _mm256_mul_ps(div, p0));
        auto t = _mm256_mul_ps(xRemain, p2);
        auto c0 = _mm256_mul_ps(p7, t);
        auto c1 = _mm256_add_ps(c0, p6);
        auto c2 = _mm256_mul_ps(c1, t);
        auto c3 = _mm256_add_ps(c2, p5);
        auto c4 = _mm256_mul_ps(c3, t);
        auto c5 = _mm256_add_ps(c4, p4);
        auto c6 = _mm256_mul_ps(c5, t);
        auto c7 = _mm256_add_ps(c6, p3);
        auto c8 = _mm256_mul_ps(c7, t);
        auto c9 = _mm256_add_ps(c8, p3);
        auto expRemain = _mm256_mul_ps(c9, c9);
        expRemain = _mm256_mul_ps(expRemain, expRemain);
        auto res = _mm256_add_ps(_mm256_mul_ps(expBasic, expRemain), B);
        _mm256_storeu_ps(dest + 8 * i, res);
        summer = _mm256_add_ps(summer, res);
    }
    float tmp[8];
    _mm256_storeu_ps(tmp, summer);
    float total = offset[3];
    for (int i = 0; i < 8; ++i) total += tmp[i];
    offset[3] = total;
}

int main() {
    static const float params[] = {
        (float)logf(2.0f), 1.0f / (float)logf(2.0f), 0.25f, 1.0f,
        0.5f, 1.0f / 6.0f, 1.0f / 24.0f, 1.0f / 120.0f
    };

    const size_t N = 174008; // multiple of 8 covering [-87, 87] step 0.001
    std::vector<float> inp(N), ob(N), oo(N), oa(N);
    for (size_t i = 0; i < N; ++i) {
        inp[i] = -87.0f + 0.001f * static_cast<float>(i % 174001);
    }
    float off[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    mnn_avx_exp_c8_ref(oa.data(), inp.data(), off, params, N / 8);
    mnn_exp_base_ffi(inp.data(), inp.size(), ob.data(), ob.size(), 1.0f, 0.0f, 0.0f, 0.0f);
    mnn_exp_opt_ffi(inp.data(), inp.size(), oo.data(), oo.size(), 1.0f, 0.0f, 0.0f, 0.0f);

    size_t diff_bo = 0, diff_ao = 0;
    for (size_t i = 0; i < N; ++i) {
        if (fbits(ob[i]) != fbits(oo[i])) ++diff_bo;
        if (fbits(oa[i]) != fbits(oo[i])) ++diff_ao;
    }
    printf("N=%zu: base_vs_opt_diff=%zu  avx_vs_opt_diff=%zu\n", N, diff_bo, diff_ao);
    if (diff_bo != 0 || diff_ao != 0) {
        fprintf(stderr, "PARITY FAILURE!\n");
        return 1;
    }

    // Check tail parity across lengths 0..25
    float edge[] = {-87.0f, -0.69f, -0.5f, 0.0f, -0.0f, 0.5f, 0.69f, 1.0f, 87.0f, -87.0f, 2.5f, -3.5f,
                    10.0f, -10.0f, 50.0f, -50.0f, 86.9f, -86.9f, 100.0f, -100.0f, 0.3465f, -0.3465f,
                    0.7f, -0.7f, 87.0f};
    for (size_t n = 0; n <= 25; ++n) {
        std::vector<float> b(n), o(n);
        mnn_exp_base_ffi(edge, n, b.data(), n, 1.0f, 0.0f, 0.0f, 0.0f);
        mnn_exp_opt_ffi(edge, n, o.data(), n, 1.0f, 0.0f, 0.0f, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            if (fbits(b[i]) != fbits(o[i])) {
                fprintf(stderr, "TAIL PARITY FAILURE at n=%zu i=%zu\n", n, i);
                return 1;
            }
        }
    }
    printf("ALL RATTLE FFI PARITY CHECKS PASSED (0 ULP, 0 diff)\n");
    return 0;
}
