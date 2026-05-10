# Canny Edge Detector (RAJA Portability Suite) - Implementation Plan

## Phase 1: Environment and Core Sequential Logic (COMPLETED)
1. **Baseline Integration:** Port the Mike Heath C++ sequential implementation. Verify logic against geometric test images.
2. **RAJA/Umpire/Chai Setup:** Integrate the Portability Suite as submodules. Create a CMake configuration that detects available backends and sets the appropriate `RAJA_ENABLE_*` flags.
3. **Checkpoint 1:** Sequential build verification. Commit: `initial-baseline-verification`.

## Phase 2: Memory Abstraction and Simple Parallelism
1. **Chai Migration:** Replace raw C-style pointers with `chai::ManagedArray`. This abstraction automates data copies during multi-stage execution.
2. **Umpire Allocators:** Define memory resources using Umpire. Use host memory for image loading and device memory for intermediate gradient maps.
3. **RAJA forall Conversion:** Transform simple stages (e.g., Grayscale conversion, if any, or flat loops) into `RAJA::forall` loops. Test with `RAJA::seq_exec` and `RAJA::omp_parallel_for_exec`.
4. **Checkpoint 2:** Memory abstraction and CPU parallelism complete. Commit: `chai-umpire-integration`.

## Phase 3: Optimized Convolution and Stencil Kernels
1. **RAJA::kernel Implementation:** Use `RAJA::kernel` to express nested row-column iteration for Gaussian Smoothing and Sobel Gradient calculation. Apply the `RAJA::statement::Tile` policy for block sizes (e.g., 16x16 or 32x32).
2. **LocalArray Optimization:** Within the convolution kernel, use `RAJA::LocalArray` to stage the image tile into shared memory. Ensure halos are correctly loaded.
3. **Checkpoint 3:** Optimized convolution stages complete. Commit: `tiled-convolution-kernels`.

## Phase 4: Non-Maximum Suppression and Double Thresholding
1. **Angle Quantization:** Implement the quantization logic inside a RAJA lambda to streamline for GPU SIMT execution, minimizing branch divergence.
2. **Fusing Thresholding:** Fuse double-thresholding categorization into the NMS kernel to reduce global memory traffic (Strong/Weak/Suppressed categories).
3. **Checkpoint 4:** NMS and Thresholding verification. Commit: `nms-thresholding-fused`.

## Phase 5: Parallel Hysteresis and Connectivity Analysis
1. **Promotion Kernel:** Develop a `RAJA::forall` kernel that checks the 8-neighbor connectivity of each weak pixel. Use `RAJA::atomicAdd` to update a global "change" flag.
2. **Iterative Convergence:** Launch the promotion kernel repeatedly within a while loop on the host until the "change" flag remains zero.
3. **Checkpoint 5:** Parallel hysteresis connectivity complete. Commit: `parallel-hysteresis-convergence`.

## Phase 6: Multi-Backend and Performance Portability Testing
1. **Vendor Recompilation:** Compile for AMD (using `hipcc`) and Intel (using `dpcpp`). Address backend-specific template divergence.
2. **Instrumentation:** Integrate Caliper and NVTX/ROCTX markers to measure kernel execution time and Chai data transfer latency.
3. **Accuracy Metrics:** Run PSNR and SSIM validation against the Mike Heath baseline (requires ~40dB PSNR and high SSIM for 8-bit edge maps).
4. **Final Checkpoint:** Performance portability report generation. Commit: `final-portability-benchmarks`.
