// SPDX-License-Identifier: Apache-2.0
#ifndef CHITENSOR_TEST_CHECK_H
#define CHITENSOR_TEST_CHECK_H

#include <stdio.h>
#include <stdlib.h>

static void check(int passed, const char *condition, int line) {
    if (!passed) {
        fprintf(stderr, "Line %d failed: %s\n", line, condition);
        exit(EXIT_FAILURE);
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

#endif
