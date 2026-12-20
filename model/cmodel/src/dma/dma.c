// SPDX-License-Identifier: Apache-2.0
#include "chitensor/dma.h"

#include <limits.h>
#include <stddef.h>

static int valid_dma(const struct ct_dma *dma) {
    return dma && dma->scratchpad && dma->scratchpad->storage &&
           dma->scratchpad->bytes != 0 && dma->backend.read &&
           dma->backend.write && dma->generation != 0 &&
           dma->scratchpad->generation == dma->generation;
}

static enum ct_status validate_desc(const struct ct_dma *dma,
                                   const struct ct_dma_desc *desc,
                                   const struct ct_dma_result *result) {
    if (!valid_dma(dma) || !desc || !result || desc->generation == 0 ||
        desc->length == 0 || desc->length > SIZE_MAX) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (desc->generation != dma->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    if (desc->owner != dma->scratchpad->owner) {
        return CT_STATUS_OWNERSHIP;
    }
    if (desc->direction != CT_DMA_MEMORY_TO_SCRATCHPAD &&
        desc->direction != CT_DMA_SCRATCHPAD_TO_MEMORY) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (desc->physical_address > UINT64_MAX - desc->length ||
        desc->scratchpad_offset > dma->scratchpad->bytes ||
        desc->length > dma->scratchpad->bytes - desc->scratchpad_offset) {
        return CT_STATUS_BOUNDS;
    }
    return CT_STATUS_OK;
}

enum ct_status ct_dma_init(struct ct_dma *dma,
                           struct ct_scratchpad *scratchpad,
                           const struct ct_memory_backend *backend,
                           uint32_t generation) {
    if (!dma || !scratchpad || !scratchpad->storage ||
        scratchpad->bytes == 0 || !backend || !backend->read ||
        !backend->write || generation == 0 ||
        scratchpad->generation != generation) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    dma->scratchpad = scratchpad;
    dma->backend = *backend;
    dma->generation = generation;
    return CT_STATUS_OK;
}

enum ct_status ct_dma_transfer(const struct ct_dma *dma,
                               const struct ct_dma_desc *desc,
                               struct ct_dma_result *result) {
    enum ct_status status = validate_desc(dma, desc, result);
    if (status != CT_STATUS_OK) {
        return status;
    }

    uint8_t *scratchpad = dma->scratchpad->storage +
                          (size_t)desc->scratchpad_offset;
    if (desc->direction == CT_DMA_MEMORY_TO_SCRATCHPAD) {
        status = dma->backend.read(dma->backend.context,
                                   desc->physical_address, scratchpad,
                                   desc->length);
    } else {
        status = dma->backend.write(dma->backend.context,
                                    desc->physical_address, scratchpad, NULL,
                                    desc->length);
    }
    if (status != CT_STATUS_OK) {
        result->completed_bytes = 0;
        return status;
    }
    result->completed_bytes = desc->length;
    return CT_STATUS_OK;
}
