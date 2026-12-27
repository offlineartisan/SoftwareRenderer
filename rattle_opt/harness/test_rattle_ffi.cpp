// SPDX-License-Identifier: MIT
#include "softwarerenderer_rattle.h"
#include "Rasterizer.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <algorithm>

static uint32_t ref_classify_bools(
    bool e00_0, bool e00_1, bool e00_2,
    bool e01_0, bool e01_1, bool e01_2,
    bool e10_0, bool e10_1, bool e10_2,
    bool e11_0, bool e11_1, bool e11_2)
{
    bool outside0 = !e00_0 && !e01_0 && !e10_0 && !e11_0;
    bool outside1 = !e00_1 && !e01_1 && !e10_1 && !e11_1;
    bool outside2 = !e00_2 && !e01_2 && !e10_2 && !e11_2;
    if (outside0 || outside1 || outside2)
        return 0u;
    bool all0 = e00_0 && e01_0 && e10_0 && e11_0;
    bool all1 = e00_1 && e01_1 && e10_1 && e11_1;
    bool all2 = e00_2 && e01_2 && e10_2 && e11_2;
    return (all0 && all1 && all2) ? 2u : 1u;
}

int main()
{
    // 1. Exhaustive 2^12 = 4096 truth-table parity check across C++ ref,
    //    Rattle bools_base, Rattle mask_base, and Rattle batch base/opt.
    const size_t N = 4096;
    std::vector<uint32_t> m0(N), m1(N), m2(N), ref(N), out_base(N), out_opt(N);

    for (size_t bits = 0; bits < N; ++bits) {
        bool e00_0 = (bits >> 0) & 1;
        bool e01_0 = (bits >> 1) & 1;
        bool e10_0 = (bits >> 2) & 1;
        bool e11_0 = (bits >> 3) & 1;
        bool e00_1 = (bits >> 4) & 1;
        bool e01_1 = (bits >> 5) & 1;
        bool e10_1 = (bits >> 6) & 1;
        bool e11_1 = (bits >> 7) & 1;
        bool e00_2 = (bits >> 8) & 1;
        bool e01_2 = (bits >> 9) & 1;
        bool e10_2 = (bits >> 10) & 1;
        bool e11_2 = (bits >> 11) & 1;

        uint32_t r = ref_classify_bools(
            e00_0, e00_1, e00_2,
            e01_0, e01_1, e01_2,
            e10_0, e10_1, e10_2,
            e11_0, e11_1, e11_2);
        uint32_t rb = swr_rattle_classify_block_bools_base(
            e00_0, e00_1, e00_2,
            e01_0, e01_1, e01_2,
            e10_0, e10_1, e10_2,
            e11_0, e11_1, e11_2);
        uint32_t k0 = (uint32_t)((bits >> 0) & 0xFu);
        uint32_t k1 = (uint32_t)((bits >> 4) & 0xFu);
        uint32_t k2 = (uint32_t)((bits >> 8) & 0xFu);
        uint32_t rm = swr_rattle_classify_block_mask_base(k0, k1, k2);
        if (rb != r || rm != r) {
            std::printf("FAIL parity bits=%zu ref=%u rb=%u rm=%u\n", bits, r, rb, rm);
            return 1;
        }
        m0[bits] = k0 | ((uint32_t)bits << 16); // exercise upper-bit masking
        m1[bits] = k1 | ((uint32_t)(bits * 3) << 12);
        m2[bits] = k2 | ((uint32_t)(bits * 7) << 8);
        ref[bits] = r;
    }

    // 2. Test batch sizes including non-multiples of 8
    const size_t sizes[] = {0, 1, 7, 8, 9, 15, 16, 17, 1023, 4096};
    for (size_t sz : sizes) {
        out_base.assign(sz, 99u);
        out_opt.assign(sz, 99u);
        swr_rattle_classify_blocks_batch_base(m0.data(), sz, m1.data(), sz, m2.data(), sz, out_base.data(), sz);
        swr_rattle_classify_blocks_batch_opt(m0.data(), sz, m1.data(), sz, m2.data(), sz, out_opt.data(), sz);
        for (size_t i = 0; i < sz; ++i) {
            if (out_base[i] != ref[i] || out_opt[i] != ref[i]) {
                std::printf("FAIL batch sz=%zu i=%zu ref=%u base=%u opt=%u\n", sz, i, ref[i], out_base[i], out_opt[i]);
                return 1;
            }
        }
    }

    // 3. Measure Rattle base vs AVX2 opt throughput (pinned CPU 0 via taskset)
    const size_t BN = 65536;
    std::vector<uint32_t> bm0(BN), bm1(BN), bm2(BN), bout(BN);
    for (size_t i = 0; i < BN; ++i) {
        bm0[i] = m0[i & 4095];
        bm1[i] = m1[i & 4095];
        bm2[i] = m2[i & 4095];
    }
    const int ROUNDS = 25;
    std::vector<double> t_base(ROUNDS), t_opt(ROUNDS);
    for (int w = 0; w < 5; ++w) {
        swr_rattle_classify_blocks_batch_base(bm0.data(), BN, bm1.data(), BN, bm2.data(), BN, bout.data(), BN);
        swr_rattle_classify_blocks_batch_opt(bm0.data(), BN, bm1.data(), BN, bm2.data(), BN, bout.data(), BN);
    }
    for (int r = 0; r < ROUNDS; ++r) {
        auto a0 = std::chrono::steady_clock::now();
        for (int rep = 0; rep < 20; ++rep)
            swr_rattle_classify_blocks_batch_base(bm0.data(), BN, bm1.data(), BN, bm2.data(), BN, bout.data(), BN);
        auto a1 = std::chrono::steady_clock::now();
        for (int rep = 0; rep < 20; ++rep)
            swr_rattle_classify_blocks_batch_opt(bm0.data(), BN, bm1.data(), BN, bm2.data(), BN, bout.data(), BN);
        auto a2 = std::chrono::steady_clock::now();
        t_base[r] = std::chrono::duration<double, std::micro>(a1 - a0).count() / 20.0;
        t_opt[r] = std::chrono::duration<double, std::micro>(a2 - a1).count() / 20.0;
    }
    std::sort(t_base.begin(), t_base.end());
    std::sort(t_opt.begin(), t_opt.end());
    double mb = t_base[ROUNDS / 2];
    double mo = t_opt[ROUNDS / 2];
    std::printf("PASS: 4096/4096 truth-table parity + all batch sizes exact (0 diff)\n");
    std::printf("Rattle FFI (65536 blocks, 25 rounds median): base=%.2f us  opt_avx2=%.2f us  speedup=%.2fx\n",
        mb, mo, mb / mo);
    return 0;
}
