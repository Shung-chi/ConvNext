#include "convnext.h"
#ifdef __SYNTHESIS__
#include <hls_math.h>
#else
#include <math.h>
#endif

/* Accumulations below use CN_ACC interleaved partial sums: iteration i only
 * touches partial[i % CN_ACC], so the true loop-carried distance is CN_ACC.
 * The slot index is dynamic, so HLS cannot prove this by itself and falls
 * back to distance 1 (II=3 in the 2021.2 reports). The DEPENDENCE pragmas
 * state the real distance; it must equal CN_ACC. */
#if CN_OPT
static_assert(CN_ACC == 8, "DEPENDENCE pragmas in this file use distance=8");
#endif

/* Pointwise weight storage, see CN_LO_WORDS in convnext.h. The bank (lane)
 * is a compile-time constant in every unrolled caller, so there is no
 * divider and no wide bank multiplexer, only a 2:1 lo/hi select. */
static float pw_read(const float lo[CN_LANES][CN_LO_WORDS],
                     const float hi[CN_LANES][CN_HI_WORDS], int lane, int addr) {
#pragma HLS INLINE
    if (CN_HI_USED == 0 || addr < CN_LO_WORDS) return lo[lane][addr];
    return hi[lane][addr - CN_LO_WORDS];
}

static void pw_write(float lo[CN_LANES][CN_LO_WORDS], float hi[CN_LANES][CN_HI_WORDS],
                     int lane, int addr, float value) {
#pragma HLS INLINE
    if (CN_HI_USED == 0 || addr < CN_LO_WORDS) lo[lane][addr] = value;
    else hi[lane][addr - CN_LO_WORDS] = value;
}

/* LANES independent output channels are evaluated in parallel. */
void depthwise_pixel(const float rows[CN_K][CN_W][CN_C], int y, int x,
                     const float weight[CN_C][CN_TAPS],
                     const float bias[CN_C], float out[CN_C]) {
#pragma HLS INLINE off
DW_GROUP:
    for (int cb = 0; cb < CN_C; cb += CN_LANES) {
        float partial[CN_ACC][CN_LANES] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=partial complete dim=0
#endif
DW_TAPS:
        for (int t = 0; t < CN_TAPS; ++t) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=partial type=inter direction=RAW distance=8 dependent=true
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
    float mean_part[CN_ACC] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=mean_part complete dim=0
#endif
LN_MEAN:
    for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=mean_part type=inter direction=RAW distance=8 dependent=true
#endif
        mean_part[c % CN_ACC] += in[c];
    }
    float sum = 0.0f;
    for (int s = 0; s < CN_ACC; ++s) sum += mean_part[s];
    const float mean = sum / (float)CN_C;

    /* Two-pass variance avoids cancellation in E[x*x] - E[x]*E[x]. */
    float var_part[CN_ACC] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=var_part complete dim=0
#endif
LN_VARIANCE:
    for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=var_part type=inter direction=RAW distance=8 dependent=true
#endif
        const float d = in[c] - mean;
        var_part[c % CN_ACC] += d * d;
    }
    float var_sum = 0.0f;
    for (int s = 0; s < CN_ACC; ++s) var_sum += var_part[s];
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

