# FLOW_LEDGER — `trenki2/SoftwareRenderer`

## Policy & Provenance
- **Upstream:** `trenki2/SoftwareRenderer` @ `552e9f5` (`master`)
- **License:** MIT (root `LICENSE` + all target headers in `src/renderer/`).
- **Open PRs:** 0. Issue #3 open (unrelated).
- **AI policy:** None stated.
- **Rattle proof publication:** Permissive MIT — `rattle-opt` will be pushed to fork.

## Step 1 — Defect Verification (Unmodified Upstream `552e9f5`)
- **Note on `Rasterizer.h:276-279`:** Already calls `eqn.e0.test(eXX.ev0), eqn.e1.test(eXX.ev1), eqn.e2.test(eXX.ev2)`. No bug at lines 276-279.
- **Confirmed bug at `Rasterizer.h:287-292`:** Chained C++ equality `eXX_0 == eXX_1 == eXX_2` parses as `(eXX_0 == eXX_1) == eXX_2`.
  - GCC `-Wall -Wextra` emits:
    `warning: suggest parentheses around comparison in operand of ‘==’ [-Wparentheses]` on lines 287, 288, 289, 290.
  - **Deterministic dropped-triangle witness:** `v0=(1,1), v1=(3,3), v2=(1,6)` (`area2=10.0`, 4 covered pixels).
    - Block `(0,0)` corner tests: `e00=(1,0,0), e01=(0,0,1), e10=(0,1,0), e11=(0,1,0)`.
    - Chained equality evaluates to `1, 1, 1, 1`, so `drawBlock` is skipped and **0 pixels** are rendered instead of **4**.
  - **Random sweep over 200,000 triangles (`99,897` front-facing, `2,445,027` blocks):**
    - `totalEmptyBlocks(exactCull) = 1,168,889`
    - `wastedDrawBlocks(missedCull) = 1,074,724` (**91.9%** of empty blocks were NOT culled!)
  - **Small-triangle sweep inside `[1,6]x[1,6]` (`249,857` front-facing):**
    - `drops = 360` triangles completely dropped!
- **Shipped baseline `Benchmark` (`RasterMode::Span`, default, pinned CPU 0):** `Elapsed: 664` ms.
- **Formal regression test _red_ run on unmodified upstream (`552e9f5`, `OMP_NUM_THREADS=1 ./build/src/examples/BlockRasterizerTest`):**
  ```
  FAIL [dropped_single_block]: refPixels=4 blockPixels=0 diff=4 (full=0 partial=0 emptyPartial=0)
  FAIL [large_triangle]: 24 empty partial blocks were not culled
  FAIL [sub_block_sweep]: refPixels=1 blockPixels=0 diff=1 (full=0 partial=0 emptyPartial=0)
  FAIL [sub_block_sweep]: refPixels=1 blockPixels=0 diff=1 (full=0 partial=0 emptyPartial=0)
  FAIL [sub_block_sweep]: refPixels=5 blockPixels=0 diff=5 (full=0 partial=0 emptyPartial=0)
  Summary: fullBlocks=969 partialBlocks=21848 emptyPartialBlocks=11013 subBlockFails=3 sweepFails=0
  FAIL [full_sweep]: 11013 corner-rejected empty blocks were not culled
  RED_EXIT=1
  ```

## Step 2 & 3 — Rattle Proofs (`rattle_opt/`) & Direct FFI Parity
- **Crates:** `//base:softwarerenderer_base`, `//opt:softwarerenderer_opt`, `//:softwarerenderer_bridge`, `//:libsoftwarerenderer_rattle.so`
- **Trust flags:** `#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, **0 axioms**, **0 `unsafe`**, **0 `dsp_core` duplicates** (`dup_scan.py --min 2 --extra rattle_opt`).
- **Shared `@rattle_dsp_proofs//dsp_core` reuse:** `load_u32x8`, `store_u32x8`, `IntSimdLanes` (`mask_len8`, `simd_u_eq`, `u_select_lane`), `SimdLanes` (`u_bin_lane`, `u_splat_lane`).
- **Theorems proved (`//base/proofs/Lib.antt`, `//opt/proofs/Lib.antt`):**
  - `edge_reject_sound`: exact affine half-space corner rejection soundness over `ℤ` (if all 4 corners fail `edge_test_z`, every integer pixel `(bx+dx, by+dy)` with `dx <= s, dy <= s` fails).
  - `edge_accept_sound`: exact affine half-space corner acceptance soundness over `ℤ` (if all 4 corners pass `edge_test_z`, every integer pixel in the block passes).
  - `mask_eq_bools`: 4-bit per-edge bitmask classifier equals the 12-boolean classifier for all `2^12 = 4096` combinations.
  - `buggy_drops_witness` / `fixed_keeps_witness`: upstream chained equality drops `(1,1)-(3,3)-(1,6)` (`CLASS_REJECT`), fixed returns `CLASS_PARTIAL`.
  - `buggy_misses_all_outside` / `fixed_culls_all_outside`: upstream fails to cull `(F,F,F)` (`CLASS_PARTIAL`), fixed returns `CLASS_REJECT`.
  - `classify_blocks_u32x8` / `classify_blocks_batch_opt`: AVX2 `u32x8` branchless 8-lane batch classifier proved exact (`0` diff) against `classify_block_mask_spec`.
- **Bazel test verdict:** `//base:softwarerenderer_base_test PASSED`, `//opt:softwarerenderer_opt_test PASSED` (`2/2 passed`).
- **Codegen audit (`objdump -d libsoftwarerenderer_rattle.so`):** `softwarerenderer_opt::classify_blocks_u32x8` emits pure branchless 256-bit AVX2 (`vmovups`, `vandps`, `vpcmpeqd`, `vpblendvb`, `vandnps`, `vzeroupper`); `0` `ud2` traps in kernels (only 2 cold runtime `_overflow`/`_panic` traps).
- **Rattle planted-bug check:** Mutating `CLASS_REJECT` -> `CLASS_PARTIAL` in `classify_block_mask_base` caused `//base:softwarerenderer_base.dev` to fail (`found 1 error: goal returns, line 73`); restored and re-passed.
- **Direct C++ FFI parity & microbenchmark (`rattle_opt/harness/test_rattle_ffi.cpp`, pinned CPU 0):**
  - `PASS: 4096/4096 truth-table parity + all batch sizes exact (0 diff)` (sizes `0,1,7,8,9,15,16,17,1023,4096`, upper bits exercised).
  - `Rattle FFI (65536 blocks, 25 rounds median): base=118.38 us  opt_avx2=31.06 us  speedup=3.81x`.
- **Cleanroom `dsp_core` proof candidates:** `edge_test_mono_{false,true}`, `mul_term_between_z`, `eval_le_corners`/`corners_le_eval` (exact integer 2D affine half-space corner enclosure over `RattleIntegers.Integer`) — MIT, zero copyleft provenance.
