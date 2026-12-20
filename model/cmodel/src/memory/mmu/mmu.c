// SPDX-License-Identifier: Apache-2.0
#include "chitensor/mmu.h"

#include <limits.h>

static bool valid_request(const struct ct_mmu_request *request) {
    return request && request->mode <= CT_MMU_MODE_PRIVILEGED &&
           request->access <= CT_MMU_ACCESS_EXECUTE;
}

static uint8_t required_permission(enum ct_mmu_access access) {
    switch (access) {
    case CT_MMU_ACCESS_READ:
        return CT_MMU_PERM_READ;
    case CT_MMU_ACCESS_WRITE:
        return CT_MMU_PERM_WRITE;
    case CT_MMU_ACCESS_EXECUTE:
        return CT_MMU_PERM_EXECUTE;
    }
    return 0;
}

static bool valid_table(const struct ct_mmu *mmu) {
    return mmu && mmu->entries && mmu->entry_count != 0 &&
           mmu->generation != 0 && mmu->translation_epoch != 0;
}

static enum ct_status find_pte(const struct ct_mmu *mmu, uint64_t virtual_page,
                               const struct ct_mmu_request *request,
                               const struct ct_mmu_pte **out) {
    const struct ct_mmu_pte *match = NULL;
    for (size_t i = 0; i < mmu->entry_count; ++i) {
        const struct ct_mmu_pte *pte = &mmu->entries[i];
        if (pte->valid && pte->virtual_page == virtual_page &&
            pte->asid == request->asid) {
            if (match) {
                return CT_STATUS_INVALID_ARGUMENT;
            }
            match = pte;
        }
    }
    if (!match) {
        return CT_STATUS_NOT_FOUND;
    }
    if ((match->permissions & required_permission(request->access)) == 0 ||
        (request->mode == CT_MMU_MODE_USER && !match->user)) {
        return CT_STATUS_PERMISSION;
    }
    *out = match;
    return CT_STATUS_OK;
}

enum ct_status ct_mmu_init(struct ct_mmu *mmu,
                           const struct ct_mmu_pte *entries,
                           size_t entry_count, uint32_t generation) {
    if (!mmu || !entries || entry_count == 0 ||
        entry_count > SIZE_MAX / sizeof(*entries) || generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    for (size_t i = 0; i < entry_count; ++i) {
        const struct ct_mmu_pte *pte = &entries[i];
        if (pte->permissions & (uint8_t)~(CT_MMU_PERM_READ |
                                          CT_MMU_PERM_WRITE |
                                          CT_MMU_PERM_EXECUTE)) {
            return CT_STATUS_INVALID_ARGUMENT;
        }
        if (!pte->valid) {
            continue;
        }
        for (size_t j = 0; j < i; ++j) {
            const struct ct_mmu_pte *prior = &entries[j];
            if (prior->valid && prior->virtual_page == pte->virtual_page &&
                prior->asid == pte->asid) {
                return CT_STATUS_INVALID_ARGUMENT;
            }
        }
    }
    mmu->entries = entries;
    mmu->entry_count = entry_count;
    mmu->generation = generation;
    mmu->translation_epoch = 1;
    return CT_STATUS_OK;
}

enum ct_status ct_mmu_translate(const struct ct_mmu *mmu, uint64_t virtual_address,
                                const struct ct_mmu_request *request,
                                uint32_t generation,
                                struct ct_mmu_translation *out) {
    if (!valid_table(mmu) || !valid_request(request) || !out ||
        generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (generation != mmu->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    const uint64_t virtual_page = virtual_address >> CT_MMU_PAGE_SHIFT;
    const uint64_t page_offset = virtual_address & (CT_MMU_PAGE_BYTES - 1);
    const struct ct_mmu_pte *pte = NULL;
    enum ct_status status = find_pte(mmu, virtual_page, request, &pte);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (pte->physical_page > (UINT64_MAX - page_offset) / CT_MMU_PAGE_BYTES) {
        return CT_STATUS_BOUNDS;
    }
    struct ct_mmu_translation translation = {
        .physical_address = pte->physical_page * CT_MMU_PAGE_BYTES + page_offset,
        .virtual_page = virtual_page,
        .physical_page = pte->physical_page,
        .asid = request->asid,
        .generation = mmu->generation,
        .translation_epoch = mmu->translation_epoch,
    };
    *out = translation;
    return CT_STATUS_OK;
}

enum ct_status ct_mmu_check_range(const struct ct_mmu *mmu,
                                  uint64_t virtual_address, uint64_t length,
                                  const struct ct_mmu_request *request,
                                  uint32_t generation) {
    if (!valid_table(mmu) || !valid_request(request) || generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (generation != mmu->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    if (length == 0 || length > UINT64_MAX - virtual_address) {
        return CT_STATUS_BOUNDS;
    }
    uint64_t current = virtual_address;
    const uint64_t end = virtual_address + length - 1;
    while (true) {
        struct ct_mmu_translation ignored;
        enum ct_status status = ct_mmu_translate(mmu, current, request,
                                                 generation, &ignored);
        if (status != CT_STATUS_OK) {
            return status;
        }
        const uint64_t next_page = (current >> CT_MMU_PAGE_SHIFT) + 1;
        if (next_page > (end >> CT_MMU_PAGE_SHIFT)) {
            return CT_STATUS_OK;
        }
        if (next_page > UINT64_MAX >> CT_MMU_PAGE_SHIFT) {
            return CT_STATUS_BOUNDS;
        }
        current = next_page << CT_MMU_PAGE_SHIFT;
    }
}

enum ct_status ct_mmu_invalidate(struct ct_mmu *mmu, uint32_t asid) {
    if (!valid_table(mmu)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    (void)asid;
    mmu->translation_epoch = mmu->translation_epoch == UINT32_MAX
                                 ? 1
                                 : mmu->translation_epoch + 1;
    return CT_STATUS_OK;
}

enum ct_status ct_mmu_reset(struct ct_mmu *mmu, uint32_t generation) {
    if (!valid_table(mmu) || generation == 0 ||
        generation == mmu->generation) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    mmu->generation = generation;
    mmu->translation_epoch = 1;
    return CT_STATUS_OK;
}
