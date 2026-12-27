# TARGET_SHEET — `trenki2/SoftwareRenderer`

## 1. Integration & Policy Rules
- **Upstream repository:** `https://github.com/trenki2/SoftwareRenderer`
- **Checkout directory:** `/home/offlineartisan/code/rattle-scratchpad/SoftwareRenderer`
- **Base commit (`upstream/master`):** `552e9f5` ("Add SDL_Delay to main loop and remove debug output from Texture class")
- **Default / PR base branch:** `master`
- **License (root + target files):** `MIT License` (Copyright 2017-2020 Markus Trenkwalder). Verified in `LICENSE`, `README.md`, and header comments of `src/renderer/Rasterizer.h`, `EdgeEquation.h`, `EdgeData.h`, `TriangleEquations.h`, `PixelShaderBase.h`, `IRasterizer.h`.
- **Copyleft check:** Permissive (`MIT`). `rattle-opt` MAY be published to our fork via `--push-rattle-opt`.
- **CLA / DCO:** None detected. No `CONTRIBUTING.md`, no `AGENTS.md`, no `CLAUDE.md`, no `.github/` directory.
- **AI policy:** None stated (no explicit AI ban). PR will include the standard `rattlecage-pr` AI disclosure.
- **Open PRs / Issues:** 0 open or closed PRs. 1 open issue (#3: "Problem with Developing a Software Renderer Part 1").
- **Formatter:** None configured. Match existing repository style (tabs, Allman braces on functions/control blocks, `/* MIT */` header, C++11/14 compatible).
- **Compiler warning flags:** `src/renderer/CMakeLists.txt` adds `-Wall` on GCC; OpenMP enabled if found (`-fopenmp`).

## 2. Target & Defect Analysis
- **Target file:** `src/renderer/Rasterizer.h:225-306`
- **Target symbol:** `swr::Rasterizer::drawTriangleBlockTemplate`
- **Shipped callers:**
  - `Rasterizer::drawTriangleList()` (`Rasterizer.h:134-141`) -> `drawTriangle()` (`111-114`) -> `drawTriangleModeTemplate()` (`431-445`) -> `drawTriangleBlockTemplate()` (`438-440` for `RasterMode::Block`, `441-443` via `drawTriangleAdaptiveTemplate` for `RasterMode::Adaptive`).
- **Verification of brief's two suspected defects against actual `upstream/master` (`552e9f5`):**
  1. `Rasterizer.h:276-279`: ALREADY calls `eqn.e0.test(eXX.ev0)`, `eqn.e1.test(eXX.ev1)`, `eqn.e2.test(eXX.ev2)` properly! (The brief note claiming all three called `eqn.e0.test` was stale/inaccurate; we do NOT touch lines 276-279 or claim a bug there.)
  2. `Rasterizer.h:287-292`: **CONFIRMED CRITICAL BUG!**
     ```cpp
     bool e00Same = e00_0 == e00_1 == e00_2;
     bool e01Same = e01_0 == e01_1 == e01_2;
     bool e10Same = e10_0 == e10_1 == e10_2;
     bool e11Same = e11_0 == e11_1 == e11_2;
     if (!e00Same || !e01Same || !e10Same || !e11Same)
         PixelShader::template drawBlock<true>(eqn, x, y);
     ```
     In C++, `==` is left-associative, so `a == b == c` parses as `(a == b) == c`, which evaluates to `true` when exactly 1 or 3 edge tests are `true` (and `false` when 0 or 2 are `true`).
     - **Correctness defect (dropped triangles):** A small triangle strictly inside an `8x8` block can have all 4 corners satisfy exactly 1 of the 3 edges (e.g., `(1,1), (3,3), (1,6)` at block `(0,0)` gives corners `(1,0,0), (0,0,1), (0,1,0), (0,1,0)`). All four `eXXSame` values evaluate to `true`, so `drawBlock` is skipped and **all 4 covered pixels are dropped** (0 drawn instead of 4).
     - **Culling defect (wasted work):** An empty block where all 4 corners fail all 3 edges `(0,0,0)` evaluates `(0==0)==0 -> false`, so it is NOT culled. Over 200,000 random triangles (`99,897` front-facing, `2,445,027` blocks), **1,074,724 / 1,168,889 (91.9%)** of empty blocks fail to cull!
- **Minimal clean fix (strictly bug-fix PR branch `fix/block-rasterizer-edge-tests`):**
  Replace `result` + chained equality check with exact separating-edge rejection and full-block acceptance:
  ```cpp
  bool outsideE0 = !e00_0 && !e01_0 && !e10_0 && !e11_0;
  bool outsideE1 = !e00_1 && !e01_1 && !e10_1 && !e11_1;
  bool outsideE2 = !e00_2 && !e01_2 && !e10_2 && !e11_2;

  if (outsideE0 || outsideE1 || outsideE2)
      continue;

  if (e00_all && e01_all && e10_all && e11_all)
  {
      // Fully Covered.
      PixelShader::template drawBlock<false>(eqn, x, y);
  }
  else
  {
      // Partially Covered.
      PixelShader::template drawBlock<true>(eqn, x, y);
  }
  ```
- **Out of scope for this PR:** `drawTriangleAdaptiveTemplate` div-by-zero on horizontal triangles (`Rasterizer.h:422`), OpenMP fork-join overhead, and incremental block stepping (kept separate per `BACKPORT.md` §3).

## 3. Numerical Contract
- **Regime A (Exact integer / boolean logic):**
  - Edge test `edge_test_z(v, tie) = (v > 0) || (v == 0 && tie)`.
  - 3-edge 4-corner block classification (`CLASS_REJECT=0, CLASS_PARTIAL=1, CLASS_FULL=2`).
  - Affine half-plane convexity over `ℤ`: if all 4 corners fail edge `k`, every pixel `(bx+dx, by+dy)` with `0 <= dx, dy <= s` fails edge `k`; if all 4 corners pass all 3 edges, every pixel in the block passes all 3 edges.
  - Note on float parity: `Rasterizer.h` evaluates `e00.init` and `stepX/stepY` in IEEE-754 `float`; the Rattle proof models exact integer/affine half-space classification, not IEEE-754 `float` rounding.

## 4. Execution & Verification Environment
- **Host:** AMD Ryzen 9 7900X3D (12-core / 24-thread), x86-64 Linux, GCC 16.2.1, CMake 4.5.1, Ninja.
- **Build command:** `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2`
- **Sanitizer build:** `-DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra"`
- **Cross-arch:** x86-64 Linux native verified; ARM/WASM not tested (note in PR).
