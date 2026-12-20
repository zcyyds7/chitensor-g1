// SPDX-License-Identifier: Apache-2.0
#include "chitensor/cache.h"
#include "chitensor/device.h"
#include "chitensor/dispatch.h"
#include "chitensor/scratchpad.h"
#include "check.h"

int main(void) {
    const struct ct_device_caps caps = {
        .partitions = 8,
        .clusters_per_chiplet = 12,
        .matrix_engines_per_cluster = 4,
        .scratchpad_bytes_per_cluster = 2048,
    };
    struct ct_device device;
    CHECK(ct_device_init(&device, &caps) == CT_STATUS_OK);

    const struct ct_dispatch_limits limits = {
        .max_threads_per_workgroup = 256,
        .max_workgroups = 4,
        .max_waves = 8,
        .scratchpad_bytes = 1024,
        .matrix_slots = 4,
    };
    struct ct_dispatch_state dispatch;
    CHECK(ct_dispatch_init(&dispatch, &limits, device.generation) == CT_STATUS_OK);
    const struct ct_workgroup_desc desc = {
        .grid = {1, 1, 1}, .block = {32, 1, 1},
        .waves_per_workgroup = 1, .scratchpad_bytes = 256,
        .matrix_slots = 1, .generation = 1,
    };
    struct ct_dispatch_use use;
    CHECK(ct_dispatch_reserve(&dispatch, &desc, &use) == CT_STATUS_OK);

    uint8_t bytes[64] = {0};
    struct ct_scratchpad scratchpad;
    CHECK(ct_scratchpad_bind(&scratchpad, bytes, sizeof(bytes), 1,
                             device.generation) == CT_STATUS_OK);
    const uint8_t value = 0x5a;
    CHECK(ct_scratchpad_write(&scratchpad, 1, device.generation, 0, &value, 1) ==
          CT_STATUS_OK);

    struct ct_cache_line lines[2];
    struct ct_cache cache;
    CHECK(ct_cache_init(&cache, lines, 2, 0, device.generation) == CT_STATUS_OK);
    struct ct_cache_lease lease;
    CHECK(ct_cache_acquire_lease(&cache, &lease) == CT_STATUS_OK);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_VECTOR, 0x40, &lease) ==
          CT_STATUS_OK);

    CHECK(ct_device_reset(&device) == CT_STATUS_OK);
    CHECK(ct_dispatch_reset(&dispatch, device.generation) == CT_STATUS_OK);
    CHECK(ct_cache_reset(&cache, device.generation) == CT_STATUS_OK);
    uint8_t stale_read = 0;
    CHECK(ct_scratchpad_read(&scratchpad, 1, device.generation, 0, &stale_read, 1) ==
          CT_STATUS_STALE_GENERATION);
    CHECK(stale_read == 0);
    CHECK(ct_dispatch_release(&dispatch, &use) == CT_STATUS_STALE_GENERATION);
    CHECK(ct_cache_fill_clean(&cache, CT_CACHE_CLIENT_VECTOR, 0x40, &lease) ==
          CT_STATUS_STALE_GENERATION);

    CHECK(ct_scratchpad_bind(&scratchpad, bytes, sizeof(bytes), 1,
                             device.generation) == CT_STATUS_OK);
    CHECK(ct_scratchpad_clear(&scratchpad, 1, device.generation, 0, 1) ==
          CT_STATUS_OK);
    return 0;
}
