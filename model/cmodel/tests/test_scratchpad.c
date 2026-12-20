// SPDX-License-Identifier: Apache-2.0
#include "chitensor/scratchpad.h"
#include "check.h"
#include <string.h>

int main(void) {
    uint8_t storage[16];
    memset(storage, 0xaa, sizeof(storage));
    struct ct_scratchpad scratchpad;
    CHECK(ct_scratchpad_bind(&scratchpad, storage, sizeof(storage), 9, 3) ==
          CT_STATUS_OK);
    const uint8_t source[] = {1, 2, 3, 4};
    CHECK(ct_scratchpad_write(&scratchpad, 9, 3, 4, source, sizeof(source)) ==
          CT_STATUS_OK);
    uint8_t result[4] = {0};
    CHECK(ct_scratchpad_read(&scratchpad, 9, 3, 4, result, sizeof(result)) ==
          CT_STATUS_OK);
    CHECK(memcmp(result, source, sizeof(source)) == 0);

    uint8_t unchanged[4] = {0x55, 0x55, 0x55, 0x55};
    CHECK(ct_scratchpad_read(&scratchpad, 8, 3, 4, unchanged,
                             sizeof(unchanged)) == CT_STATUS_OWNERSHIP);
    CHECK(unchanged[0] == 0x55 && unchanged[3] == 0x55);
    CHECK(ct_scratchpad_write(&scratchpad, 9, 2, 4, source, sizeof(source)) ==
          CT_STATUS_STALE_GENERATION);
    CHECK(storage[4] == 1 && storage[7] == 4);
    CHECK(ct_scratchpad_clear(&scratchpad, 9, 3, 4, sizeof(source)) ==
          CT_STATUS_OK);
    CHECK(storage[4] == 0 && storage[7] == 0);
    CHECK(ct_scratchpad_write(&scratchpad, 9, 3, 15, source, 2) ==
          CT_STATUS_BOUNDS);
    return 0;
}
