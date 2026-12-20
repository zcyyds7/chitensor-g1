// SPDX-License-Identifier: Apache-2.0
#include "chitensor/ctm.h"

enum { MMA_INIT = 0x40, MMA_ADD = 0x41, STORE = 0x42 };
enum { STORE_LINES = CTM_M * CTM_N * 4 / CTM_LINE_BYTES };

void ctm_reset(struct ctm_state *state) {
    state->initialized = 0;
}

static int32_t signed_byte(uint8_t bits) {
    return bits < 128 ? (int32_t)bits : (int32_t)bits - 256;
}

static void store_tile(const struct ctm_state *state, uint8_t *dst) {
    for (unsigned i = 0; i < CTM_M; ++i) {
        for (unsigned j = 0; j < CTM_N; ++j) {
            uint32_t value = state->tile[i][j];
            for (unsigned b = 0; b < 4; ++b) {
                *dst++ = (uint8_t)(value >> (8 * b));
            }
        }
    }
}

enum ctm_status ctm_step(struct ctm_state *state, uint64_t word,
                         uint8_t spm[CTM_SPM_LINES * CTM_LINE_BYTES]) {
    uint8_t op = (uint8_t)word;
    unsigned x = (word >> 16) & 0x7fff;
    unsigned y = (word >> 32) & 0x7fff;
    // All reserved bits and the G0 slot field must be zero.
    if ((word & UINT64_C(0xffff80008000ff00)) ||
        (op != MMA_INIT && op != MMA_ADD && op != STORE) || (op == STORE && y)) {
        return CTM_ILLEGAL;
    }
    if (op == STORE ? x > CTM_SPM_LINES - STORE_LINES :
        x > CTM_SPM_LINES - CTM_K || y > CTM_SPM_LINES - CTM_K) {
        return CTM_BOUNDS;
    }
    if (op != MMA_INIT && !state->initialized) {
        return CTM_UNINITIALIZED;
    }
    if (op == STORE) {
        store_tile(state, spm + x * CTM_LINE_BYTES);
        return CTM_OK;
    }
    for (unsigned i = 0; i < CTM_M; ++i) {
        for (unsigned j = 0; j < CTM_N; ++j) {
            uint32_t sum = op == MMA_INIT ? 0 : state->tile[i][j];
            for (unsigned k = 0; k < CTM_K; ++k) {
                int32_t a = signed_byte(spm[(x + k) * CTM_LINE_BYTES + i]);
                int32_t b = signed_byte(spm[(y + k) * CTM_LINE_BYTES + j]);
                sum += (uint32_t)(a * b); // modulo 2^32, including negative terms
            }
            state->tile[i][j] = sum;
        }
    }
    state->initialized = 1;
    return CTM_OK;
}
