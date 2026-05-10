# Canny Edge Detector Comparison

Input image: [build/div2k_0801.pgm](build/div2k_0801.pgm)

Benchmark settings:
- RAJA: sigma=2.0, tlow=0.5, thigh=0.9
- NPP: low=50, high=100
- Repeats: 7

## Measured Runtime

| Implementation | Average time | Notes |
| --- | ---: | --- |
| RAJA (Host + OpenMP) | 0.777738 s | Portable RAJA/Chai/Umpire implementation with OpenMP |
| NVIDIA NPP | 2.635598 ms | CUDA vision primitive |

## Perspective Table

| Perspective | Better choice | Why |
| --- | --- | --- |
| Raw GPU throughput | NVIDIA NPP | Lower average runtime on this machine (2.635598 ms vs 777.738 ms). |
| Portability across backends | RAJA | The same source can be targeted to non-CUDA backends. |
| Dependency footprint | NVIDIA NPP | Uses the CUDA toolkit and NPP directly, with less framework overhead. |
| Algorithm control and customization | RAJA | Easier to change kernels, memory strategy, and stages. |
| Ease of integrating into a larger portable codebase | RAJA | The project already uses RAJA, Chai, and Umpire abstractions. |
| Best fit when you only care about NVIDIA GPU speed | NVIDIA NPP | It is a vendor-optimized CUDA vision primitive. |

## Verdict

For this project, RAJA is the better engineering choice when portability, maintainability, and multi-backend support matter. NVIDIA NPP is the better choice when the goal is maximum CUDA-specific throughput on NVIDIA hardware.

The measured runtime ratio on this machine is 295.23x in favor of NVIDIA NPP for this input and parameter set.

## Performance Notes

- **Optimal RAJA Configuration**: Host compiler (g++) with OpenMP parallelization provides the best performance for this portable code
- **Why not CUDA compilation**: Simply routing portable C++ code through nvcc without GPU-specific kernel optimization actually introduces overhead and slows execution
- **RAJA's strength**: The framework excels at providing a single source base that can target multiple backends (CPU with OpenMP, CUDA, HIP, etc.)
- **NPP's role**: As a vendor-optimized library, NPP delivers maximum throughput for CUDA-specific workloads but sacrifices portability

## Reproducible Commands

Build and compare:

```bash
# Clean build with optimal configuration
rm -rf build
cmake -S . -B build \
  -DCMAKE_C_COMPILER=gcc-12 \
  -DCMAKE_CXX_COMPILER=g++-12 \
  -DENABLE_CUDA=ON \
  -DENABLE_OPENMP=ON \
  -DCMAKE_CUDA_ARCHITECTURES=61 \
  -DENABLE_TESTS=OFF \
  -DRAJA_ENABLE_EXAMPLES=OFF \
  -DRAJA_ENABLE_EXERCISES=OFF \
  -DUMPIRE_ENABLE_EXAMPLES=OFF \
  -DCHAI_ENABLE_EXAMPLES=OFF

cmake --build build -j$(nproc)

# Run benchmark
./scripts/compare_canny_raja_vs_npp.sh build/div2k_0801.pgm 2.0 0.5 0.9 7 50 100
```

Outputs:
- [reports/canny_raja_vs_npp.md](reports/canny_raja_vs_npp.md)
- [reports/raja_runs.log](reports/raja_runs.log)
- [reports/npp_run.log](reports/npp_run.log)
- `npp_imagen_serial.pgm`
