#include "convnext.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef CN_ON_ZYNQ
#include "zynq_driver.h"
#else
static int run_dut(const float *input, const float *p, float *out) {
    convnext_top(input, p, out);
    return 0;
}
#endif

/* Software-only golden model: double precision, direct DDR indexing,
 * no ring buffer, no blocked/interleaved reductions, no DUT subroutines. */
static void reference(const float *input, const float *p, double *out) {
    const double eps = (double)CN_EPS;
    for (int y = 0; y < CN_H; ++y) {
        for (int x = 0; x < CN_W; ++x) {
            double d[CN_C], n[CN_C], a[CN_E];
            for (int c = 0; c < CN_C; ++c) {
                double v = p[CN_DW_B + c];
                for (int ky = 0; ky < CN_K; ++ky) {
                    for (int kx = 0; kx < CN_K; ++kx) {
                        int yy = y + ky - CN_PAD, xx = x + kx - CN_PAD;
                        if (yy >= 0 && yy < CN_H && xx >= 0 && xx < CN_W)
                            v += (double)input[CN_INDEX(yy, xx, c)]
                               * p[CN_DW_W + c * CN_TAPS + ky * CN_K + kx];
                    }
                }
                d[c] = v;
            }
            double mean = 0.0, variance = 0.0;
            for (int c = 0; c < CN_C; ++c) mean += d[c];
            mean /= CN_C;
            for (int c = 0; c < CN_C; ++c) variance += (d[c] - mean) * (d[c] - mean);
            variance /= CN_C;
            for (int c = 0; c < CN_C; ++c)
                n[c] = (d[c] - mean) / std::sqrt(variance + eps)
                     * p[CN_LN_G + c] + p[CN_LN_B + c];
            for (int o = 0; o < CN_E; ++o) {
                double v = p[CN_PW1_B + o];
                for (int i = 0; i < CN_C; ++i)
                    v += n[i] * p[CN_PW1_W + o * CN_C + i];
                a[o] = 0.5 * v * (1.0 + std::erf(v / std::sqrt(2.0)));
            }
            for (int o = 0; o < CN_C; ++o) {
                double v = p[CN_PW2_B + o];
                for (int i = 0; i < CN_E; ++i)
                    v += a[i] * p[CN_PW2_W + o * CN_E + i];
                out[CN_INDEX(y, x, o)] = input[CN_INDEX(y, x, o)] + v * p[CN_SCALE + o];
            }
        }
    }
}

static uint32_t rng = 0x12345678u;
static float random_signed() {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (float)(rng & 0x00ffffffu) / 8388608.0f - 1.0f;
}

static void initialize(float *input, float *p) {
    for (int i = 0; i < CN_SIZE; ++i) input[i] = random_signed();
    for (int i = 0; i < CN_PARAMS; ++i) p[i] = 0.0f;
    for (int c = 0; c < CN_C; ++c) {
        for (int t = 0; t < CN_TAPS; ++t) p[CN_DW_W + c * CN_TAPS + t] = 0.1f * random_signed();
        p[CN_DW_B + c] = 0.05f * random_signed();
        p[CN_LN_G + c] = 1.0f + 0.1f * random_signed();
        p[CN_LN_B + c] = 0.1f * random_signed();
        p[CN_PW2_B + c] = 0.05f * random_signed();
        /* Large enough to expose branch bugs; don't hide them behind 1e-6. */
        p[CN_SCALE + c] = 0.3f + 0.7f * random_signed();
    }
    for (int o = 0; o < CN_E; ++o) {
        for (int i = 0; i < CN_C; ++i)
            p[CN_PW1_W + o * CN_C + i] = 0.08f * random_signed();
        p[CN_PW1_B + o] = 0.1f * random_signed();
    }
    for (int o = 0; o < CN_C; ++o)
        for (int i = 0; i < CN_E; ++i)
            p[CN_PW2_W + o * CN_E + i] = 0.04f * random_signed();
}

/* Observed float-vs-double error is about 1.5e-6 at the default shape; the
 * bound keeps roughly 10x margin so real indexing or ordering bugs still fail. */
static const double kAbsTol = 2e-5, kRelTol = 2e-5;

