// SPDX-License-Identifier: Apache-2.0
#include "chitensor/cache.h"

#include <string.h>

static bool valid_client(enum ct_cache_client client) {
    return client >= CT_CACHE_CLIENT_INSTRUCTION &&
           client <= CT_CACHE_CLIENT_VECTOR;
}

static uint8_t client_bit(enum ct_cache_client client) {
    return (uint8_t)(1u << (unsigned)client);
}

static bool valid_cache(const struct ct_cache *cache) {
    return cache && cache->lines && cache->capacity != 0 &&
           cache->generation != 0 && cache->lease_epoch != 0;
}

enum ct_status ct_cache_init(struct ct_cache *cache,
                             struct ct_cache_line *lines, size_t capacity,
                             uint32_t domain, uint32_t generation) {
    if (!cache || !lines || capacity == 0 ||
        capacity > SIZE_MAX / sizeof(*lines) || generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memset(lines, 0, capacity * sizeof(*lines));
    cache->lines = lines;
    cache->capacity = capacity;
    cache->domain = domain;
    cache->generation = generation;
    cache->lease_epoch = 1;
    return CT_STATUS_OK;
}

enum ct_status ct_cache_acquire_lease(const struct ct_cache *cache,
                                      struct ct_cache_lease *out) {
    if (!valid_cache(cache) || !out) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    out->generation = cache->generation;
    out->epoch = cache->lease_epoch;
    return CT_STATUS_OK;
}

enum ct_status ct_cache_probe(const struct ct_cache *cache,
                              enum ct_cache_client client,
                              uint64_t physical_line,
                              const struct ct_cache_lease *lease,
                              enum ct_cache_probe *out) {
    if (!valid_cache(cache) || !valid_client(client) || !out ||
        !lease) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (lease->generation != cache->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    if (lease->epoch != cache->lease_epoch) {
        return CT_STATUS_STALE_LEASE;
    }
    const uint8_t bit = client_bit(client);
    for (size_t i = 0; i < cache->capacity; ++i) {
        const struct ct_cache_line *line = &cache->lines[i];
        if (line->valid && line->lease_epoch == cache->lease_epoch &&
            line->physical_line == physical_line &&
            (line->client_mask & bit) != 0) {
            *out = CT_CACHE_HIT;
            return CT_STATUS_OK;
        }
    }
    *out = CT_CACHE_MISS;
    return CT_STATUS_OK;
}

enum ct_status ct_cache_fill_clean(struct ct_cache *cache,
                                   enum ct_cache_client client,
                                   uint64_t physical_line,
                                   const struct ct_cache_lease *lease) {
    if (!valid_cache(cache) || !valid_client(client) || !lease) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    if (lease->generation != cache->generation) {
        return CT_STATUS_STALE_GENERATION;
    }
    if (lease->epoch != cache->lease_epoch) {
        return CT_STATUS_STALE_LEASE;
    }

    const uint8_t bit = client_bit(client);
    struct ct_cache_line *free_line = NULL;
    for (size_t i = 0; i < cache->capacity; ++i) {
        struct ct_cache_line *line = &cache->lines[i];
        if (line->valid && line->lease_epoch == cache->lease_epoch &&
            line->physical_line == physical_line) {
            line->client_mask = (uint8_t)(line->client_mask | bit);
            return CT_STATUS_OK;
        }
        if (!line->valid && !free_line) {
            free_line = line;
        }
    }
    if (!free_line) {
        return CT_STATUS_RESOURCE;
    }
    free_line->physical_line = physical_line;
    free_line->lease_epoch = cache->lease_epoch;
    free_line->client_mask = bit;
    free_line->valid = 1;
    return CT_STATUS_OK;
}

enum ct_status ct_cache_revoke(struct ct_cache *cache) {
    if (!valid_cache(cache)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    for (size_t i = 0; i < cache->capacity; ++i) {
        cache->lines[i].valid = 0;
        cache->lines[i].client_mask = 0;
    }
    cache->lease_epoch = cache->lease_epoch == UINT32_MAX
                             ? 1
                             : cache->lease_epoch + 1;
    return CT_STATUS_OK;
}

enum ct_status ct_cache_reset(struct ct_cache *cache, uint32_t generation) {
    if (!valid_cache(cache) || generation == 0 ||
        generation == cache->generation) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memset(cache->lines, 0, cache->capacity * sizeof(*cache->lines));
    cache->generation = generation;
    cache->lease_epoch = 1;
    return CT_STATUS_OK;
}
