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
#define CN_ACC 8
#else
#define CN_LANES 1
#define CN_ACC 1
#endif
#if CN_C % CN_LANES != 0
#error CN_C must be divisible by CN_LANES
#endif

enum {
    CN_K = 7, CN_PAD = 3, CN_E = 4 * CN_C,
    CN_PIXELS = CN_H * CN_W, CN_SIZE = CN_PIXELS * CN_C,
    CN_BANKS = 9, CN_BANK_DEPTH = (CN_C * CN_E + CN_BANKS - 1) / CN_BANKS,
    CN_DW_W = 0,
    CN_DW_B = CN_DW_W + CN_C * CN_K * CN_K,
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
                     const float weight[CN_C][CN_K * CN_K],
                     const float bias[CN_C], float out[CN_C]);
void layernorm_pixel(const float in[CN_C], const float gamma[CN_C],
                     const float beta[CN_C], float out[CN_C]);
void pointwise_expand(const float in[CN_C], const float weight[CN_BANKS][CN_BANK_DEPTH],
                      const float bias[CN_E], float out[CN_E]);
float gelu_scalar(float x);
void gelu_vector(float data[CN_E]);
void pointwise_project(const float in[CN_E], const float weight[CN_BANKS][CN_BANK_DEPTH],
                       const float bias[CN_C], float out[CN_C]);
void residual_pixel(const float branch[CN_C], const float skip[CN_C],
                     const float scale[CN_C], float out[CN_C]);

#ifdef __cplusplus
}
#endif
#endif
