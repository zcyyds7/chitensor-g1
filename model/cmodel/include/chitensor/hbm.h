// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_HBM_H
#define CHITENSOR_HBM_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { CT_HBM_STACKS = 6, CT_HBM_DIES = 2, CT_HBM_STRIPE = 256 };

/* One contiguous usable prefix per stack. The shortest limits all partitions. */
struct ct_hbm_layout {
    uint64_t usable_bytes[CT_HBM_STACKS];
    uint32_t partitions;
};

struct ct_hbm_span {
    uint64_t stack_offset;
    uint32_t length;
    uint8_t stack;
    uint8_t io_die;
    uint8_t local_stack;
};

/* Validate the full nonempty partition-relative range and return its first
 * contiguous stripe fragment. On failure, leave *out untouched. */
bool ct_hbm_map(const struct ct_hbm_layout *layout, uint32_t partition,
                uint64_t offset, uint64_t length, struct ct_hbm_span *out);

#ifdef __cplusplus
}
#endif
#endif
