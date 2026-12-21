// SPDX-License-Identifier: Apache-2.0
#include "chitensor/lsu.h"

#include <limits.h>
#include <stddef.h>
#include <stdbool.h>

static bool valid_lsu(const struct ct_lsu *lsu) {
    return lsu && lsu->mmu && lsu->backend.read && lsu->backend.write &&
           lsu->generation != 0 && lsu->mmu->generation == lsu->generation;
}

static enum ct_status validate_op(const struct ct_lsu *lsu,
                                  const struct ct_lsu_op *op,
                                  const void *buffer,
                                  const struct ct_lsu_result *result,
                                  enum ct_mmu_access access) {
    if (!valid_lsu(lsu) || !op || !result || op->generation == 0 ||
        op->generation != lsu->generation || op->length == 0 ||
        op->length - 1 > UINT64_MAX - op->virtual_address ||
        op->length > SIZE_MAX || !buffer || op->request.access != access ||
        (op->request.mode != CT_MMU_MODE_USER &&
         op->request.mode != CT_MMU_MODE_PRIVILEGED)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    return CT_STATUS_OK;
}

/* Find a contiguous active run that stays inside the current page. */
static uint64_t next_run(const struct ct_lsu_op *op, uint64_t cursor,
                         uint64_t page_remaining) {
    uint64_t available = page_remaining;
    if (!op->mask) {
        return available;
    }
    if (op->mask[cursor] == 0) {
        return 0;
    }
    uint64_t run = 0;
    while (run < available && op->mask[cursor + run] != 0) {
        ++run;
    }
    return run;
}

static enum ct_status translate_run(const struct ct_lsu *lsu,
                                    const struct ct_lsu_op *op,
                                    uint64_t virtual_address,
                                    uint64_t length,
                                    uint64_t *physical_address) {
    struct ct_mmu_translation translation;
    enum ct_status status = ct_mmu_translate(lsu->mmu, virtual_address,
                                             &op->request, lsu->generation,
                                             &translation);
    if (status != CT_STATUS_OK) {
        return status;
    }
    const uint64_t page_limit = CT_MMU_PAGE_BYTES -
                                (virtual_address & (CT_MMU_PAGE_BYTES - 1));
    if (length == 0 || length > page_limit) {
        return CT_STATUS_BOUNDS;
    }
    *physical_address = translation.physical_address;
    return CT_STATUS_OK;
}

static enum ct_status preflight(const struct ct_lsu *lsu,
                                const struct ct_lsu_op *op) {
    uint64_t cursor = 0;
    while (cursor < op->length) {
        const uint64_t virtual_address = op->virtual_address + cursor;
        const uint64_t page_remaining = CT_MMU_PAGE_BYTES -
            (virtual_address & (CT_MMU_PAGE_BYTES - 1));
        const uint64_t remaining = op->length - cursor;
        const uint64_t page_bytes = page_remaining < remaining ? page_remaining
                                                                : remaining;
        uint64_t consumed = 0;
        while (consumed < page_bytes) {
            const uint64_t run = next_run(op, cursor + consumed,
                                          page_bytes - consumed);
            if (run == 0) {
                ++consumed;
                continue;
            }
            uint64_t ignored;
            enum ct_status status = translate_run(lsu, op,
                                                  virtual_address + consumed,
                                                  run, &ignored);
            if (status != CT_STATUS_OK) {
                return status;
            }
            consumed += run;
        }
        cursor += page_bytes;
    }
    return CT_STATUS_OK;
}

static enum ct_status transfer(const struct ct_lsu *lsu,
                               const struct ct_lsu_op *op, void *destination,
                               const void *source, struct ct_lsu_result *result,
                               bool load) {
    enum ct_status status = preflight(lsu, op);
    if (status != CT_STATUS_OK) {
        return status;
    }

    uint64_t cursor = 0;
    uint64_t completed = 0;
    while (cursor < op->length) {
        const uint64_t virtual_address = op->virtual_address + cursor;
        const uint64_t page_remaining = CT_MMU_PAGE_BYTES -
            (virtual_address & (CT_MMU_PAGE_BYTES - 1));
        const uint64_t remaining = op->length - cursor;
        const uint64_t page_bytes = page_remaining < remaining ? page_remaining
                                                                : remaining;
        uint64_t consumed = 0;
        while (consumed < page_bytes) {
            const uint64_t run = next_run(op, cursor + consumed,
                                          page_bytes - consumed);
            if (run == 0) {
                ++consumed;
                continue;
            }
            uint64_t physical_address;
            status = translate_run(lsu, op, virtual_address + consumed, run,
                                   &physical_address);
            if (status != CT_STATUS_OK) {
                return status;
            }
            if (load) {
                status = lsu->backend.read(
                    lsu->backend.context, physical_address,
                    (uint8_t *)destination + cursor + consumed, run);
            } else {
                status = lsu->backend.write(
                    lsu->backend.context, physical_address,
                    (const uint8_t *)source + cursor + consumed, NULL, run);
            }
            if (status != CT_STATUS_OK) {
                result->completed_bytes = completed;
                return status;
            }
            completed += run;
            consumed += run;
        }
        cursor += page_bytes;
    }
    result->completed_bytes = completed;
    return CT_STATUS_OK;
}

enum ct_status ct_lsu_init(struct ct_lsu *lsu, const struct ct_mmu *mmu,
                           const struct ct_memory_backend *backend,
                           uint32_t generation) {
    if (!lsu || !mmu || !backend || !backend->read || !backend->write ||
        generation == 0 || mmu->generation != generation) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    lsu->mmu = mmu;
    lsu->backend = *backend;
    lsu->generation = generation;
    return CT_STATUS_OK;
}

enum ct_status ct_lsu_load(const struct ct_lsu *lsu, const struct ct_lsu_op *op,
                           void *destination, struct ct_lsu_result *result) {
    enum ct_status status = validate_op(lsu, op, destination, result,
                                        CT_MMU_ACCESS_READ);
    if (status != CT_STATUS_OK) {
        return status;
    }
    return transfer(lsu, op, destination, NULL, result, true);
}

enum ct_status ct_lsu_store(const struct ct_lsu *lsu, const struct ct_lsu_op *op,
                            const void *source, struct ct_lsu_result *result) {
    enum ct_status status = validate_op(lsu, op, source, result,
                                        CT_MMU_ACCESS_WRITE);
    if (status != CT_STATUS_OK) {
        return status;
    }
    return transfer(lsu, op, NULL, source, result, false);
}
