# Flow Ledger: `alibaba/MNN` (`MNNExp`)

## Step 1: Audit, probe, and baseline
- Upstream commit: `2343666` (`master`)
- Effective license: Apache-2.0 (root + target file)
- AI policy: Welcome (`CONTRIBUTING.md:57-63`)
- Build note: GCC 16.2.1 requires `-DCMAKE_CXX_EXTENSIONS=OFF` due to `-D__STRICT_ANSI__` at `CMakeLists.txt:443`.
- Shipped flag finding: `CMakeLists.txt:690` sets `-fstrict-aliasing` for C++ on non-MSVC builds.
- Compiler warning check (`-Wstrict-aliasing=2` on unmodified `CommonOptFunction.cpp`):
  - `CommonOptFunction.cpp:3254:40: warning: dereferencing type-punned pointer will break strict-aliasing rules [-Wstrict-aliasing]`
- Red-on-upstream test via real unmodified `libMNN.so` + `libMNN_Express.so` (`MNN::Express::_Exp` on 9 identical floats):
  - `x=-87.00  out[0]=1.64581215e-38 (0x00b3368c)  out[8]=1.64580599e-38 (0x00b33660)  diff=-44 ULP`
  - `x= -0.69  out[0]=5.01576126e-01 (0x3f00674b)  out[8]=5.01576066e-01 (0x3f00674a)  diff=-1 ULP`
  - `x= -0.50  out[0]=6.06530786e-01 (0x3f1b459a)  out[8]=6.06530666e-01 (0x3f1b4598)  diff=-2 ULP`
  - `x=  0.50  out[0]=1.64872122e+00 (0x3fd3094c)  out[8]=1.64872098e+00 (0x3fd3094a)  diff=-2 ULP`
  - `x=  0.69  out[0]=1.99371541e+00 (0x3fff3211)  out[8]=1.99371517e+00 (0x3fff320f)  diff=-2 ULP`
  - `x=  1.00  out[0]=2.71828246e+00 (0x402df857)  out[8]=2.71828246e+00 (0x402df857)  diff=0 ULP`
  - `x= 87.00  out[0]=6.07602832e+37 (0x7e36d805)  out[8]=6.07604860e+37 (0x7e36d82d)  diff=40 ULP`
  - `EXIT=1`

## Step 2: Rattle proofs (`rattle_opt/`)
- Crates proved (`#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, **0 axioms**, **0 `unsafe` blocks**):
  - `//base:mnn_base` (`mnn_pow2i_f32`, `mnn_exp_poly5_f32`, `mnn_exp_elem_f32`, `mnn_exp_batch_base`)
  - `//opt:mnn_opt` (`mnn_pow2i_f32x8`, `mnn_exp_c8_f32x8`, `mnn_exp_batch_opt`)
  - `//:mnn_bridge` + `//:libmnn_rattle.so` (`mnn_exp_base_ffi`, `mnn_exp_opt_ffi`)
- Reuse: `@rattle_dsp_proofs//dsp_core` (`add32`, `sub32`, `mul32`, `load_f32x8`, `store_f32x8`, `Canon`, `SimdLanes`) and `@rattle_dsp_proofs//math_f32/exp_tanh:kokkos_simd_exp_tanh` (`pow2i_spec`, `f32_to_i32_bits`, `inv_ln2_32`, `magic_f32`, `magic_i32`, `one32`, `IsReduceSafe`).
- `dup_scan.py --min 2 --extra rattle_opt`: **0 duplicates**.
- `bazel test --nocache_test_results //base/... //opt/...`: **2/2 PASSED** (`//base:mnn_base_test`, `//opt:mnn_opt_test`).
- Planted-bug check (Rattle): changed `splat(127)` to `splat(126)` in `opt/src/lib.rt` -> `bazel build //opt:mnn_opt` failed (`expected replicate 8 (pos 127), got replicate 8 (pos 126)`), restored and rebuilt green.
- `objdump -d bazel-bin/libmnn_rattle.so`: AVX2 `vaddps`/`ymm` instructions, `0` `ud2` traps in hot loops (only `_overflow` and `_panic` stubs).
- Direct C++ FFI parity (`rattle_opt/harness/test_rattle_ffi.cpp`): `N=174008: base_vs_opt_diff=0 avx_vs_opt_diff=0` and lengths `0..25` all 0 ULP, 0 diff.

## Step 3: Native backport & verification
- Status: in progress