/* Output channel o = g*CN_LANES + l lives in lane l at address g*CN_C + i. */
void pointwise_expand(const float in[CN_C],
                      const float w_lo[CN_LANES][CN_LO_WORDS],
                      const float w_hi[CN_LANES][CN_HI_WORDS],
                      const float bias[CN_E], float out[CN_E]) {
#pragma HLS INLINE off
#pragma HLS ARRAY_PARTITION variable=w_lo complete dim=1
#pragma HLS ARRAY_PARTITION variable=w_hi complete dim=1
PW1_GROUP:
    for (int g = 0; g < CN_E / CN_LANES; ++g) {
        const int ob = g * CN_LANES;
        const int base = g * CN_C;
        float partial[CN_ACC][CN_LANES] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=partial complete dim=0
#endif
PW1_INPUT:
        for (int i = 0; i < CN_C; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=partial type=inter direction=RAW distance=8 dependent=true
#endif
PW1_LANES:
            for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
                partial[i % CN_ACC][l] += in[i] * pw_read(w_lo, w_hi, l, base + i);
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
    /* 4096 samples GELU(-8 + i/256), i = 0..4095, with linear interpolation.
     * Exactly 4096 words fits 8 BRAM18; 4097 was rounded up to 16 BRAM18.
     * Table generation is offline; there is no erf hardware in this mode. */
    static const float table[CN_GELU_POINTS] = {
#include "gelu_lut.inc"
    };
#pragma HLS BIND_STORAGE variable=table type=rom_2p impl=bram
    if (x <= -8.0f) return 0.0f;
    if (x >= 8.0f) return x;
    const float position = (x + 8.0f) * 256.0f;
    const int index = (int)position;
    /* Last segment [8 - 1/256, 8): GELU(x) = x * Phi(x) differs from x by
     * less than 1e-14. This also covers rounding of a float just below 8. */
    if (index >= CN_GELU_POINTS - 1) return x;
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

/* Separate input and output arrays: the in-place version created a false
 * loop-carried dependence (II=14) and a 40.9 ns combinational fmul path. */
void gelu_vector(const float in[CN_E], float out[CN_E]) {
#pragma HLS INLINE off
GELU_LOOP:
    for (int c = 0; c < CN_E; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
        out[c] = gelu_scalar(in[c]);
    }
}

/* Output channel o = g*CN_LANES + l lives in lane l at address g*CN_E + i. */
void pointwise_project(const float in[CN_E],
                       const float w_lo[CN_LANES][CN_LO_WORDS],
                       const float w_hi[CN_LANES][CN_HI_WORDS],
                       const float bias[CN_C], float out[CN_C]) {
#pragma HLS INLINE off
#pragma HLS ARRAY_PARTITION variable=w_lo complete dim=1
#pragma HLS ARRAY_PARTITION variable=w_hi complete dim=1
PW2_GROUP:
    for (int g = 0; g < CN_C / CN_LANES; ++g) {
        const int ob = g * CN_LANES;
        const int base = g * CN_E;
        float partial[CN_ACC][CN_LANES] = {};
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=partial complete dim=0
#endif
PW2_INPUT:
        for (int i = 0; i < CN_E; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#pragma HLS DEPENDENCE variable=partial type=inter direction=RAW distance=8 dependent=true
#endif
PW2_LANES:
            for (int l = 0; l < CN_LANES; ++l) {
#if CN_OPT
#pragma HLS UNROLL
#endif
                partial[i % CN_ACC][l] += in[i] * pw_read(w_lo, w_hi, l, base + i);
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

/* One contiguous burst per parameter vector. */
static void load_vector(const float params[CN_PARAMS], int offset, int n, float dst[]) {
#pragma HLS INLINE
LOAD_VECTOR:
    for (int k = 0; k < n; ++k) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
        dst[k] = params[offset + k];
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

    static float dw_w[CN_C][CN_TAPS], dw_b[CN_C];
    static float ln_g[CN_C], ln_b[CN_C];
    static float pw1_lo[CN_LANES][CN_LO_WORDS], pw1_hi[CN_LANES][CN_HI_WORDS], pw1_b[CN_E];
    static float pw2_lo[CN_LANES][CN_LO_WORDS], pw2_hi[CN_LANES][CN_HI_WORDS], pw2_b[CN_C];
    static float scale[CN_C];
    static float rows[CN_K][CN_W][CN_C];
    float dw[CN_C], norm[CN_C], expanded[CN_E], activated[CN_E], projected[CN_C];
    float skip[CN_C], result[CN_C];
#if CN_OPT
#pragma HLS ARRAY_PARTITION variable=dw_w cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=rows cyclic factor=4 dim=3
#pragma HLS ARRAY_PARTITION variable=dw cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=expanded cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=projected cyclic factor=4 dim=1
#endif
#pragma HLS ARRAY_PARTITION variable=pw1_lo complete dim=1
#pragma HLS ARRAY_PARTITION variable=pw1_hi complete dim=1
#pragma HLS ARRAY_PARTITION variable=pw2_lo complete dim=1
#pragma HLS ARRAY_PARTITION variable=pw2_hi complete dim=1
#pragma HLS BIND_STORAGE variable=pw1_lo type=ram_2p impl=bram
#pragma HLS BIND_STORAGE variable=pw1_hi type=ram_2p impl=bram
#pragma HLS BIND_STORAGE variable=pw2_lo type=ram_2p impl=bram
#pragma HLS BIND_STORAGE variable=pw2_hi type=ram_2p impl=bram

    /* Cache weights once per invocation, not once per pixel. Each loop reads
     * one contiguous region of params in address order (one burst stream). */
LOAD_DW_W:
    for (int c = 0; c < CN_C; ++c)
        for (int t = 0; t < CN_TAPS; ++t) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            dw_w[c][t] = params[CN_DW_W + c * CN_TAPS + t];
        }
    load_vector(params, CN_DW_B, CN_C, dw_b);
    load_vector(params, CN_LN_G, CN_C, ln_g);
    load_vector(params, CN_LN_B, CN_C, ln_b);
LOAD_PW1_W:
    for (int o = 0; o < CN_E; ++o)
        for (int i = 0; i < CN_C; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            pw_write(pw1_lo, pw1_hi, o % CN_LANES, (o / CN_LANES) * CN_C + i,
                     params[CN_PW1_W + o * CN_C + i]);
        }
    load_vector(params, CN_PW1_B, CN_E, pw1_b);
LOAD_PW2_W:
    for (int o = 0; o < CN_C; ++o)
        for (int i = 0; i < CN_E; ++i) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
            pw_write(pw2_lo, pw2_hi, o % CN_LANES, (o / CN_LANES) * CN_E + i,
                     params[CN_PW2_W + o * CN_E + i]);
        }
    load_vector(params, CN_PW2_B, CN_C, pw2_b);
    load_vector(params, CN_SCALE, CN_C, scale);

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
SKIP_COPY:
            for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
                skip[c] = rows[y % CN_K][x][c];
            }
            depthwise_pixel(rows, y, x, dw_w, dw_b, dw);
            layernorm_pixel(dw, ln_g, ln_b, norm);
            pointwise_expand(norm, pw1_lo, pw1_hi, pw1_b, expanded);
            gelu_vector(expanded, activated);
            pointwise_project(activated, pw2_lo, pw2_hi, pw2_b, projected);
            residual_pixel(projected, skip, scale, result);
STORE_PIXEL:
            for (int c = 0; c < CN_C; ++c) {
#if CN_OPT
#pragma HLS PIPELINE II=1
#endif
                output[CN_INDEX(y, x, c)] = result[c];
            }
        }
    }
}
