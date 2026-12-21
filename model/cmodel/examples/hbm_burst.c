// SPDX-License-Identifier: Apache-2.0
/* Count one stripe request per tensor row. No GPU or external library needed. */
#include "chitensor/hbm.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

enum { REQUESTS = 32 };

static bool parse_bytes(const char *text, uint64_t *value) {
    if (*text < '0' || *text > '9') return false;
    char *end;
    errno = 0;
    uintmax_t bytes = strtoumax(text, &end, 10);
    if (errno || *end || bytes > UINT64_MAX || bytes % CT_HBM_STRIPE) return false;
    *value = (uint64_t)bytes;
    return true;
}

static bool burst(uint64_t pitch, uint64_t offset) {
    struct ct_hbm_layout layout = {.partitions = 1};
    for (unsigned s = 0; s < CT_HBM_STACKS; ++s) {
        layout.usable_bytes[s] = UINT64_C(36000000000);
    }
    unsigned counts[CT_HBM_STACKS] = {0};
    unsigned peak = 0;
    if (pitch == 0 || pitch > (UINT64_MAX - offset) / (REQUESTS - 1)) return false;
    for (unsigned i = 0; i < REQUESTS; ++i) {
        struct ct_hbm_span span;
        if (!ct_hbm_map(&layout, 0, offset + i * pitch, CT_HBM_STRIPE, &span) ||
            span.length != CT_HBM_STRIPE || span.stack >= CT_HBM_STACKS) return false;
        if (++counts[span.stack] > peak) peak = counts[span.stack];
    }
    printf("%7" PRIu64 " %8" PRIu64, pitch, offset);
    for (unsigned s = 0; s < CT_HBM_STACKS; ++s) printf(" %2u", counts[s]);
    printf(" %4u\n", peak);
    return true;
}

int main(int argc, char **argv) {
    uint64_t pitch = 0, offset = 0;
    if (argc > 3 || (argc >= 2 && (!parse_bytes(argv[1], &pitch) || !pitch)) ||
        (argc == 3 && !parse_bytes(argv[2], &offset))) {
        fprintf(stderr, "Usage: hbm_burst [positive_pitch_B [offset_B]] (multiples of %d)\n",
                CT_HBM_STRIPE);
        return EXIT_FAILURE;
    }
    puts("pitch_B offset_B S0 S1 S2 S3 S4 S5 peak");
    if (argc == 1) {
        const uint64_t pitches[] = {4096, 4352, 65536, 65792};
        for (size_t i = 0; i < sizeof pitches / sizeof pitches[0]; ++i) {
            if (!burst(pitches[i], 0)) return EXIT_FAILURE;
        }
    } else if (!burst(pitch, offset)) {
        fputs("Burst extends beyond the modeled HBM address range.\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
