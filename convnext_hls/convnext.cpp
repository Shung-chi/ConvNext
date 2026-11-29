#include "convnext.h"
#ifdef __SYNTHESIS__
#include <hls_math.h>
#else
#include <math.h>
#endif

/* Interleaved partial sums break a long floating-point accumulation chain.
 * LANES independent output channels are evaluated in parallel. */
void depthwise_pixel(const float rows[CN_K][CN_W][CN_C], int y, int x,
                     const float weight[CN_C][CN_K * CN_K],
                     const float bias[CN_C], float out[CN_C]) {
#pragma HLS INLINE off
DW_GROUP:
    for (int cb = 0; cb < CN_C; cb += CN_LANES) {
        float partial[CN_ACC][CN_LANES] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=partial complete dim=0
#endif
DW_TAPS:
        for (int t = 0; t < CN_K * CN_K; ++t) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            const int yy = y + t / CN_K - CN_PAD;
            const int xx = x + t % CN_K - CN_PAD;
            const int slot = t % CN_ACC;
DW_LANES:
            for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
                if (yy >= 0 && yy < CN_H && xx >= 0 && xx < CN_W)
                    partial[slot][l] += rows[yy % CN_K][xx][cb + l]
                                             * weight[cb + l][t];
            }
        }
DW_REDUCE_LANES:
        for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
            float sum = bias[cb + l];
            for (int s = 0; s < CN_ACC; ++s) sum += partial[s][l];
            out[cb + l] = sum;
        }
    }
}

void layernorm_pixel(const float in[CN_C], const float gamma[CN_C],
                     const float beta[CN_C], float out[CN_C]) {
#pragma HLS INLINE off
    float sum = 0.0f;
LN_MEAN:
    for (int c = 0; c < CN_C; ++c) sum += in[c];
    const float mean = sum / (float)CN_C;
    float var_sum = 0.0f;
LN_VARIANCE:
    for (int c = 0; c < CN_C; ++c) {
        const float d = in[c] - mean;
        var_sum += d * d;
    }
    /* Two-pass variance avoids cancellation in E[x*x] - E[x]*E[x]. */
#ifdef __SYNTHESIS__
    const float inv_std = 1.0f / hls::sqrtf(var_sum / (float)CN_C + CN_EPS);
#else
    const float inv_std = 1.0f / sqrtf(var_sum / (float)CN_C + CN_EPS);
#endif
LN_AFFINE:
    for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
        out[c] = (in[c] - mean) * inv_std * gamma[c] + beta[c];
    }
}

void pointwise_expand(const float in[CN_C], const float weight[CN_BANKS][CN_BANK_DEPTH],
                      const float bias[CN_E], float out[CN_E]) {
#pragma HLS INLINE off
#pragma HLS ARRAY_PARTITION variable=weight complete dim=1
PW1_GROUP:
    for (int ob = 0; ob < CN_E; ob += CN_LANES) {
        float partial[CN_ACC][CN_LANES] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=partial complete dim=0
#endif
PW1_INPUT:
        for (int i = 0; i < CN_C; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
PW1_LANES:
            for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
                const unsigned index = (unsigned)((ob + l) * CN_C + i);
                partial[i % CN_ACC][l] += in[i]
                    * weight[index % CN_BANKS][index / CN_BANKS];
            }
        }
PW1_REDUCE_LANES:
        for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
            float sum = bias[ob + l];
            for (int s = 0; s < CN_ACC; ++s) sum += partial[s][l];
            out[ob + l] = sum;
        }
    }
}

float gelu_scalar(float x) {
#pragma HLS INLINE
#if CN_GELU_LUT
    /* 4097 samples on [-8,8], spacing 1/256, linear interpolation.
     * Table generation is offline; there is no erf hardware in this mode. */
    static const float table[4097] = {
#include "gelu_lut.inc"
    };
#pragma HLS BIND_STORAGE variable=table type=rom_2p impl=bram
    if (x <= -8.0f) return 0.0f;
    if (x >= 8.0f) return x;
    const float position = (x + 8.0f) * 256.0f;
    const int index = (int)position;
    /* Rounding can produce 4096 for a float just below 8. */
    if (index >= 4096) return x;
    const float fraction = position - (float)index;
    return table[index] + fraction * (table[index + 1] - table[index]);
#else
#ifdef __SYNTHESIS__
    return 0.5f * x * (1.0f + hls::erff(x * 0.7071067811865475f));
#else
    return 0.5f * x * (1.0f + erff(x * 0.7071067811865475f));
#endif
#endif
}

void gelu_vector(float data[CN_E]) {
#pragma HLS INLINE off
GELU_LOOP:
    for (int c = 0; c < CN_E; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
        data[c] = gelu_scalar(data[c]);
    }
}

void pointwise_project(const float in[CN_E], const float weight[CN_BANKS][CN_BANK_DEPTH],
                       const float bias[CN_C], float out[CN_C]) {
#pragma HLS INLINE off
#pragma HLS ARRAY_PARTITION variable=weight complete dim=1
PW2_GROUP:
    for (int ob = 0; ob < CN_C; ob += CN_LANES) {
        float partial[CN_ACC][CN_LANES] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=partial complete dim=0
#endif
PW2_INPUT:
        for (int i = 0; i < CN_E; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
PW2_LANES:
            for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
                const unsigned index = (unsigned)((ob + l) * CN_E + i);
                partial[i % CN_ACC][l] += in[i]
                    * weight[index % CN_BANKS][index / CN_BANKS];
            }
        }
PW2_REDUCE_LANES:
        for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
            float sum = bias[ob + l];
            for (int s = 0; s < CN_ACC; ++s) sum += partial[s][l];
            out[ob + l] = sum;
        }
    }
}

