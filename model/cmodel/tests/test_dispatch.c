// SPDX-License-Identifier: Apache-2.0
#include "chitensor/dispatch.h"
#include "check.h"

int main(void) {
    const struct ct_dispatch_limits limits = {
        .max_threads_per_workgroup = 256,
        .max_workgroups = 8,
        .max_waves = 16,
        .scratchpad_bytes = 1024,
        .matrix_slots = 8,
    };
    struct ct_dispatch_state state;
    CHECK(ct_dispatch_init(&state, &limits, 7) == CT_STATUS_OK);
    const struct ct_workgroup_desc desc = {
        .grid = {2, 1, 1},
        .block = {8, 1, 1},
        .waves_per_workgroup = 2,
        .scratchpad_bytes = 256,
        .matrix_slots = 1,
        .generation = 7,
    };
    struct ct_dispatch_use use;
    CHECK(ct_dispatch_reserve(&state, &desc, &use) == CT_STATUS_OK);
    CHECK(use.workgroups == 2 && use.waves == 4 &&
          use.scratchpad_bytes == 512 && use.matrix_slots == 2);
    CHECK(state.used.waves == 4);

    struct ct_dispatch_use before = state.used;
    struct ct_workgroup_desc too_large = desc;
    too_large.grid[0] = 8;
    struct ct_dispatch_use saved_use = use;
    CHECK(ct_dispatch_reserve(&state, &too_large, &use) == CT_STATUS_RESOURCE);
    CHECK(use.generation == saved_use.generation &&
          use.workgroups == saved_use.workgroups);
    CHECK(state.used.workgroups == before.workgroups &&
          state.used.waves == before.waves);

    struct ct_workgroup_desc stale = desc;
    stale.generation = 6;
    CHECK(ct_dispatch_reserve(&state, &stale, &use) == CT_STATUS_STALE_GENERATION);
    CHECK(ct_dispatch_release(&state, &use) == CT_STATUS_OK);
    CHECK(state.used.workgroups == 0 && state.used.waves == 0);
    CHECK(ct_dispatch_reset(&state, 8) == CT_STATUS_OK);
    CHECK(use.generation == 7);
    CHECK(ct_dispatch_release(&state, &use) == CT_STATUS_STALE_GENERATION);
    CHECK(ct_dispatch_reset(&state, 8) == CT_STATUS_INVALID_ARGUMENT);
    return 0;
}
