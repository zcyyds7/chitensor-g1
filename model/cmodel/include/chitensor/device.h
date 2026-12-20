// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_DEVICE_H
#define CHITENSOR_DEVICE_H

#include <stdbool.h>
#include <stdint.h>

#include "chitensor/status.h"

enum { CT_DEVICE_MAX_PARTITIONS = 8 };

struct ct_device_caps {
    uint32_t partitions;
    uint32_t clusters_per_chiplet;
    uint32_t matrix_engines_per_cluster;
    uint32_t scratchpad_bytes_per_cluster;
};

struct ct_device {
    struct ct_device_caps caps;
    uint32_t generation;
    uint8_t online;
};

/* The caller owns the object and capability values. A successful init starts
 * at generation one and makes the device online. */
enum ct_status ct_device_init(struct ct_device *device,
                              const struct ct_device_caps *caps);

/* Reset invalidates all work carrying the old generation. */
enum ct_status ct_device_reset(struct ct_device *device);

bool ct_device_is_current(const struct ct_device *device, uint32_t generation);

#endif
