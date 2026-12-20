// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_DISPATCH_H
#define CHITENSOR_DISPATCH_H

#include <stdint.h>

#include "chitensor/status.h"

struct ct_dispatch_limits {
    uint32_t max_threads_per_workgroup;
    uint32_t max_workgroups;
    uint32_t max_waves;
    uint32_t scratchpad_bytes;
    uint32_t matrix_slots;
};

struct ct_workgroup_desc {
    uint32_t grid[3];
    uint32_t block[3];
    uint32_t waves_per_workgroup;
    uint32_t scratchpad_bytes;
    uint32_t matrix_slots;
    uint32_t generation;
};

struct ct_dispatch_use {
    uint32_t generation;
    uint32_t workgroups;
    uint32_t waves;
    uint32_t scratchpad_bytes;
    uint32_t matrix_slots;
};

struct ct_dispatch_state {
    struct ct_dispatch_limits limits;
    struct ct_dispatch_use used;
};

enum ct_status ct_dispatch_init(struct ct_dispatch_state *state,
                                const struct ct_dispatch_limits *limits,
                                uint32_t generation);

/* Reserve all resources for one descriptor or leave state and output intact. */
enum ct_status ct_dispatch_reserve(struct ct_dispatch_state *state,
                                   const struct ct_workgroup_desc *desc,
                                   struct ct_dispatch_use *out);

/* Release resource amounts from a previously successful reservation. The
 * caller owns reservation identity; the model still rejects underflow. */
enum ct_status ct_dispatch_release(struct ct_dispatch_state *state,
                                   const struct ct_dispatch_use *use);

/* Reset clears active reservations and changes the accepted generation. */
enum ct_status ct_dispatch_reset(struct ct_dispatch_state *state,
                                 uint32_t generation);

#endif