void residual_pixel(const float branch[CN_C], const float skip[CN_C],
                     const float scale[CN_C], float out[CN_C]) {
#pragma HLS INLINE off
RESIDUAL_LOOP:
    for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
        out[c] = skip[c] + scale[c] * branch[c];
    }
}

void convnext_top(const float input[CN_SIZE],
                  const float params[CN_PARAMS], float output[CN_SIZE]) {
#pragma HLS INTERFACE m_axi port=input offset=slave bundle=gmem0 depth=CN_SIZE max_read_burst_length=64
#pragma HLS INTERFACE m_axi port=params offset=slave bundle=gmem1 depth=CN_PARAMS max_read_burst_length=64
#pragma HLS INTERFACE m_axi port=output offset=slave bundle=gmem0 depth=CN_SIZE max_write_burst_length=64
#pragma HLS INTERFACE s_axilite port=input bundle=control
#pragma HLS INTERFACE s_axilite port=params bundle=control
#pragma HLS INTERFACE s_axilite port=output bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

    static float dw_w[CN_C][CN_K * CN_K], dw_b[CN_C];
    static float ln_g[CN_C], ln_b[CN_C];
    static float pw1_w[CN_BANKS][CN_BANK_DEPTH], pw1_b[CN_E];
    static float pw2_w[CN_BANKS][CN_BANK_DEPTH], pw2_b[CN_C], scale[CN_C];
    static float rows[CN_K][CN_W][CN_C];
    float dw[CN_C], norm[CN_C], expanded[CN_E], projected[CN_C];
    float skip[CN_C], result[CN_C];
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=dw_w cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=rows cyclic factor=4 dim=3
#pragma HLS ARRAY_PARTITION variable=dw cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=expanded cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=projected cyclic factor=4 dim=1
#endif
    /* 36864/9 = 4096 words per bank at the default shape. Unlike four
     * 9216-word banks, this avoids power-of-two BRAM allocation waste. */
#pragma HLS ARRAY_PARTITION variable=pw1_w complete dim=1
#pragma HLS ARRAY_PARTITION variable=pw2_w complete dim=1
#pragma HLS BIND_STORAGE variable=pw1_w type=ram_2p impl=bram
#pragma HLS BIND_STORAGE variable=pw2_w type=ram_2p impl=bram

    /* Cache weights once per invocation, not once per pixel. */
LOAD_DW:
    for (int c = 0; c < CN_C; ++c) {
        for (int t = 0; t < CN_K * CN_K; ++t) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            dw_w[c][t] = params[CN_DW_W + c * CN_K * CN_K + t];
        }
        dw_b[c] = params[CN_DW_B + c];
        ln_g[c] = params[CN_LN_G + c];
        ln_b[c] = params[CN_LN_B + c];
        pw2_b[c] = params[CN_PW2_B + c];
        scale[c] = params[CN_SCALE + c];
    }
LOAD_PW1:
    for (int o = 0; o < CN_E; ++o) {
        for (int i = 0; i < CN_C; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            const unsigned index = (unsigned)(o * CN_C + i);
            pw1_w[index % CN_BANKS][index / CN_BANKS] = params[CN_PW1_W + index];
        }
        pw1_b[o] = params[CN_PW1_B + o];
    }
LOAD_PW2:
    for (int o = 0; o < CN_C; ++o)
        for (int i = 0; i < CN_E; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            const unsigned index = (unsigned)(o * CN_E + i);
            pw2_w[index % CN_BANKS][index / CN_BANKS] = params[CN_PW2_W + index];
        }

    /* Preload rows 0..2; at output row y, load input row y+3.
     * Any valid row needed by the 7x7 window is then present in the ring. */
PRELOAD_ROWS:
    for (int r = 0; r < CN_PAD && r < CN_H; ++r)
        for (int x = 0; x < CN_W; ++x)
            for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
                rows[r][x][c] = input[CN_INDEX(r, x, c)];
            }
OUTPUT_ROWS:
    for (int y = 0; y < CN_H; ++y) {
        const int incoming = y + CN_PAD;
        if (incoming < CN_H)
            for (int x = 0; x < CN_W; ++x)
                for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
                    rows[incoming % CN_K][x][c] = input[CN_INDEX(incoming, x, c)];
                }
OUTPUT_COLS:
        for (int x = 0; x < CN_W; ++x) {
            for (int c = 0; c < CN_C; ++c) skip[c] = rows[y % CN_K][x][c];
            depthwise_pixel(rows, y, x, dw_w, dw_b, dw);
            layernorm_pixel(dw, ln_g, ln_b, norm);
            pointwise_expand(norm, pw1_w, pw1_b, expanded);
            gelu_vector(expanded);
            pointwise_project(expanded, pw2_w, pw2_b, projected);
            residual_pixel(projected, skip, scale, result);
            for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
                output[CN_INDEX(y, x, c)] = result[c];
            }
        }
    }
}
