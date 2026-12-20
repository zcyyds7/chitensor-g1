// SPDX-License-Identifier: Apache-2.0
#include "chitensor/dispatch.h"

#include <stdbool.h>
#include <limits.h>
#include <string.h>

static bool multiply_u32(uint64_t a, uint64_t b, uint32_t *out) {
    uint64_t value = a * b;
    if (value > UINT32_MAX) {
        return false;
    }
    *out = (uint32_t)value;
    return true;
}

static bool grid_product(const uint32_t dimensions[3], uint32_t *out) {
    if (!dimensions || dimensions[0] == 0 || dimensions[1] == 0 ||
        dimensions[2] == 0) {
        return false;
    }
    uint32_t product = 0;
    if (!multiply_u32(dimensions[0], dimensions[1], &product)) {
        return false;
    }
    return multiply_u32(product, dimensions[2], out);
}

static bool resource_fits(uint32_t used, uint32_t requested, uint32_t limit) {
    return requested <= limit && used <= limit - requested;
}

enum ct_status ct_dispatch_init(struct ct_dispatch_state *state,
                                const struct ct_dispatch_limits *limits,
                                uint32_t generation) {
    if (!state || !limits || generation == 0 ||
        limits->max_threads_per_workgroup == 0 || limits->max_workgroups == 0 ||
        limits->max_waves == 0 || limits->scratchpad_bytes == 0 ||
        limits->matrix_slots == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memset(state, 0, sizeof(*state));
    state->limits = *limits;
    state->used.generation = generation;
    return CT_STATUS_OK;
}

enum ct_status ct_dispatch_reserve(struct ct_dispatch_state *state,
                                   const struct ct_workgroup_desc *desc,
                                   struct ct_dispatch_use *out) {
    if (!state || !desc || !out || state->used.generation == 0 ||
        desc->generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (desc->generation != state->used.generation) {
        return CT_STATUS_STALE_GENERATION;
    }

    uint32_t workgroups = 0;
    uint32_t block_threads = 0;
    if (!grid_product(desc->grid, &workgroups) ||
        !grid_product(desc->block, &block_threads)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (block_threads > state->limits.max_threads_per_workgroup) {
        return CT_STATUS_RESOURCE;
    }
    if (desc->waves_per_workgroup == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }

    struct ct_dispatch_use request = {
        .generation = desc->generation,
        .workgroups = workgroups,
    };
    if (!multiply_u32(workgroups, desc->waves_per_workgroup, &request.waves) ||
        !multiply_u32(workgroups, desc->scratchpad_bytes,
                      &request.scratchpad_bytes) ||
        !multiply_u32(workgroups, desc->matrix_slots, &request.matrix_slots)) {
        return CT_STATUS_RESOURCE;
    }
    if (!resource_fits(state->used.workgroups, request.workgroups,
                       state->limits.max_workgroups) ||
        !resource_fits(state->used.waves, request.waves,
                       state->limits.max_waves) ||
        !resource_fits(state->used.scratchpad_bytes, request.scratchpad_bytes,
                       state->limits.scratchpad_bytes) ||
        !resource_fits(state->used.matrix_slots, request.matrix_slots,
                       state->limits.matrix_slots)) {
        return CT_STATUS_RESOURCE;
    }

    struct ct_dispatch_use next = state->used;
    next.workgroups += request.workgroups;
    next.waves += request.waves;
    next.scratchpad_bytes += request.scratchpad_bytes;
    next.matrix_slots += request.matrix_slots;
    state->used = next;
    *out = request;
    return CT_STATUS_OK;
}

enum ct_status ct_dispatch_release(struct ct_dispatch_state *state,
                                   const struct ct_dispatch_use *use) {
    if (!state || !use || state->used.generation == 0 ||
        use->generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (use->generation != state->used.generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    if (use->workgroups > state->used.workgroups ||
        use->waves > state->used.waves ||
        use->scratchpad_bytes > state->used.scratchpad_bytes ||
        use->matrix_slots > state->used.matrix_slots) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    state->used.workgroups -= use->workgroups;
    state->used.waves -= use->waves;
    state->used.scratchpad_bytes -= use->scratchpad_bytes;
    state->used.matrix_slots -= use->matrix_slots;
    return CT_STATUS_OK;
}

enum ct_status ct_dispatch_reset(struct ct_dispatch_state *state,
                                 uint32_t generation) {
    if (!state || generation == 0 || generation == state->used.generation) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    state->used.generation = generation;
    state->used.workgroups = 0;
    state->used.waves = 0;
    state->used.scratchpad_bytes = 0;
    state->used.matrix_slots = 0;
    return CT_STATUS_OK;
}
