// SPDX-License-Identifier: Apache-2.0
#include "chitensor/scratchpad.h"

#include <string.h>

static enum ct_status authorize(const struct ct_scratchpad *scratchpad,
                                uint32_t owner, uint32_t generation,
                                uint64_t offset, uint64_t length,
                                const void *buffer) {
    if (!scratchpad || !scratchpad->storage || scratchpad->bytes == 0 ||
        generation == 0 || (length != 0 && !buffer)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (owner != scratchpad->owner) {
        return CT_STATUS_OWNERSHIP;
    }
    if (generation != scratchpad->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    if (offset > scratchpad->bytes || length > scratchpad->bytes - offset) {
        return CT_STATUS_BOUNDS;
    }
    return CT_STATUS_OK;
}

enum ct_status ct_scratchpad_bind(struct ct_scratchpad *scratchpad,
                                  uint8_t *storage, uint64_t bytes,
                                  uint32_t owner, uint32_t generation) {
    if (!scratchpad || !storage || bytes == 0 || generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    scratchpad->storage = storage;
    scratchpad->bytes = bytes;
    scratchpad->owner = owner;
    scratchpad->generation = generation;
    return CT_STATUS_OK;
}

enum ct_status ct_scratchpad_read(const struct ct_scratchpad *scratchpad,
                                  uint32_t owner, uint32_t generation,
                                  uint64_t offset, void *dst, uint64_t length) {
    enum ct_status status = authorize(scratchpad, owner, generation, offset,
                                      length, dst);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (length != 0) {
        memcpy(dst, scratchpad->storage + offset, (size_t)length);
    }
    return CT_STATUS_OK;
}

enum ct_status ct_scratchpad_write(struct ct_scratchpad *scratchpad,
                                   uint32_t owner, uint32_t generation,
                                   uint64_t offset, const void *src,
                                   uint64_t length) {
    enum ct_status status = authorize(scratchpad, owner, generation, offset,
                                      length, src);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (length != 0) {
        memcpy(scratchpad->storage + offset, src, (size_t)length);
    }
    return CT_STATUS_OK;
}

enum ct_status ct_scratchpad_clear(struct ct_scratchpad *scratchpad,
                                   uint32_t owner, uint32_t generation,
                                   uint64_t offset, uint64_t length) {
    enum ct_status status = authorize(scratchpad, owner, generation, offset,
                                      length, scratchpad);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (length != 0) {
        memset(scratchpad->storage + offset, 0, (size_t)length);
    }
    return CT_STATUS_OK;
}
