// SPDX-License-Identifier: Apache-2.0
#include "chitensor/ordering.h"
#include "check.h"

#include <stdint.h>

int main(void) {
    struct ct_ordering_cell cells[4];
    struct ct_ordering ordering;
    CHECK(ct_ordering_init(&ordering, cells, 4, 12) == CT_STATUS_OK);

    const struct ct_ordering_access data_relaxed = {
        .address = 0x100,
        .order = CT_ORDER_RELAXED,
        .scope = CT_SCOPE_DEVICE,
        .generation = 12,
    };
    CHECK(ct_ordering_store(&ordering, &data_relaxed, 0xfeed) == CT_STATUS_OK);
    struct ct_ordering_observation observation = {.value = UINT64_MAX};
    CHECK(ct_ordering_load(&ordering, &data_relaxed, &observation) ==
          CT_STATUS_OK);
    CHECK(observation.value == 0xfeed && observation.synchronized == 0 &&
          observation.release_sequence == 0);

    const struct ct_ordering_access flag_release = {
        .address = 0x200,
        .order = CT_ORDER_RELEASE,
        .scope = CT_SCOPE_DEVICE,
        .generation = 12,
    };
    CHECK(ct_ordering_store(&ordering, &flag_release, 1) == CT_STATUS_OK);
    const struct ct_ordering_access flag_acquire = {
        .address = 0x200,
        .order = CT_ORDER_ACQUIRE,
        .scope = CT_SCOPE_DEVICE,
        .generation = 12,
    };
    observation.value = UINT64_MAX;
    CHECK(ct_ordering_load(&ordering, &flag_acquire, &observation) ==
          CT_STATUS_OK);
    CHECK(observation.value == 1 && observation.synchronized == 1 &&
          observation.release_sequence != 0);

    const struct ct_ordering_access narrow_acquire = {
        .address = 0x200,
        .order = CT_ORDER_ACQUIRE,
        .scope = CT_SCOPE_WORKGROUP,
        .generation = 12,
    };
    CHECK(ct_ordering_load(&ordering, &narrow_acquire, &observation) ==
          CT_STATUS_OK);
    CHECK(observation.value == 1 && observation.synchronized == 0 &&
          observation.release_sequence == 0);

    const struct ct_ordering_access flag_add = {
        .address = 0x200,
        .order = CT_ORDER_ACQ_REL,
        .scope = CT_SCOPE_SYSTEM,
        .generation = 12,
    };
    CHECK(ct_ordering_fetch_add(&ordering, &flag_add, 2, &observation) ==
          CT_STATUS_OK);
    CHECK(observation.value == 1 && observation.synchronized == 1);
    const struct ct_ordering_access flag_relaxed = {
        .address = 0x200,
        .order = CT_ORDER_RELAXED,
        .scope = CT_SCOPE_SYSTEM,
        .generation = 12,
    };
    CHECK(ct_ordering_load(&ordering, &flag_relaxed, &observation) ==
          CT_STATUS_OK);
    CHECK(observation.value == 3 && observation.synchronized == 0);

    uint32_t fence_sequence = 0;
    CHECK(ct_ordering_fence(&ordering, CT_ORDER_RELEASE, CT_SCOPE_DEVICE, 12,
                            &fence_sequence) == CT_STATUS_OK);
    CHECK(fence_sequence != 0);

    struct ct_ordering_observation unchanged = {.value = 0xabc};
    const struct ct_ordering_access invalid_store = {
        .address = 0x100,
        .order = CT_ORDER_ACQUIRE,
        .scope = CT_SCOPE_DEVICE,
        .generation = 12,
    };
    CHECK(ct_ordering_store(&ordering, &invalid_store, 0) ==
          CT_STATUS_INVALID_ARGUMENT);
    CHECK(ct_ordering_load(&ordering, &(struct ct_ordering_access){
                               .address = 0x999,
                               .order = CT_ORDER_RELAXED,
                               .scope = CT_SCOPE_DEVICE,
                               .generation = 12,
                           }, &unchanged) == CT_STATUS_NOT_FOUND);
    CHECK(unchanged.value == 0xabc);

    const struct ct_ordering_access stale = {
        .address = 0x200,
        .order = CT_ORDER_RELAXED,
        .scope = CT_SCOPE_DEVICE,
        .generation = 11,
    };
    CHECK(ct_ordering_load(&ordering, &stale, &unchanged) ==
          CT_STATUS_STALE_GENERATION);
    CHECK(unchanged.value == 0xabc);
    CHECK(ct_ordering_reset(&ordering, 13) == CT_STATUS_OK);
    CHECK(ct_ordering_load(&ordering, &flag_relaxed, &unchanged) ==
          CT_STATUS_STALE_GENERATION);
    return 0;
}
