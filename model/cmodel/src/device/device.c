// SPDX-License-Identifier: Apache-2.0
#include "chitensor/device.h"

#include <string.h>

static bool valid_caps(const struct ct_device_caps *caps) {
    return caps && caps->partitions > 0 &&
           caps->partitions <= CT_DEVICE_MAX_PARTITIONS &&
           caps->clusters_per_chiplet > 0 &&
           caps->matrix_engines_per_cluster > 0 &&
           caps->scratchpad_bytes_per_cluster > 0;
}

enum ct_status ct_device_init(struct ct_device *device,
                              const struct ct_device_caps *caps) {
    if (!device || !valid_caps(caps)) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    memset(device, 0, sizeof(*device));
    device->caps = *caps;
    device->generation = 1;
    device->online = 1;
    return CT_STATUS_OK;
}

enum ct_status ct_device_reset(struct ct_device *device) {
    if (!device || !device->online || device->generation == 0) {
        return CT_STATUS_INVALID_ARGUMENT;
    }
    device->generation = device->generation == UINT32_MAX ? 1 : device->generation + 1;
    return CT_STATUS_OK;
}

bool ct_device_is_current(const struct ct_device *device, uint32_t generation) {
    return device && device->online && generation != 0 &&
           generation == device->generation;
}
