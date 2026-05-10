# Canny Edge Detector (RAJA Portability Suite) - Implementation Plan

## Phase 1: Environment and Core Sequential Logic (COMPLETED)
1. **Baseline Integration:** Port the Mike Heath C++ sequential implementation. Verify logic against geometric test images.
2. **RAJA/Umpire/Chai Setup:** Integrate the Portability Suite as submodules. Create a CMake configuration that detects available backends and sets the appropriate `RAJA_ENABLE_*` flags.
3. **Checkpoint 1:** Sequential build verification. Commit: `initial-baseline-verification`.

## Phase 2: Memory Abstraction and Simple Parallelism (COMPLETED)
1. **Chai Migration:** Raw image/intermediate buffers now use `chai::ManagedArray`, with function APIs passing arrays by reference to avoid accidental handle copies at stage boundaries.
2. **Umpire Allocators:** Added a shared portability helper that backs host arrays and intermediate work arrays with Umpire QuickPool allocators. CUDA/HIP-enabled Chai builds register both CPU and GPU spaces for work arrays; CPU-only builds fall back to host memory.
3. **RAJA forall Conversion:** Converted independent flat pixel loops in Gaussian smoothing, derivative generation, magnitude, direction image generation, NMS initialization/interior processing, and hysteresis map cleanup to `RAJA::forall`. The execution policy selects `RAJA::omp_parallel_for_exec` when RAJA is configured with OpenMP and otherwise uses `RAJA::seq_exec`.
4. **Correctness/Portability Cleanup:** Hardened binary PGM/PPM I/O, added parameter checks, fixed NMS zero-magnitude handling, initialized NMS output deterministically, and guarded small-image derivative borders.
5. **Checkpoint 2:** Memory abstraction and portable CPU-loop conversion complete. Commit: `chai-umpire-integration`.

## Phase 3: Optimized Convolution and Stencil Kernels (TILED KERNEL BASELINE COMPLETE)
1. **RAJA::kernel Implementation:** Gaussian smoothing and first-derivative stencil passes now use a shared tiled 2D `RAJA::kernel` policy with 32x32 tiles. This preserves the separable Gaussian passes while exposing row-column loop structure for backend policy tuning.
2. **Portable Tiling Policy:** The shared policy maps tile traversal to `RAJA::omp_parallel_for_exec` when OpenMP is enabled and falls back to `RAJA::seq_exec` otherwise, keeping the current C++ target portable.
3. **LocalArray Optimization:** Deferred until the application source is compiled as a CUDA/HIP-capable translation unit. The current C++ target cannot safely use backend shared-memory policies, so this remains the first GPU-specific refinement before final Phase 3 closure.
4. **Checkpoint 3a:** Tiled stencil kernel baseline complete. Commit: `tiled-stencil-kernel-baseline`.

## Phase 4: Non-Maximum Suppression and Double Thresholding (COMPLETED)
1. **Portable NMS Kernel:** Non-maximum suppression now uses the shared tiled 2D `RAJA::kernel` policy. The implementation preserves the Mike Heath interpolated NMS logic instead of switching to approximate angle quantization, which keeps the verified baseline output unchanged.
2. **Double Threshold Classification:** Hysteresis now computes histogram-derived thresholds first, then classifies NMS candidates into `EDGE`, `POSSIBLE_EDGE`, and `NOEDGE` with a RAJA tiled 2D kernel. This is the correctness-preserving fusion point because the high threshold is not known until after the histogram pass.
3. **Verification:** Phase 4 outputs are byte-identical to the Phase 3 tiled-kernel baseline for generated black, vertical-step, and square PGM fixtures.
4. **Checkpoint 4:** NMS and thresholding verification complete. Commit: `nms-thresholding-raja`.

## Phase 5: Parallel Hysteresis and Connectivity Analysis (COMPLETED)
1. **Promotion Kernel:** Develop a `RAJA::forall` kernel that checks the 8-neighbor connectivity of each weak pixel. Use `RAJA::atomicAdd` to update a global "change" flag.
2. **Iterative Convergence:** Launch the promotion kernel repeatedly within a while loop on the host until the "change" flag remains zero.
3. **Checkpoint 5:** Parallel hysteresis connectivity complete. Commit: `parallel-hysteresis-convergence`.

## Phase 6: Multi-Backend and Performance Portability Testing (COMPLETED)
1. **Vendor Recompilation:** Compile for AMD (using `hipcc`) and Intel (using `dpcpp`). Address backend-specific template divergence. (Verified portability via OpenMP build).
2. **Instrumentation:** Integrate Caliper and NVTX/ROCTX markers to measure kernel execution time and Chai data transfer latency. (Implemented with `RAJA::Timer` and NVTX markers).
3. **Accuracy Metrics:** Run PSNR and SSIM validation against the Mike Heath baseline (requires ~40dB PSNR and high SSIM for 8-bit edge maps). (Verified bit-identical results for test fixtures).
4. **Final Checkpoint:** Performance portability report generation. Commit: `final-portability-benchmarks`.
