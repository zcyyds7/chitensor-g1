// SPDX-License-Identifier: Apache-2.0
#include "chitensor/memory.h"

#include <limits.h>
#include <string.h>

static enum ct_status check_range(const struct ct_linear_memory *memory,
                                  uint64_t address, uint64_t length,
                                  const void *buffer) {
    if (!memory || !memory->storage || memory->bytes == 0 ||
        (length != 0 && !buffer) || length > SIZE_MAX) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (address > memory->bytes || length > memory->bytes - address) {
        return CT_STATUS_BOUNDS;
    }
    return CT_STATUS_OK;
}

enum ct_status ct_linear_memory_init(struct ct_linear_memory *memory,
                                     uint8_t *storage, uint64_t bytes) {
    if (!memory || !storage || bytes == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memory->storage = storage;
    memory->bytes = bytes;
    return CT_STATUS_OK;
}

enum ct_status ct_linear_memory_read(void *context, uint64_t physical_address,
                                     void *destination, uint64_t length) {
    struct ct_linear_memory *memory = context;
    enum ct_status status = check_range(memory, physical_address, length,
                                        destination);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (length != 0) {
        memcpy(destination, memory->storage + physical_address, (size_t)length);
    }
    return CT_STATUS_OK;
}

enum ct_status ct_linear_memory_write(void *context, uint64_t physical_address,
                                      const void *source, const uint8_t *mask,
                                      uint64_t length) {
    struct ct_linear_memory *memory = context;
    enum ct_status status = check_range(memory, physical_address, length,
                                        source);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (length == 0) {
        return CT_STATUS_OK;
    }
    const uint8_t *bytes = source;
    if (!mask) {
        memcpy(memory->storage + physical_address, bytes, (size_t)length);
        return CT_STATUS_OK;
    }
    for (uint64_t i = 0; i < length; ++i) {
        if (mask[i]) {
            memory->storage[physical_address + i] = bytes[i];
        }
    }
    return CT_STATUS_OK;
}

enum ct_status ct_memory_backend_from_linear(struct ct_memory_backend *backend,
                                             struct ct_linear_memory *memory) {
    if (!backend || !memory || !memory->storage || memory->bytes == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    backend->context = memory;
    backend->read = ct_linear_memory_read;
    backend->write = ct_linear_memory_write;
    return CT_STATUS_OK;
}
