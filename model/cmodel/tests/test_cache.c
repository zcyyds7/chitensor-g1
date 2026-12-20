// SPDX-License-Identifier: Apache-2.0
#include "chitensor/cache.h"
#include "check.h"

int main(void) {
    struct ct_cache_line lines[2];
    struct ct_cache cache;
    CHECK(ct_cache_init(&cache, lines, 2, 4, 11) == CT_STATUS_OK);
    struct ct_cache_lease lease;
    CHECK(ct_cache_acquire_lease(&cache, &lease) == CT_STATUS_OK);
    enum ct_cache_probe probe;
    CHECK(ct_cache_probe(&cache, CT_CACHE_CLIENT_INSTRUCTION, 0x100, &lease,
                         &probe) == CT_STATUS_OK);
    CHECK(probe == CT_CACHE_MISS);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_INSTRUCTION, 0x100,
                              &lease) == CT_STATUS_OK);
    CHECK(ct_cache_probe(&cache, CT_CACHE_CLIENT_INSTRUCTION, 0x100, &lease,
                         &probe) == CT_STATUS_OK && probe == CT_CACHE_HIT);
    CHECK(ct_cache_probe(&cache, CT_CACHE_CLIENT_SCALAR, 0x100, &lease,
                         &probe) == CT_STATUS_OK && probe == CT_CACHE_MISS);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_SCALAR, 0x100, &lease) ==
          CT_STATUS_OK);
    CHECK(ct_cache_probe(&cache, CT_CACHE_CLIENT_SCALAR, 0x100, &lease,
                         &probe) == CT_STATUS_OK && probe == CT_CACHE_HIT);

    CHECK(ct_cache_revoke(&cache) == CT_STATUS_OK);
    probe = CT_CACHE_HIT;
    CHECK(ct_cache_probe(&cache, CT_CACHE_CLIENT_INSTRUCTION, 0x100, &lease,
                         &probe) == CT_STATUS_STALE_LEASE &&
          probe == CT_CACHE_HIT);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_VECTOR, 0x200, &lease) ==
          CT_STATUS_STALE_LEASE);
    CHECK(ct_cache_acquire_lease(&cache, &lease) == CT_STATUS_OK);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_VECTOR, 0x200, &lease) ==
          CT_STATUS_OK);
    CHECK(ct_cache_reset(&cache, 12) == CT_STATUS_OK);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_VECTOR, 0x300, &lease) ==
          CT_STATUS_STALE_GENERATION);
    CHECK(ct_cache_reset(&cache, 12) == CT_STATUS_INVALID_ARGUMENT);
    return 0;
}
