// SPDX-License-Identifier: Apache-2.0
#include "chitensor/dma.h"
#include "check.h"

#include <stdbool.h>
#include <string.h>

struct test_memory {
    uint8_t bytes[64];
    bool fail_read;
    bool fail_write;
    unsigned reads;
    unsigned writes;
};

static enum ct_status test_read(void *context, uint64_t address,
                                void *destination, uint64_t length) {
    struct test_memory *memory = context;
    ++memory->reads;
    if (memory->fail_read) {
        return CT_STATUS_BUSY;
    }
    if (address > sizeof(memory->bytes) ||
        length > sizeof(memory->bytes) - address) {
        return CT_STATUS_BOUNDS;
    }
    memcpy(destination, memory->bytes + address, (size_t)length);
    return CT_STATUS_OK;
}

static enum ct_status test_write(void *context, uint64_t address,
                                 const void *source, const uint8_t *mask,
                                 uint64_t length) {
    struct test_memory *memory = context;
    ++memory->writes;
    if (memory->fail_write) {
        return CT_STATUS_BUSY;
    }
    if (address > sizeof(memory->bytes) ||
        length > sizeof(memory->bytes) - address) {
        return CT_STATUS_BOUNDS;
    }
    const uint8_t *bytes = source;
    for (uint64_t i = 0; i < length; ++i) {
        if (!mask || mask[i]) {
            memory->bytes[address + i] = bytes[i];
        }
    }
    return CT_STATUS_OK;
}

int main(void) {
    struct test_memory memory = {0};
    for (unsigned i = 0; i < sizeof(memory.bytes); ++i) {
        memory.bytes[i] = (uint8_t)(0x40 + i);
    }
    struct ct_memory_backend backend = {
        .context = &memory,
        .read = test_read,
        .write = test_write,
    };

    uint8_t storage[32];
    memset(storage, 0xaa, sizeof(storage));
    struct ct_scratchpad scratchpad;
    CHECK(ct_scratchpad_bind(&scratchpad, storage, sizeof(storage), 17, 4) ==
          CT_STATUS_OK);
    struct ct_dma dma;
    CHECK(ct_dma_init(&dma, &scratchpad, &backend, 4) == CT_STATUS_OK);

    const struct ct_dma_desc load = {
        .physical_address = 8,
        .scratchpad_offset = 6,
        .length = 12,
        .owner = 17,
        .generation = 4,
        .direction = CT_DMA_MEMORY_TO_SCRATCHPAD,
    };
    struct ct_dma_result result = {.completed_bytes = UINT64_MAX};
    CHECK(ct_dma_transfer(&dma, &load, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == load.length && memory.reads == 1);
    CHECK(memcmp(storage + load.scratchpad_offset,
                 memory.bytes + load.physical_address, load.length) == 0);

    for (unsigned i = 0; i < load.length; ++i) {
        storage[load.scratchpad_offset + i] = (uint8_t)(0xd0 + i);
    }
    const struct ct_dma_desc store = {
        .physical_address = 24,
        .scratchpad_offset = 6,
        .length = 12,
        .owner = 17,
        .generation = 4,
        .direction = CT_DMA_SCRATCHPAD_TO_MEMORY,
    };
    CHECK(ct_dma_transfer(&dma, &store, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == store.length && memory.writes == 1);
    CHECK(memcmp(memory.bytes + store.physical_address,
                 storage + store.scratchpad_offset, store.length) == 0);

    struct ct_dma_result unchanged = {.completed_bytes = 0xdead};
    struct ct_dma_desc bad_owner = load;
    bad_owner.owner = 18;
    CHECK(ct_dma_transfer(&dma, &bad_owner, &unchanged) == CT_STATUS_OWNERSHIP);
    CHECK(unchanged.completed_bytes == 0xdead && memory.reads == 1);

    struct ct_dma_desc bad_range = load;
    bad_range.physical_address = UINT64_MAX - 3;
    bad_range.length = 8;
    CHECK(ct_dma_transfer(&dma, &bad_range, &unchanged) == CT_STATUS_BOUNDS);
    CHECK(unchanged.completed_bytes == 0xdead && memory.reads == 1);

    struct ct_dma_desc stale = load;
    stale.generation = 3;
    CHECK(ct_dma_transfer(&dma, &stale, &unchanged) == CT_STATUS_STALE_GENERATION);
    CHECK(unchanged.completed_bytes == 0xdead && memory.reads == 1);

    uint8_t before_failure[12];
    memcpy(before_failure, storage + load.scratchpad_offset,
           sizeof(before_failure));
    memory.fail_read = true;
    result.completed_bytes = UINT64_MAX;
    CHECK(ct_dma_transfer(&dma, &load, &result) == CT_STATUS_BUSY);
    CHECK(result.completed_bytes == 0);
    CHECK(memcmp(before_failure, storage + load.scratchpad_offset,
                 sizeof(before_failure)) == 0);

    memory.fail_read = false;
    memory.fail_write = true;
    uint8_t before_store[12];
    memcpy(before_store, memory.bytes + store.physical_address,
           sizeof(before_store));
    result.completed_bytes = UINT64_MAX;
    CHECK(ct_dma_transfer(&dma, &store, &result) == CT_STATUS_BUSY);
    CHECK(result.completed_bytes == 0);
    CHECK(memcmp(before_store, memory.bytes + store.physical_address,
                 sizeof(before_store)) == 0);
    return 0;
}
