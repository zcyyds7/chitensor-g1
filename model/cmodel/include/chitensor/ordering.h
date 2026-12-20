// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_ORDERING_H
#define CHITENSOR_ORDERING_H

#include <stddef.h>
#include <stdint.h>

#include "chitensor/status.h"

#ifdef __cplusplus
extern "C" {
#endif

enum ct_ordering_order {
    CT_ORDER_RELAXED = 0,
    CT_ORDER_ACQUIRE = 1,
    CT_ORDER_RELEASE = 2,
    CT_ORDER_ACQ_REL = 3
};

enum ct_ordering_scope {
    CT_SCOPE_WORKGROUP = 0,
    CT_SCOPE_DEVICE = 1,
    CT_SCOPE_SYSTEM = 2
};

struct ct_ordering_access {
    uint64_t address;
    enum ct_ordering_order order;
    enum ct_ordering_scope scope;
    uint32_t generation;
};

struct ct_ordering_observation {
    uint64_t value;
    uint32_t write_sequence;
    uint32_t release_sequence;
    uint8_t synchronized;
};

struct ct_ordering_cell {
    uint64_t address;
    uint64_t value;
    uint32_t write_sequence;
    uint32_t release_sequence;
    enum ct_ordering_scope release_scope;
    uint8_t valid;
};

struct ct_ordering {
    struct ct_ordering_cell *cells;
    size_t capacity;
    uint32_t generation;
    uint32_t sequence;
};

/* The cell table is caller-owned. The model tracks visibility metadata and
 * scalar values, but it never allocates or copies a backing memory region. */
enum ct_status ct_ordering_init(struct ct_ordering *ordering,
                                struct ct_ordering_cell *cells,
                                size_t capacity, uint32_t generation);

enum ct_status ct_ordering_store(struct ct_ordering *ordering,
                                 const struct ct_ordering_access *access,
                                 uint64_t value);

enum ct_status ct_ordering_load(const struct ct_ordering *ordering,
                                const struct ct_ordering_access *access,
                                struct ct_ordering_observation *out);

/* Returns the value observed before the atomic addition. The result records
 * whether an acquire part synchronized with a compatible release. */
enum ct_status ct_ordering_fetch_add(struct ct_ordering *ordering,
                                     const struct ct_ordering_access *access,
                                     uint64_t delta,
                                     struct ct_ordering_observation *out);

enum ct_status ct_ordering_fence(struct ct_ordering *ordering,
                                 enum ct_ordering_order order,
                                 enum ct_ordering_scope scope,
                                 uint32_t generation,
                                 uint32_t *sequence);

/* Reset clears all cells and invalidates accesses from the old generation. */
enum ct_status ct_ordering_reset(struct ct_ordering *ordering,
                                 uint32_t generation);

#ifdef __cplusplus
}
#endif
#endif
