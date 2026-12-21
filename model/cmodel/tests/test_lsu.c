// SPDX-License-Identifier: Apache-2.0
#include "chitensor/lsu.h"
#include "chitensor/memory.h"
#include "check.h"

#include <string.h>

static void check_read_only_page(const struct ct_lsu *lsu, uint8_t *physical) {
    const uint64_t read_only_va = UINT64_C(0x12) * CT_MMU_PAGE_BYTES;
    uint8_t *read_only = physical + 0x21u * CT_MMU_PAGE_BYTES;
    uint8_t *writable_tail = physical + 0x23u * CT_MMU_PAGE_BYTES - 2;
    uint8_t read_only_before[CT_MMU_PAGE_BYTES];
    uint8_t writable_before[2];
    memcpy(read_only_before, read_only, sizeof(read_only_before));
    memcpy(writable_before, writable_tail, sizeof(writable_before));

    const uint8_t source[] = {0xe1, 0xe2, 0xe3, 0xe4};
    uint8_t mask[] = {1, 0, 1, 0};
    struct ct_lsu_op op = {
        .virtual_address = read_only_va,
        .length = sizeof(source),
        .request = {.asid = 7, .mode = CT_MMU_MODE_USER,
                    .access = CT_MMU_ACCESS_READ},
        .generation = 9,
    };
    struct ct_lsu_result result = {.completed_bytes = UINT64_MAX};
    CHECK(ct_lsu_store(lsu, &op, source, &result) == CT_STATUS_INVALID_ARGUMENT);
    CHECK(result.completed_bytes == UINT64_MAX);
    CHECK(memcmp(read_only, read_only_before, sizeof(read_only_before)) == 0);

    op.request.access = CT_MMU_ACCESS_WRITE;
    op.virtual_address = read_only_va - sizeof(writable_before);
    op.mask = mask;
    CHECK(ct_lsu_store(lsu, &op, source, &result) == CT_STATUS_PERMISSION);
    CHECK(result.completed_bytes == UINT64_MAX);
    CHECK(memcmp(writable_tail, writable_before, sizeof(writable_before)) == 0);
    CHECK(memcmp(read_only, read_only_before, sizeof(read_only_before)) == 0);

    mask[2] = 0;
    CHECK(ct_lsu_store(lsu, &op, source, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == 1);
    CHECK(writable_tail[0] == source[0]);
    CHECK(writable_tail[1] == writable_before[1]);
    CHECK(memcmp(read_only, read_only_before, sizeof(read_only_before)) == 0);
}

static void check_top_address(const struct ct_lsu *lsu, uint8_t *physical) {
    const uint8_t source[] = {0xc1, 0xc2, 0xc3};
    uint8_t *physical_tail = physical + 0x25u * CT_MMU_PAGE_BYTES - sizeof(source);
    uint8_t loaded[sizeof(source)];
    struct ct_lsu_op op = {
        .virtual_address = UINT64_MAX - (sizeof(source) - 1),
        .length = sizeof(source),
        .request = {.asid = 7, .mode = CT_MMU_MODE_USER,
                    .access = CT_MMU_ACCESS_WRITE},
        .generation = 9,
    };
    struct ct_lsu_result result = {.completed_bytes = UINT64_MAX};
    CHECK(ct_lsu_store(lsu, &op, source, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == sizeof(source));
    CHECK(memcmp(physical_tail, source, sizeof(source)) == 0);

    op.request.access = CT_MMU_ACCESS_READ;
    CHECK(ct_lsu_load(lsu, &op, loaded, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == sizeof(loaded));
    CHECK(memcmp(loaded, source, sizeof(source)) == 0);

    op.virtual_address = UINT64_MAX;
    op.length = 1;
    CHECK(ct_lsu_load(lsu, &op, loaded, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == 1);
    CHECK(loaded[0] == source[sizeof(source) - 1]);

    uint8_t expected[sizeof(loaded)];
    memcpy(expected, loaded, sizeof(expected));
    op.length = 2;
    result.completed_bytes = UINT64_MAX;
    CHECK(ct_lsu_load(lsu, &op, loaded, &result) == CT_STATUS_INVALID_ARGUMENT);
    CHECK(result.completed_bytes == UINT64_MAX);
    CHECK(memcmp(loaded, expected, sizeof(loaded)) == 0);
}

int main(void) {
    uint8_t physical[0x25u * CT_MMU_PAGE_BYTES];
    for (uint64_t i = 0; i < sizeof(physical); ++i) {
        physical[i] = (uint8_t)(i ^ (i >> CT_MMU_PAGE_SHIFT) ^ 0x5a);
    }
    const struct ct_mmu_pte entries[] = {
        {.virtual_page = 0x10, .physical_page = 0x20, .asid = 7,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
        {.virtual_page = 0x11, .physical_page = 0x22, .asid = 7,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
        {.virtual_page = 0x12, .physical_page = 0x21, .asid = 7,
         .permissions = CT_MMU_PERM_READ, .user = 1, .valid = 1},
        {.virtual_page = 0x13, .physical_page = 0x23, .asid = 7,
         .permissions = CT_MMU_PERM_EXECUTE, .user = 1, .valid = 1},
        {.virtual_page = UINT64_MAX >> CT_MMU_PAGE_SHIFT,
         .physical_page = 0x24, .asid = 7,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
    };
    struct ct_mmu mmu;
    CHECK(ct_mmu_init(&mmu, entries, sizeof(entries) / sizeof(entries[0]), 9) ==
          CT_STATUS_OK);
    struct ct_linear_memory memory;
    struct ct_memory_backend backend;
    CHECK(ct_linear_memory_init(&memory, physical, sizeof(physical)) ==
          CT_STATUS_OK);
    CHECK(ct_memory_backend_from_linear(&backend, &memory) == CT_STATUS_OK);
    struct ct_lsu lsu;
    CHECK(ct_lsu_init(&lsu, &mmu, &backend, 9) == CT_STATUS_OK);

    const uint64_t va = UINT64_C(0x11) * CT_MMU_PAGE_BYTES - 6;
    uint8_t loaded[32] = {0};
    uint8_t expected[sizeof(loaded)];
    memcpy(expected, physical + 0x21u * CT_MMU_PAGE_BYTES - 6, 6);
    memcpy(expected + 6, physical + 0x22u * CT_MMU_PAGE_BYTES,
           sizeof(expected) - 6);
    struct ct_lsu_op read = {
        .virtual_address = va,
        .length = sizeof(loaded),
        .request = {.asid = 7, .mode = CT_MMU_MODE_USER,
                    .access = CT_MMU_ACCESS_READ},
        .generation = 9,
    };
    struct ct_lsu_result result = {.completed_bytes = UINT64_MAX};
    CHECK(ct_lsu_load(&lsu, &read, loaded, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == sizeof(loaded));
    CHECK(memcmp(loaded, expected, sizeof(loaded)) == 0);

    uint8_t mask[32];
    for (unsigned i = 0; i < sizeof(mask); ++i) {
        mask[i] = (uint8_t)(i % 3 == 0);
        loaded[i] = 0xa5;
    }
    read.mask = mask;
    CHECK(ct_lsu_load(&lsu, &read, loaded, &result) == CT_STATUS_OK);
    unsigned active = 0;
    for (unsigned i = 0; i < sizeof(mask); ++i) {
        if (mask[i]) {
            ++active;
            CHECK(loaded[i] == expected[i]);
        } else {
            CHECK(loaded[i] == 0xa5);
        }
    }
    CHECK(result.completed_bytes == active);

    uint8_t denied[32];
    uint8_t denied_before[sizeof(denied)];
    memset(denied, 0x3c, sizeof(denied));
    memcpy(denied_before, denied, sizeof(denied_before));
    read.virtual_address = UINT64_C(0x13) * CT_MMU_PAGE_BYTES - 6;
    result.completed_bytes = 0xdead;
    CHECK(ct_lsu_load(&lsu, &read, denied, &result) == CT_STATUS_PERMISSION);
    CHECK(result.completed_bytes == 0xdead);
    CHECK(memcmp(denied, denied_before, sizeof(denied)) == 0);

    read.mask = NULL;
    read.virtual_address = va;
    read.request.access = CT_MMU_ACCESS_WRITE;
    CHECK(ct_lsu_load(&lsu, &read, denied, &result) == CT_STATUS_INVALID_ARGUMENT);
    CHECK(result.completed_bytes == 0xdead);
    CHECK(memcmp(denied, denied_before, sizeof(denied)) == 0);

    read.virtual_address = UINT64_C(0x13) * CT_MMU_PAGE_BYTES;
    read.request.access = CT_MMU_ACCESS_EXECUTE;
    CHECK(ct_lsu_load(&lsu, &read, denied, &result) == CT_STATUS_INVALID_ARGUMENT);
    CHECK(result.completed_bytes == 0xdead);
    CHECK(memcmp(denied, denied_before, sizeof(denied)) == 0);

    const uint8_t disabled[sizeof(denied)] = {0};
    read.mask = disabled;
    read.request.access = (enum ct_mmu_access)-1;
    CHECK(ct_lsu_load(&lsu, &read, denied, &result) == CT_STATUS_INVALID_ARGUMENT);
    CHECK(result.completed_bytes == 0xdead);
    read.request.access = CT_MMU_ACCESS_READ;
    read.request.mode = (enum ct_mmu_mode)-1;
    CHECK(ct_lsu_load(&lsu, &read, denied, &result) == CT_STATUS_INVALID_ARGUMENT);
    CHECK(result.completed_bytes == 0xdead);
    CHECK(memcmp(denied, denied_before, sizeof(denied)) == 0);

    uint8_t store[16];
    for (unsigned i = 0; i < sizeof(store); ++i) {
        store[i] = (uint8_t)(0xe0 + i);
    }
    struct ct_lsu_op write = {
        .virtual_address = (UINT64_C(0x10) << CT_MMU_PAGE_SHIFT) + 100,
        .length = sizeof(store),
        .mask = mask,
        .request = {.asid = 7, .mode = CT_MMU_MODE_USER,
                    .access = CT_MMU_ACCESS_WRITE},
        .generation = 9,
    };
    uint8_t *target = physical + 0x20u * CT_MMU_PAGE_BYTES + 100;
    uint8_t before[sizeof(store)];
    memcpy(before, target, sizeof(before));
    result.completed_bytes = 0;
    CHECK(ct_lsu_store(&lsu, &write, store, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == 6);
    for (unsigned i = 0; i < sizeof(store); ++i) {
        CHECK(target[i] == (mask[i] ? store[i] : before[i]));
    }

    check_read_only_page(&lsu, physical);
    check_top_address(&lsu, physical);
    return 0;
}
