// SPDX-License-Identifier: Apache-2.0
#include "chitensor/hbm.h"
#include "check.h"

int main(void) {
    struct ct_hbm_layout layout = {.partitions = 8};
    for (unsigned s = 0; s < CT_HBM_STACKS; ++s) {
        layout.usable_bytes[s] = UINT64_C(36000000000);
    }
    layout.usable_bytes[4] -= 513;
    const uint64_t rows = layout.usable_bytes[4] / 256 / 8;
    const uint64_t capacity = rows * 1536;
    struct ct_hbm_span span = {0};
    CHECK(ct_hbm_map(&layout, 0, 250, 100, &span));
    CHECK(span.stack == 0 && span.stack_offset == 250 && span.length == 6);
    CHECK(ct_hbm_map(&layout, 0, 256, 94, &span));
    CHECK(span.stack == 1 && span.stack_offset == 0 && span.length == 94);
    for (unsigned p = 0; p < 8; ++p) {
        CHECK(ct_hbm_map(&layout, p, capacity - 1, 1, &span));
        CHECK(span.stack_offset == (p + 1) * rows * 256 - 1);
        CHECK(!ct_hbm_map(&layout, p, capacity - 1, 2, &span));
        CHECK(!ct_hbm_map(&layout, p, 1, UINT64_MAX, &span));
        CHECK(!ct_hbm_map(&layout, p, UINT64_MAX, 2, &span));
        CHECK(!ct_hbm_map(&layout, p, 0, 0, &span));
        CHECK(span.stack_offset == (p + 1) * rows * 256 - 1);
    }
    CHECK(!ct_hbm_map(&layout, 8, 0, 1, &span));
    layout.partitions = 0;
    CHECK(!ct_hbm_map(&layout, 0, 0, 1, &span));
    layout.partitions = 1;
    for (unsigned row = 0; row < 65536; ++row) {
        unsigned mask = 0;
        for (unsigned i = 0; i < 6; ++i) {
            CHECK(ct_hbm_map(&layout, 0, row * 1536 + i * 256, 256, &span));
            CHECK(span.stack < 6 && span.io_die < 2 && span.local_stack < 3);
            CHECK(span.stack == 2 * span.local_stack + span.io_die);
            CHECK(span.stack_offset == row * 256 && span.length == 256);
            mask |= 1u << span.stack;
        }
        CHECK(mask == 63);
    }
    // Row 32768 exercises all five rotation terms.
    CHECK(ct_hbm_map(&layout, 0, 32768 * 1536, 1, &span));
    CHECK(span.stack == (32768 + 4096 + 256 + 16 + 1) % 6);
    return 0;
}