static int compare(const char *name, const float *actual, const double *expected) {
    const char *dump_path = std::getenv("CN_DUMP_PATH");
    static int dump_frame = 0;
    if (dump_path) {
        FILE *dump = std::fopen(dump_path, dump_frame++ ? "ab" : "wb");
        if (!dump) return 1;
        const size_t written = std::fwrite(actual, sizeof(float), CN_SIZE, dump);
        std::fclose(dump);
        if (written != CN_SIZE) return 1;
    }

    int bad = 0;
    double max_abs = 0.0, squared = 0.0;
    for (int i = 0; i < CN_SIZE; ++i) {
        double err = std::fabs((double)actual[i] - expected[i]);
        if (err > max_abs) max_abs = err;
        squared += err * err;
        if (!std::isfinite(actual[i]) || !std::isfinite(expected[i]) ||
            err > kAbsTol + kRelTol * std::fabs(expected[i])) {
            if (bad < 3) std::printf("  mismatch[%d]: actual=%.9g expected=%.12g\n",
                                     i, actual[i], expected[i]);
            ++bad;
        }
    }
    std::printf("%-24s %s  max_abs=%.3e  RMSE=%.3e  mismatches=%d\n", name,
                bad ? "FAIL" : "PASS", max_abs, std::sqrt(squared / CN_SIZE), bad);
    return bad != 0;
}

/* Module tests have analytical expected values, not just a second loop copy. */
static int module_tests() {
    int bad = 0;
    float in[CN_C], gamma[CN_C], beta[CN_C], out[CN_C];
    for (int c = 0; c < CN_C; ++c) {
        in[c] = 3.5f;
        gamma[c] = 1.7f;
        beta[c] = (float)c / CN_C;
    }
    layernorm_pixel(in, gamma, beta, out);
    for (int c = 0; c < CN_C; ++c)
        if (!std::isfinite(out[c]) || std::fabs(out[c] - beta[c]) > 1e-6f) ++bad;
    /* Alternating +a/-a: mean 0, variance a*a, so
     * out = +/-gamma * a / sqrt(a*a + eps) + beta exactly. */
    if (CN_C % 2 == 0) {
        const double a = 0.75;
        for (int c = 0; c < CN_C; ++c) in[c] = (c % 2 ? -1.0f : 1.0f) * (float)a;
        layernorm_pixel(in, gamma, beta, out);
        const double norm = a / std::sqrt(a * a + (double)CN_EPS);
        for (int c = 0; c < CN_C; ++c) {
            const double want = (c % 2 ? -1.0 : 1.0) * gamma[c] * norm + beta[c];
            if (!std::isfinite(out[c]) || std::fabs(out[c] - want) > 2e-6) ++bad;
        }
    }
    double max_gelu_error = 0.0;
    for (int k = -20000; k <= 20000; ++k) {
        float x = (float)k / 2000.0f;
        double exact = 0.5 * x * (1.0 + std::erf((double)x / std::sqrt(2.0)));
        float actual = gelu_scalar(x);
        const double err = std::fabs(actual - exact);
        if (err > max_gelu_error) max_gelu_error = err;
        if (!std::isfinite(actual) || err > 3e-6) ++bad;
    }
    std::printf("module LN and GELU       %s\n", bad ? "FAIL" : "PASS");
    std::printf("GELU versus erf: max_abs=%.3e (40001 sample points)\n", max_gelu_error);
    return bad != 0;
}

int main() {
    static float input[CN_SIZE] __attribute__((aligned(64)));
    static float p[CN_PARAMS] __attribute__((aligned(64)));
    static float actual[CN_SIZE] __attribute__((aligned(64)));
    static double expected[CN_SIZE];
    int failed = module_tests();
    std::printf("Shape H=%d W=%d C=%d, params=%d, optimized=%d\n",
                CN_H, CN_W, CN_C, CN_PARAMS, CN_OPT);
    initialize(input, p);
    reference(input, p, expected);
    if (run_dut(input, p, actual)) return 1;
    failed += compare("random frame 1", actual, expected);
#ifndef CN_TB_QUICK
    std::memset(input, 0, sizeof(input));
    reference(input, p, expected);
    if (run_dut(input, p, actual)) return 1;
    failed += compare("zero input with biases", actual, expected);

    /* Zero variance with nontrivial LN beta, padding and per-channel weights. */
    for (int c = 0; c < CN_C; ++c) p[CN_DW_B + c] = 0.0f;
    for (int c = 0; c < CN_C; ++c) {
        input[CN_INDEX(0, 0, c)] = 0.5f + 0.01f * c;
        input[CN_INDEX(CN_H - 1, CN_W - 1, c)] = -0.3f;
    }
    reference(input, p, expected);
    if (run_dut(input, p, actual)) return 1;
    failed += compare("corner impulses", actual, expected);

    initialize(input, p);  // changed weights AND input on a repeated invocation
    reference(input, p, expected);
    if (run_dut(input, p, actual)) return 1;
    failed += compare("random frame 2", actual, expected);
#endif
    for (int c = 0; c < CN_C; ++c) p[CN_SCALE + c] = 0.0f;
    for (int i = 0; i < CN_SIZE; ++i) expected[i] = input[i];
    if (run_dut(input, p, actual)) return 1;
    failed += compare("zero scale => identity", actual, expected);
    std::printf("%s\n", failed ? "TEST FAILED" : "ALL TESTS PASSED");
    return failed ? 1 : 0;
}
