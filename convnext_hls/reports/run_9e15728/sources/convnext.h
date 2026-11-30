#ifndef CONVNEXT_H
#define CONVNEXT_H

/* Compile-time dimensions; defaults are exactly those in the assignment. */
#ifndef CN_C
#define CN_C 96
#endif
#ifndef CN_H
#define CN_H 32
#endif
#ifndef CN_W
#define CN_W 32
#endif
#ifndef CN_OPT
#define CN_OPT 1
#endif
#ifndef CN_GELU_LUT
#define CN_GELU_LUT 1
#endif
#if CN_OPT
#define CN_LANES 4
/* Must match the literal distance in the DEPENDENCE pragmas of convnext.cpp. */
#define CN_ACC 8
#else
#define CN_LANES 1
#define CN_ACC 1
#endif
#if CN_C % CN_LANES != 0
#error CN_C must be divisible by CN_LANES
#endif
/* Accumulation loops consume CN_ACC inputs per iteration (CN_E = 4*CN_C). */
#if CN_C % CN_ACC != 0
#error CN_C must be divisible by CN_ACC
#endif

/* Largest power of two that is <= n (n >= 1). */
constexpr int cn_pow2_floor(int n, int p = 1) {
    return p * 2 > n ? p : cn_pow2_floor(n, p * 2);
}

enum {
    CN_K = 7, CN_PAD = 3, CN_E = 4 * CN_C,
    CN_TAPS = CN_K * CN_K,
    CN_PIXELS = CN_H * CN_W, CN_SIZE = CN_PIXELS * CN_C,
    /* On-chip pointwise weights: lane l holds output channels o = l (mod
     * CN_LANES), so every unrolled lane reads its own memory with a static
     * bank index. Vitis rounds a BRAM depth up to a power of two, so each
     * lane is stored as a power-of-two "lo" part plus a small "hi" part
     * (9216 = 8192 + 1024 words at the default shape) to avoid that waste. */
    CN_PW_WORDS = CN_C * CN_E,
    CN_LANE_WORDS = CN_PW_WORDS / CN_LANES,
    CN_LO_WORDS = cn_pow2_floor(CN_LANE_WORDS),
    CN_HI_USED = CN_LANE_WORDS - CN_LO_WORDS,
    CN_HI_WORDS = CN_HI_USED > 0 ? CN_HI_USED : 1,
    CN_GELU_POINTS = 4096,
    CN_DW_W = 0,
    CN_DW_B = CN_DW_W + CN_C * CN_TAPS,
    CN_LN_G = CN_DW_B + CN_C,
    CN_LN_B = CN_LN_G + CN_C,
    CN_PW1_W = CN_LN_B + CN_C,
    CN_PW1_B = CN_PW1_W + CN_E * CN_C,
    CN_PW2_W = CN_PW1_B + CN_E,
    CN_PW2_B = CN_PW2_W + CN_C * CN_E,
    CN_SCALE = CN_PW2_B + CN_C,
    CN_PARAMS = CN_SCALE + CN_C
};

#define CN_EPS 1.0e-6f
#define CN_INDEX(y, x, c) (((y) * CN_W + (x)) * CN_C + (c))

#ifdef __cplusplus
extern "C" {
#endif

/* NHWC, batch = 1. Three disjoint DDR buffers; no in-place operation. */
void convnext_top(const float input[CN_SIZE],
                  const float params[CN_PARAMS], float output[CN_SIZE]);

void depthwise_pixel(const float rows[CN_K][CN_W][CN_C], int y, int x,
                     const float weight[CN_C][CN_TAPS],
                     const float bias[CN_C], float out[CN_C]);
void layernorm_pixel(const float in[CN_C], const float gamma[CN_C],
                     const float beta[CN_C], float out[CN_C]);
void pointwise_expand(const float in[CN_C],
                      const float w_lo[CN_LANES][CN_LO_WORDS],
                      const float w_hi[CN_LANES][CN_HI_WORDS],
                      const float bias[CN_E], float out[CN_E]);
float gelu_scalar(float x);
void gelu_vector(const float in[CN_E], float out[CN_E]);
void pointwise_project(const float in[CN_E],
                       const float w_lo[CN_LANES][CN_LO_WORDS],
                       const float w_hi[CN_LANES][CN_HI_WORDS],
                       const float bias[CN_C], float out[CN_C]);
void residual_pixel(const float branch[CN_C], const float skip[CN_C],
                    const float scale[CN_C], float out[CN_C]);

#ifdef __cplusplus
}
#endif
#endif
