// SPDX-License-Identifier: Apache-2.0
#include "chitensor/memory.h"
#include "check.h"

int main(void) {
    uint8_t bytes[32] = {0};
    struct ct_linear_memory memory;
    struct ct_memory_backend backend;
    CHECK(ct_linear_memory_init(&memory, bytes, sizeof(bytes)) == CT_STATUS_OK);
    CHECK(ct_memory_backend_from_linear(&backend, &memory) == CT_STATUS_OK);

    const uint8_t source[] = {1, 2, 3, 4};
    CHECK(backend.write(backend.context, 4, source, NULL, sizeof(source)) ==
          CT_STATUS_OK);
    uint8_t destination[4] = {0};
    CHECK(backend.read(backend.context, 4, destination, sizeof(destination)) ==
          CT_STATUS_OK);
    CHECK(destination[0] == 1 && destination[3] == 4);

    const uint8_t mask[] = {1, 0, 1, 0};
    const uint8_t replacement[] = {9, 9, 9, 9};
    CHECK(backend.write(backend.context, 4, replacement, mask,
                       sizeof(replacement)) == CT_STATUS_OK);
    CHECK(bytes[4] == 9 && bytes[5] == 2 && bytes[6] == 9 && bytes[7] == 4);
    CHECK(backend.read(backend.context, 31, destination, 2) == CT_STATUS_BOUNDS);
    CHECK(destination[0] == 1 && destination[1] == 2 && destination[2] == 3 &&
          destination[3] == 4);
    return 0;
}
