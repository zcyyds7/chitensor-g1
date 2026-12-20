// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_STATUS_H
#define CHITENSOR_STATUS_H

/* Common architectural status values. Module-specific enums may extend this
 * contract, but they must preserve the rule that rejection has no side effect. */
enum ct_status {
    CT_STATUS_OK = 0,
    CT_STATUS_INVALID_ARGUMENT = 1,
    CT_STATUS_BOUNDS = 2,
    CT_STATUS_STALE_GENERATION = 3,
    CT_STATUS_STALE_LEASE = 4,
    CT_STATUS_OWNERSHIP = 5,
    CT_STATUS_RESOURCE = 6,
    CT_STATUS_BUSY = 7,
    CT_STATUS_NOT_FOUND = 8,
    CT_STATUS_PERMISSION = 9
};

#endif
