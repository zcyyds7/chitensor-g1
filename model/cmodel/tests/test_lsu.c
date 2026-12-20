// SPDX-License-Identifier: Apache-2.0
#include "chitensor/lsu.h"
#include "chitensor/memory.h"
#include "check.h"

int main(void) {
    uint8_t physical[0x23u * CT_MMU_PAGE_BYTES];
    for (uint64_t i = 0; i < sizeof(physical); ++i) {
        physical[i] = (uint8_t)(i ^ 0x5a);
    }
    const struct ct_mmu_pte entries[] = {
        {.virtual_page = 0x10, .physical_page = 0x20, .asid = 7,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
        {.virtual_page = 0x11, .physical_page = 0x21, .asid = 7,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
        {.virtual_page = 0x12, .physical_page = 0x22, .asid = 7,
         .permissions = CT_MMU_PERM_EXECUTE, .user = 1, .valid = 1},
    };
    struct ct_mmu mmu;
    CHECK(ct_mmu_init(&mmu, entries, 3, 9) == CT_STATUS_OK);
    struct ct_linear_memory memory;
    struct ct_memory_backend backend;
    CHECK(ct_linear_memory_init(&memory, physical, sizeof(physical)) ==
          CT_STATUS_OK);
    CHECK(ct_memory_backend_from_linear(&backend, &memory) == CT_STATUS_OK);
    struct ct_lsu lsu;
    CHECK(ct_lsu_init(&lsu, &mmu, &backend, 9) == CT_STATUS_OK);

    const uint64_t va = (UINT64_C(0x10) << CT_MMU_PAGE_SHIFT) + 4090;
    uint8_t loaded[32] = {0};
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
    for (unsigned i = 0; i < sizeof(loaded); ++i) {
        const uint64_t page = (va + i) >> CT_MMU_PAGE_SHIFT;
        const uint64_t offset = (va + i) & (CT_MMU_PAGE_BYTES - 1);
        const uint64_t physical_address =
            (page == 0x10 ? UINT64_C(0x20) : UINT64_C(0x21)) *
                CT_MMU_PAGE_BYTES + offset;
        CHECK(loaded[i] == physical[physical_address]);
    }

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
            const uint64_t page = (va + i) >> CT_MMU_PAGE_SHIFT;
            const uint64_t offset = (va + i) & (CT_MMU_PAGE_BYTES - 1);
            const uint64_t physical_address =
                (page == 0x10 ? UINT64_C(0x20) : UINT64_C(0x21)) *
                    CT_MMU_PAGE_BYTES + offset;
            CHECK(loaded[i] == physical[physical_address]);
        } else {
            CHECK(loaded[i] == 0xa5);
        }
    }
    CHECK(result.completed_bytes == active);

    uint8_t denied[32];
    for (unsigned i = 0; i < sizeof(denied); ++i) {
        denied[i] = 0x3c;
    }
    read.mask = NULL;
    read.virtual_address = (UINT64_C(0x10) << CT_MMU_PAGE_SHIFT) + 4090;
    read.length = 32 + 4096;
    result.completed_bytes = 0xdead;
    CHECK(ct_lsu_load(&lsu, &read, denied, &result) == CT_STATUS_PERMISSION);
    CHECK(result.completed_bytes == 0xdead);
    for (unsigned i = 0; i < sizeof(denied); ++i) {
        CHECK(denied[i] == 0x3c);
    }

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
    result.completed_bytes = 0;
    CHECK(ct_lsu_store(&lsu, &write, store, &result) == CT_STATUS_OK);
    CHECK(result.completed_bytes == 6);
    for (unsigned i = 0; i < sizeof(store); ++i) {
        const uint8_t expected = mask[i] ? store[i] :
            physical[UINT64_C(0x20) * CT_MMU_PAGE_BYTES + 100 + i];
        CHECK(physical[UINT64_C(0x20) * CT_MMU_PAGE_BYTES + 100 + i] == expected);
    }
    return 0;
}
