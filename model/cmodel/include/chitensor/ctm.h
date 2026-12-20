// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_CTM_H
#define CHITENSOR_CTM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    CTM_LINE_BYTES = 64,
    CTM_SPM_LINES = 32768,
    CTM_M = 64,
    CTM_N = 64,
    CTM_K = 16
};

enum ctm_status {
    CTM_OK = 0,
    CTM_ILLEGAL = 1,
    CTM_BOUNDS = 2,
    CTM_UNINITIALIZED = 3
};

struct ctm_state {
    uint32_t tile[CTM_M][CTM_N];
    uint8_t initialized;
};

/* G0 single-slot profile. The caller owns an entire cluster scratchpad.
 * Start with zero-initialized state. Reset invalidates the tile. */
void ctm_reset(struct ctm_state *state);
enum ctm_status ctm_step(struct ctm_state *state, uint64_t word,
                         uint8_t spm[CTM_SPM_LINES * CTM_LINE_BYTES]);

#ifdef __cplusplus
}
#endif
#endif
