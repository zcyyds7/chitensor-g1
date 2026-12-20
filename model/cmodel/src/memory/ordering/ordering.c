// SPDX-License-Identifier: Apache-2.0
#include "chitensor/ordering.h"

#include <limits.h>
#include <string.h>

static int valid_order(enum ct_ordering_order order) {
    return order >= CT_ORDER_RELAXED && order <= CT_ORDER_ACQ_REL;
}

static int valid_scope(enum ct_ordering_scope scope) {
    return scope >= CT_SCOPE_WORKGROUP && scope <= CT_SCOPE_SYSTEM;
}

static int has_acquire(enum ct_ordering_order order) {
    return order == CT_ORDER_ACQUIRE || order == CT_ORDER_ACQ_REL;
}

static int has_release(enum ct_ordering_order order) {
    return order == CT_ORDER_RELEASE || order == CT_ORDER_ACQ_REL;
}

static int valid_ordering(const struct ct_ordering *ordering) {
    return ordering && ordering->cells && ordering->capacity != 0 &&
           ordering->generation != 0 && ordering->sequence != 0;
}

static enum ct_status validate_access(const struct ct_ordering *ordering,
                                      const struct ct_ordering_access *access) {
    if (!valid_ordering(ordering) || !access || access->generation == 0 ||
        !valid_order(access->order) || !valid_scope(access->scope)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (access->generation != ordering->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    return CT_STATUS_OK;
}

static struct ct_ordering_cell *find_cell(struct ct_ordering *ordering,
                                          uint64_t address) {
    for (size_t i = 0; i < ordering->capacity; ++i) {
        if (ordering->cells[i].valid &&
            ordering->cells[i].address == address) {
            return &ordering->cells[i];
        }
    }
    return NULL;
}

static const struct ct_ordering_cell *find_const_cell(
    const struct ct_ordering *ordering, uint64_t address) {
    for (size_t i = 0; i < ordering->capacity; ++i) {
        if (ordering->cells[i].valid &&
            ordering->cells[i].address == address) {
            return &ordering->cells[i];
        }
    }
    return NULL;
}

static struct ct_ordering_cell *allocate_cell(struct ct_ordering *ordering,
                                              uint64_t address) {
    for (size_t i = 0; i < ordering->capacity; ++i) {
        if (!ordering->cells[i].valid) {
            struct ct_ordering_cell *cell = &ordering->cells[i];
            memset(cell, 0, sizeof(*cell));
            cell->address = address;
            cell->valid = 1;
            return cell;
        }
    }
    return NULL;
}

static uint32_t next_sequence(struct ct_ordering *ordering) {
    const uint32_t sequence = ordering->sequence;
    ordering->sequence = sequence == UINT32_MAX ? 1 : sequence + 1;
    return sequence;
}

static int scope_covers(enum ct_ordering_scope observer,
                        enum ct_ordering_scope release) {
    return observer >= release;
}

static void observe_cell(const struct ct_ordering_cell *cell,
                         enum ct_ordering_order order,
                         enum ct_ordering_scope scope,
                         struct ct_ordering_observation *out) {
    const int synchronized = has_acquire(order) && cell->release_sequence != 0 &&
                             scope_covers(scope, cell->release_scope);
    struct ct_ordering_observation observation = {
        .value = cell->value,
        .write_sequence = cell->write_sequence,
        .release_sequence = synchronized ? cell->release_sequence : 0,
        .synchronized = (uint8_t)synchronized,
    };
    *out = observation;
}

enum ct_status ct_ordering_init(struct ct_ordering *ordering,
                                struct ct_ordering_cell *cells,
                                size_t capacity, uint32_t generation) {
    if (!ordering || !cells || capacity == 0 ||
        capacity > SIZE_MAX / sizeof(*cells) || generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memset(cells, 0, capacity * sizeof(*cells));
    ordering->cells = cells;
    ordering->capacity = capacity;
    ordering->generation = generation;
    ordering->sequence = 1;
    return CT_STATUS_OK;
}

enum ct_status ct_ordering_store(struct ct_ordering *ordering,
                                 const struct ct_ordering_access *access,
                                 uint64_t value) {
    enum ct_status status = validate_access(ordering, access);
    if (status != CT_STATUS_OK) {
        return status;
    }
    if (has_acquire(access->order)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    struct ct_ordering_cell *cell = find_cell(ordering, access->address);
    if (!cell) {
        cell = allocate_cell(ordering, access->address);
        if (!cell) {
            return CT_STATUS_RESOURCE;
        }
    }
    const uint32_t sequence = next_sequence(ordering);
    cell->value = value;
    cell->write_sequence = sequence;
    cell->release_sequence = has_release(access->order) ? sequence : 0;
    cell->release_scope = access->scope;
    return CT_STATUS_OK;
}

enum ct_status ct_ordering_load(const struct ct_ordering *ordering,
                                const struct ct_ordering_access *access,
                                struct ct_ordering_observation *out) {
    enum ct_status status = validate_access(ordering, access);
    if (status != CT_STATUS_OK || !out) {
        return status == CT_STATUS_OK ? CT_STATUS_INVALID_ARGUMENT : status;
    }
    if (has_release(access->order)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    const struct ct_ordering_cell *cell = find_const_cell(ordering,
                                                          access->address);
    if (!cell) {
        return CT_STATUS_NOT_FOUND;
    }
    observe_cell(cell, access->order, access->scope, out);
    return CT_STATUS_OK;
}

enum ct_status ct_ordering_fetch_add(struct ct_ordering *ordering,
                                     const struct ct_ordering_access *access,
                                     uint64_t delta,
                                     struct ct_ordering_observation *out) {
    enum ct_status status = validate_access(ordering, access);
    if (status != CT_STATUS_OK || !out) {
        return status == CT_STATUS_OK ? CT_STATUS_INVALID_ARGUMENT : status;
    }
    struct ct_ordering_cell *cell = find_cell(ordering, access->address);
    if (!cell) {
        return CT_STATUS_NOT_FOUND;
    }
    struct ct_ordering_observation observation;
    observe_cell(cell, access->order, access->scope, &observation);
    const uint32_t sequence = next_sequence(ordering);
    cell->value += delta;
    cell->write_sequence = sequence;
    cell->release_sequence = has_release(access->order) ? sequence : 0;
    cell->release_scope = access->scope;
    *out = observation;
    return CT_STATUS_OK;
}

enum ct_status ct_ordering_fence(struct ct_ordering *ordering,
                                 enum ct_ordering_order order,
                                 enum ct_ordering_scope scope,
                                 uint32_t generation,
                                 uint32_t *sequence) {
    if (!valid_ordering(ordering) || !valid_order(order) ||
        !valid_scope(scope) || generation == 0 || !sequence) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (generation != ordering->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    *sequence = next_sequence(ordering);
    return CT_STATUS_OK;
}

enum ct_status ct_ordering_reset(struct ct_ordering *ordering,
                                 uint32_t generation) {
    if (!valid_ordering(ordering) || generation == 0 ||
        generation == ordering->generation) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memset(ordering->cells, 0, ordering->capacity * sizeof(*ordering->cells));
    ordering->generation = generation;
    ordering->sequence = 1;
    return CT_STATUS_OK;
}
