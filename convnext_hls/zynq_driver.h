#ifndef CONVNEXT_ZYNQ_DRIVER_H
#define CONVNEXT_ZYNQ_DRIVER_H
/* Bare-metal Zynq-7000, Vitis 2021.2 BSP. Requires an implemented hardware
 * platform with the HLS IP, DDR, AXI control and HP memory connections. */
#include "xparameters.h"
#include "xconvnext_top.h"
#include "xil_cache.h"
#include "xtime_l.h"
#include <cstdint>
#include <cstdio>

/* Override if the instance name in your block design is different. */
#ifndef CN_DEVICE_ID
#define CN_DEVICE_ID XPAR_CONVNEXT_TOP_0_DEVICE_ID
#endif

static int run_dut(const float *input, const float *p, float *out) {
    static XConvnext_top ip;
    static bool initialized = false;
    if (!initialized) {
        if (XConvnext_top_Initialize(&ip, CN_DEVICE_ID) != XST_SUCCESS) {
            std::printf("Cannot initialize ConvNeXt IP\n");
            return 1;
        }
        initialized = true;
    }
    /* Arrays must reside in DDR; the linker must put .bss and .data there.
     * Bare-metal Cortex-A9 uses direct physical addresses for these buffers. */
    Xil_DCacheFlushRange((INTPTR)input, CN_SIZE * sizeof(float));
    Xil_DCacheFlushRange((INTPTR)p, CN_PARAMS * sizeof(float));
    Xil_DCacheFlushRange((INTPTR)out, CN_SIZE * sizeof(float));
    XConvnext_top_Set_input_r(&ip, (u64)(uintptr_t)input);
    XConvnext_top_Set_params(&ip, (u64)(uintptr_t)p);
    XConvnext_top_Set_output_r(&ip, (u64)(uintptr_t)out);
    XTime start, now;
    XTime_GetTime(&start);
    XConvnext_top_Start(&ip);
    while (!XConvnext_top_IsDone(&ip)) {
        XTime_GetTime(&now);
        if ((now - start) > 300ULL * COUNTS_PER_SECOND) {
            std::printf("ConvNeXt IP timeout\n");
            return 1;
        }
    }
    XTime_GetTime(&now);
    Xil_DCacheInvalidateRange((INTPTR)out, CN_SIZE * sizeof(float));
    std::printf("FPGA elapsed %.3f ms (includes DDR reads and weight loading)\n",
                1000.0 * (double)(now - start) / COUNTS_PER_SECOND);
    return 0;
}
#endif
