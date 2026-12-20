// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_SCRATCHPAD_H
#define CHITENSOR_SCRATCHPAD_H

#include <stdint.h>

#include "chitensor/status.h"

struct ct_scratchpad {
    uint8_t *storage;
    uint64_t bytes;
    uint32_t owner;
    uint32_t generation;
};

/* Binding never clears storage. The caller must clear before reassigning an
 * owner if old tenant data must not remain observable. */
enum ct_status ct_scratchpad_bind(struct ct_scratchpad *scratchpad,
                                  uint8_t *storage, uint64_t bytes,
                                  uint32_t owner, uint32_t generation);

enum ct_status ct_scratchpad_read(const struct ct_scratchpad *scratchpad,
                                  uint32_t owner, uint32_t generation,
                                  uint64_t offset, void *dst, uint64_t length);

enum ct_status ct_scratchpad_write(struct ct_scratchpad *scratchpad,
                                   uint32_t owner, uint32_t generation,
                                   uint64_t offset, const void *src,
                                   uint64_t length);

enum ct_status ct_scratchpad_clear(struct ct_scratchpad *scratchpad,
                                   uint32_t owner, uint32_t generation,
                                   uint64_t offset, uint64_t length);

#endif
