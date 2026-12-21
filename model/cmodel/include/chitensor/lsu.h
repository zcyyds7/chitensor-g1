// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_LSU_H
#define CHITENSOR_LSU_H

#include <stdint.h>

#include "chitensor/memory.h"
#include "chitensor/mmu.h"
#include "chitensor/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One byte in mask enables the corresponding byte. A null mask enables all
 * bytes. Disabled bytes neither translate, fault, read, nor write. */
struct ct_lsu_op {
    uint64_t virtual_address;
    uint64_t length;
    const uint8_t *mask;
    struct ct_mmu_request request;
    uint32_t generation;
};

struct ct_lsu_result {
    uint64_t completed_bytes;
};

struct ct_lsu {
    const struct ct_mmu *mmu;
    struct ct_memory_backend backend;
    uint32_t generation;
};

/* The MMU and backend remain caller-owned. Re-initialize after an MMU reset or
 * page-table update that changes the device generation. */
enum ct_status ct_lsu_init(struct ct_lsu *lsu, const struct ct_mmu *mmu,
                           const struct ct_memory_backend *backend,
                           uint32_t generation);

/* Load requires CT_MMU_ACCESS_READ and store requires CT_MMU_ACCESS_WRITE.
 * A nonempty range may end at UINT64_MAX. The request must be valid even
 * when every byte is disabled. All active bytes are translated and checked
 * before the first backend callback. A validation or preflight failure leaves
 * memory, the destination and the result unchanged. Backend failure may
 * report bytes committed by earlier successful fragments. */
enum ct_status ct_lsu_load(const struct ct_lsu *lsu, const struct ct_lsu_op *op,
                           void *destination, struct ct_lsu_result *result);
enum ct_status ct_lsu_store(const struct ct_lsu *lsu, const struct ct_lsu_op *op,
                            const void *source, struct ct_lsu_result *result);

#ifdef __cplusplus
}
#endif
#endif
