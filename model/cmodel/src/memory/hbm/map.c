// SPDX-License-Identifier: Apache-2.0
#include "chitensor/hbm.h"

bool ct_hbm_map(const struct ct_hbm_layout *layout, uint32_t partition,
                uint64_t offset, uint64_t length, struct ct_hbm_span *out) {
    if (!layout || !out || !length || partition >= layout->partitions ||
        (layout->partitions != 1 && layout->partitions != 8)) {
        return false;
    }
    uint64_t usable = layout->usable_bytes[0];
    for (unsigned i = 1; i < CT_HBM_STACKS; ++i) {
        if (layout->usable_bytes[i] < usable) {
            usable = layout->usable_bytes[i];
        }
    }
    const uint64_t rows = usable / CT_HBM_STRIPE / layout->partitions;
    const uint64_t row_bytes = CT_HBM_STACKS * CT_HBM_STRIPE;
    if (rows > UINT64_MAX / row_bytes) {
        return false;
    }
    const uint64_t capacity = rows * row_bytes;
    if (offset >= capacity || length > capacity - offset) {
        return false;
    }

    const uint64_t row = offset / row_bytes;
    const unsigned column = (offset / CT_HBM_STRIPE) % CT_HBM_STACKS;
    const unsigned byte = offset % CT_HBM_STRIPE;
    const uint64_t rotation = row + (row >> 3) + (row >> 7) + (row >> 11) + (row >> 15);
    const unsigned stack = (column + rotation) % CT_HBM_STACKS;
    const unsigned available = CT_HBM_STRIPE - byte;
    out->stack_offset = (partition * rows + row) * CT_HBM_STRIPE + byte;
    out->length = length < available ? (uint32_t)length : available;
    out->stack = (uint8_t)stack;
    out->io_die = stack % CT_HBM_DIES;
    out->local_stack = stack / CT_HBM_DIES;
    return true;
}
