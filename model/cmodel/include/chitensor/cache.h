// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_CACHE_H
#define CHITENSOR_CACHE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "chitensor/status.h"

enum ct_cache_client {
    CT_CACHE_CLIENT_INSTRUCTION = 0,
    CT_CACHE_CLIENT_SCALAR = 1,
    CT_CACHE_CLIENT_VECTOR = 2
};

enum ct_cache_probe {
    CT_CACHE_MISS = 0,
    CT_CACHE_HIT = 1
};

struct ct_cache_lease {
    uint32_t generation;
    uint32_t epoch;
};

struct ct_cache_line {
    uint64_t physical_line;
    uint32_t lease_epoch;
    uint8_t client_mask;
    uint8_t valid;
};

struct ct_cache {
    struct ct_cache_line *lines;
    size_t capacity;
    uint32_t domain;
    uint32_t generation;
    uint32_t lease_epoch;
};

/* One cache object represents one isolation domain. L1I, L1S and L1V are
 * client classes in the same line table. L2 is a separate object. */
enum ct_status ct_cache_init(struct ct_cache *cache,
                             struct ct_cache_line *lines, size_t capacity,
                             uint32_t domain, uint32_t generation);

enum ct_status ct_cache_acquire_lease(const struct ct_cache *cache,
                                      struct ct_cache_lease *out);

enum ct_status ct_cache_probe(const struct ct_cache *cache,
                              enum ct_cache_client client,
                              uint64_t physical_line,
                              const struct ct_cache_lease *lease,
                              enum ct_cache_probe *out);

enum ct_status ct_cache_fill_clean(struct ct_cache *cache,
                                   enum ct_cache_client client,
                                   uint64_t physical_line,
                                   const struct ct_cache_lease *lease);

/* Revocation invalidates all client replicas and advances the lease epoch. */
enum ct_status ct_cache_revoke(struct ct_cache *cache);

/* Reset invalidates lines and starts a new device generation. */
enum ct_status ct_cache_reset(struct ct_cache *cache, uint32_t generation);

#endif
