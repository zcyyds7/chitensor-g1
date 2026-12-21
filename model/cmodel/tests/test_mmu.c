// SPDX-License-Identifier: Apache-2.0
#include "chitensor/mmu.h"
#include "check.h"

int main(void) {
    const struct ct_mmu_pte entries[] = {
        {.virtual_page = 0x100, .physical_page = 0x200, .asid = 3,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
        {.virtual_page = 0x101, .physical_page = 0x240, .asid = 3,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_WRITE, .user = 1,
         .valid = 1},
        {.virtual_page = 0x300, .physical_page = 0x400, .asid = 3,
         .permissions = CT_MMU_PERM_EXECUTE, .user = 0, .valid = 1},
        {.virtual_page = (UINT64_MAX >> CT_MMU_PAGE_SHIFT) - 1,
         .physical_page = 0x500, .asid = 3,
         .permissions = CT_MMU_PERM_READ | CT_MMU_PERM_EXECUTE, .user = 1,
         .valid = 1},
        {.virtual_page = UINT64_MAX >> CT_MMU_PAGE_SHIFT,
         .physical_page = UINT64_MAX >> CT_MMU_PAGE_SHIFT, .asid = 3,
         .permissions = CT_MMU_PERM_READ, .user = 1, .valid = 1},
    };
    struct ct_mmu mmu;
    CHECK(ct_mmu_init(&mmu, entries, sizeof(entries) / sizeof(entries[0]), 5) ==
          CT_STATUS_OK);
    const struct ct_mmu_request user_read = {
        .asid = 3, .mode = CT_MMU_MODE_USER, .access = CT_MMU_ACCESS_READ,
    };
    struct ct_mmu_translation translation;
    CHECK(ct_mmu_translate(&mmu, (UINT64_C(0x100) << 12) + 37, &user_read, 5,
                           &translation) == CT_STATUS_OK);
    CHECK(translation.physical_address == (UINT64_C(0x200) << 12) + 37);
    CHECK(translation.translation_epoch == 1);

    struct ct_mmu_translation unchanged = translation;
    const struct ct_mmu_request execute = {
        .asid = 3, .mode = CT_MMU_MODE_USER, .access = CT_MMU_ACCESS_EXECUTE,
    };
    CHECK(ct_mmu_translate(&mmu, UINT64_C(0x100) << 12, &execute, 5,
                           &translation) == CT_STATUS_PERMISSION);
    CHECK(translation.physical_address == unchanged.physical_address);
    const struct ct_mmu_request wrong_asid = {
        .asid = 4, .mode = CT_MMU_MODE_USER, .access = CT_MMU_ACCESS_READ,
    };
    CHECK(ct_mmu_translate(&mmu, UINT64_C(0x100) << 12, &wrong_asid, 5,
                           &translation) == CT_STATUS_NOT_FOUND);
    CHECK(ct_mmu_translate(&mmu, UINT64_C(0x300) << 12, &user_read, 5,
                           &translation) == CT_STATUS_PERMISSION);
    const struct ct_mmu_request privileged_execute = {
        .asid = 3, .mode = CT_MMU_MODE_PRIVILEGED,
        .access = CT_MMU_ACCESS_EXECUTE,
    };
    CHECK(ct_mmu_translate(&mmu, UINT64_C(0x300) << 12, &privileged_execute, 5,
                           &translation) == CT_STATUS_OK);

    const uint64_t mapped_address = UINT64_C(0x100) << CT_MMU_PAGE_SHIFT;
    unchanged = translation;
    struct ct_mmu_request invalid = user_read;
    const enum ct_mmu_access invalid_accesses[] = {
        (enum ct_mmu_access)-1, (enum ct_mmu_access)(CT_MMU_ACCESS_EXECUTE + 1),
    };
    for (size_t i = 0; i < sizeof(invalid_accesses) / sizeof(invalid_accesses[0]);
         ++i) {
        invalid.access = invalid_accesses[i];
        CHECK(ct_mmu_translate(&mmu, mapped_address, &invalid, 5,
                               &translation) == CT_STATUS_INVALID_ARGUMENT);
        CHECK(translation.physical_address == unchanged.physical_address);
        CHECK(ct_mmu_check_range(&mmu, mapped_address, 1, &invalid, 5) ==
              CT_STATUS_INVALID_ARGUMENT);
    }
    invalid = user_read;
    invalid.mode = (enum ct_mmu_mode)-1;
    CHECK(ct_mmu_translate(&mmu, mapped_address, &invalid, 5, &translation) ==
          CT_STATUS_INVALID_ARGUMENT);
    CHECK(translation.physical_address == unchanged.physical_address);
    CHECK(ct_mmu_check_range(&mmu, mapped_address, 1, &invalid, 5) ==
          CT_STATUS_INVALID_ARGUMENT);

    CHECK(ct_mmu_check_range(&mmu, (UINT64_C(0x100) << 12) + 4090, 20,
                             &user_read, 5) == CT_STATUS_OK);
    CHECK(ct_mmu_check_range(&mmu, (UINT64_C(0x100) << 12) + 4090, 5000,
                             &user_read, 5) == CT_STATUS_NOT_FOUND);
    CHECK(ct_mmu_translate(&mmu, UINT64_MAX, &user_read, 5, &translation) ==
          CT_STATUS_OK);
    CHECK(translation.physical_address == UINT64_MAX);
    CHECK(ct_mmu_check_range(&mmu, UINT64_MAX, 1, &user_read, 5) == CT_STATUS_OK);
    CHECK(ct_mmu_check_range(&mmu, UINT64_MAX - CT_MMU_PAGE_BYTES,
                             CT_MMU_PAGE_BYTES + 1, &user_read, 5) ==
          CT_STATUS_OK);
    CHECK(ct_mmu_check_range(&mmu, UINT64_MAX - CT_MMU_PAGE_BYTES,
                             CT_MMU_PAGE_BYTES + 1, &execute, 5) ==
          CT_STATUS_PERMISSION);
    CHECK(ct_mmu_check_range(&mmu, UINT64_MAX - 2, 4, &user_read, 5) ==
          CT_STATUS_BOUNDS);
    CHECK(ct_mmu_translate(&mmu, 0, &user_read, 4, &translation) ==
          CT_STATUS_STALE_GENERATION);

    CHECK(ct_mmu_invalidate(&mmu, 3) == CT_STATUS_OK);
    CHECK(ct_mmu_translate(&mmu, UINT64_C(0x100) << 12, &user_read, 5,
                           &translation) == CT_STATUS_OK);
    CHECK(translation.translation_epoch == 2);
    CHECK(ct_mmu_reset(&mmu, 6) == CT_STATUS_OK);
    CHECK(ct_mmu_translate(&mmu, UINT64_C(0x100) << 12, &user_read, 5,
                           &translation) == CT_STATUS_STALE_GENERATION);

    const struct ct_mmu_pte duplicate[] = {
        {.virtual_page = 1, .physical_page = 2, .asid = 1,
         .permissions = CT_MMU_PERM_READ, .user = 1, .valid = 1},
        {.virtual_page = 1, .physical_page = 3, .asid = 1,
         .permissions = CT_MMU_PERM_READ, .user = 1, .valid = 1},
    };
    CHECK(ct_mmu_init(&mmu, duplicate, 2, 1) == CT_STATUS_INVALID_ARGUMENT);
    return 0;
}
