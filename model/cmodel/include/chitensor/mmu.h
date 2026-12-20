// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_MMU_H
#define CHITENSOR_MMU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chitensor/status.h"

enum {
    CT_MMU_PAGE_SHIFT = 12,
    CT_MMU_PAGE_BYTES = UINT64_C(1) << CT_MMU_PAGE_SHIFT
};

enum ct_mmu_permission {
    CT_MMU_PERM_READ = 1u << 0,
    CT_MMU_PERM_WRITE = 1u << 1,
    CT_MMU_PERM_EXECUTE = 1u << 2
};

enum ct_mmu_mode {
    CT_MMU_MODE_USER = 0,
    CT_MMU_MODE_PRIVILEGED = 1
};

enum ct_mmu_access {
    CT_MMU_ACCESS_READ = 0,
    CT_MMU_ACCESS_WRITE = 1,
    CT_MMU_ACCESS_EXECUTE = 2
};

struct ct_mmu_pte {
    uint64_t virtual_page;
    uint64_t physical_page;
    uint32_t asid;
    uint8_t permissions;
    uint8_t user;
    uint8_t valid;
};

struct ct_mmu {
    const struct ct_mmu_pte *entries;
    size_t entry_count;
    uint32_t generation;
    uint32_t translation_epoch;
};

struct ct_mmu_request {
    uint32_t asid;
    enum ct_mmu_mode mode;
    enum ct_mmu_access access;
};

struct ct_mmu_translation {
    uint64_t physical_address;
    uint64_t virtual_page;
    uint64_t physical_page;
    uint32_t asid;
    uint32_t generation;
    uint32_t translation_epoch;
};

enum ct_status ct_mmu_init(struct ct_mmu *mmu,
                           const struct ct_mmu_pte *entries,
                           size_t entry_count, uint32_t generation);

/* Translate one address without changing the page table or output on failure. */
enum ct_status ct_mmu_translate(const struct ct_mmu *mmu, uint64_t virtual_address,
                                const struct ct_mmu_request *request,
                                uint32_t generation,
                                struct ct_mmu_translation *out);

/* Validate an entire range page by page before an LSU issues any access. */
enum ct_status ct_mmu_check_range(const struct ct_mmu *mmu,
                                  uint64_t virtual_address, uint64_t length,
                                  const struct ct_mmu_request *request,
                                  uint32_t generation);

/* Invalidate translations after a page-table update. The flat reference table
 * uses one conservative epoch for all address spaces, so consumers discard
 * translations from other address spaces as well. */
enum ct_status ct_mmu_invalidate(struct ct_mmu *mmu, uint32_t asid);

/* Reset invalidates all translations and requires a new device generation. */
enum ct_status ct_mmu_reset(struct ct_mmu *mmu, uint32_t generation);

#endif
