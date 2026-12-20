// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_MEMORY_H
#define CHITENSOR_MEMORY_H

#include <stdint.h>

#include "chitensor/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A backend owns its context. The model never allocates or grows it. Each
 * callback is all-or-nothing for the requested range. A failed callback must
 * leave its destination unchanged. */
typedef enum ct_status (*ct_memory_read_fn)(void *context,
                                             uint64_t physical_address,
                                             void *destination, uint64_t length);
typedef enum ct_status (*ct_memory_write_fn)(void *context,
                                              uint64_t physical_address,
                                              const void *source,
                                              const uint8_t *mask,
                                              uint64_t length);

struct ct_memory_backend {
    void *context;
    ct_memory_read_fn read;
    ct_memory_write_fn write;
};

/* Caller-owned contiguous memory used by tests and a software reference
 * backend. It is deliberately separate from the generic backend contract. */
struct ct_linear_memory {
    uint8_t *storage;
    uint64_t bytes;
};

enum ct_status ct_linear_memory_init(struct ct_linear_memory *memory,
                                     uint8_t *storage, uint64_t bytes);
enum ct_status ct_linear_memory_read(void *context, uint64_t physical_address,
                                     void *destination, uint64_t length);
enum ct_status ct_linear_memory_write(void *context, uint64_t physical_address,
                                      const void *source, const uint8_t *mask,
                                      uint64_t length);
enum ct_status ct_memory_backend_from_linear(struct ct_memory_backend *backend,
                                             struct ct_linear_memory *memory);

#ifdef __cplusplus
}
#endif
#endif
