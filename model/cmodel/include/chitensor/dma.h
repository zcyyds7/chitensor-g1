// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_DMA_H
#define CHITENSOR_DMA_H

#include <stdint.h>

#include "chitensor/memory.h"
#include "chitensor/scratchpad.h"
#include "chitensor/status.h"

#ifdef __cplusplus
extern "C" {
#endif

enum ct_dma_direction {
    CT_DMA_MEMORY_TO_SCRATCHPAD = 0,
    CT_DMA_SCRATCHPAD_TO_MEMORY = 1
};

struct ct_dma_desc {
    uint64_t physical_address;
    uint64_t scratchpad_offset;
    uint64_t length;
    uint32_t owner;
    uint32_t generation;
    enum ct_dma_direction direction;
};

struct ct_dma_result {
    uint64_t completed_bytes;
};

struct ct_dma {
    struct ct_scratchpad *scratchpad;
    struct ct_memory_backend backend;
    uint32_t generation;
};

/* The scratchpad and memory backend remain caller-owned. The DMA object does
 * not allocate storage or retain a copy of the transferred bytes. */
enum ct_status ct_dma_init(struct ct_dma *dma,
                           struct ct_scratchpad *scratchpad,
                           const struct ct_memory_backend *backend,
                           uint32_t generation);

/* Validate the complete descriptor before invoking the backend. A backend
 * failure reports zero committed bytes because this operation issues one
 * all-or-nothing transfer. */
enum ct_status ct_dma_transfer(const struct ct_dma *dma,
                               const struct ct_dma_desc *desc,
                               struct ct_dma_result *result);

#ifdef __cplusplus
}
#endif
#endif
