// SPDX-License-Identifier: Apache-2.0
#include "chitensor/ctm.h"
#include "check.h"
#include <string.h>

int main(void) {
    static struct ctm_state state;
    static uint8_t spm[CTM_SPM_LINES * CTM_LINE_BYTES];
    // Each k contributes (-128) * (-128). Exercise the wrap at 2^32.
    memset(spm, 128, CTM_K * CTM_LINE_BYTES);
    CHECK(ctm_step(&state, 0x40, spm) == CTM_OK);
    CHECK(state.tile[0][0] == 262144);
    state.tile[0][0] = UINT32_MAX;
    CHECK(ctm_step(&state, 0x41, spm) == CTM_OK);
    CHECK(state.tile[0][0] == 262143);
    CHECK(ctm_step(&state, 0x42, spm) == CTM_OK);
    CHECK(spm[0] == 255 && spm[1] == 255 && spm[2] == 3 && spm[3] == 0);
    ctm_reset(&state);
    CHECK(ctm_step(&state, 0x42, spm) == CTM_UNINITIALIZED);
    return 0;
}
