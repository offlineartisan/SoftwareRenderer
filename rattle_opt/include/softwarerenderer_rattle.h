/* SPDX-License-Identifier: MIT */
#ifndef SOFTWARERENDERER_RATTLE_H
#define SOFTWARERENDERER_RATTLE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns 0 (CLASS_REJECT), 1 (CLASS_PARTIAL), or 2 (CLASS_FULL). */
uint32_t swr_rattle_classify_block_bools_base(
    bool e00_0, bool e00_1, bool e00_2,
    bool e01_0, bool e01_1, bool e01_2,
    bool e10_0, bool e10_1, bool e10_2,
    bool e11_0, bool e11_1, bool e11_2);

/* Lower 4 bits of each mask encode corners (e00, e01, e10, e11). */
uint32_t swr_rattle_classify_block_mask_base(uint32_t m0, uint32_t m1, uint32_t m2);

/* Precondition: m0, m1, m2, out are non-NULL (for len > 0), non-aliasing,
 * and all four slices have the exact same length `len`. */
void swr_rattle_classify_blocks_batch_base(
    const uint32_t *m0_ptr, size_t m0_len,
    const uint32_t *m1_ptr, size_t m1_len,
    const uint32_t *m2_ptr, size_t m2_len,
    uint32_t *out_ptr, size_t out_len);

/* Precondition: m0, m1, m2, out are non-NULL (for len > 0), non-aliasing,
 * and all four slices have the exact same length `len`. */
void swr_rattle_classify_blocks_batch_opt(
    const uint32_t *m0_ptr, size_t m0_len,
    const uint32_t *m1_ptr, size_t m1_len,
    const uint32_t *m2_ptr, size_t m2_len,
    uint32_t *out_ptr, size_t out_len);

#ifdef __cplusplus
}
#endif

#endif /* SOFTWARERENDERER_RATTLE_H */
