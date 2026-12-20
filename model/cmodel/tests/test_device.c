// SPDX-License-Identifier: Apache-2.0
#include "chitensor/device.h"
#include "check.h"

int main(void) {
    struct ct_device_caps caps = {
        .partitions = 8,
        .clusters_per_chiplet = 12,
        .matrix_engines_per_cluster = 4,
        .scratchpad_bytes_per_cluster = 2u * 1024u * 1024u,
    };
    struct ct_device device;
    CHECK(ct_device_init(&device, &caps) == CT_STATUS_OK);
    CHECK(device.generation == 1 && device.online);
    CHECK(ct_device_is_current(&device, 1));
    CHECK(!ct_device_is_current(&device, 2));
    CHECK(ct_device_reset(&device) == CT_STATUS_OK);
    CHECK(device.generation == 2);
    CHECK(!ct_device_is_current(&device, 1));
    CHECK(ct_device_is_current(&device, 2));

    caps.partitions = CT_DEVICE_MAX_PARTITIONS + 1;
    CHECK(ct_device_init(&device, &caps) == CT_STATUS_INVALID_ARGUMENT);
    return 0;
}
