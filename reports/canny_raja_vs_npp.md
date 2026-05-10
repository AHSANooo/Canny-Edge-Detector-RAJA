# Canny Edge Detector Comparison

Input image: [build/div2k_0801.pgm](build/div2k_0801.pgm)

Benchmark settings:
- RAJA: sigma=2.0, tlow=0.5, thigh=0.9
- NPP: low=50, high=100
- Repeats: 3

## Measured Runtime

| Implementation | Average time | Notes |
| --- | ---: | --- |
| RAJA | 0.942443 s | Portable RAJA/Chai/Umpire implementation, compiled through `nvcc` |
| NVIDIA NPP | 2.631936 ms | CUDA vision primitive |

## Perspective Table

| Perspective | Better choice | Why |
| --- | --- | --- |
| Raw GPU throughput | NVIDIA NPP | Lower average runtime on this machine (2.631936 ms vs 942.443 ms). |
| Portability across backends | RAJA | The same source can be targeted to non-CUDA backends. |
| Dependency footprint | NVIDIA NPP | Uses the CUDA toolkit and NPP directly, with less framework overhead. |
| Algorithm control and customization | RAJA | Easier to change kernels, memory strategy, and stages. |
| Ease of integrating into a larger portable codebase | RAJA | The project already uses RAJA, Chai, and Umpire abstractions. |
| Best fit when you only care about NVIDIA GPU speed | NVIDIA NPP | It is a vendor-optimized CUDA vision primitive. |

## Verdict

For this project, RAJA is the better engineering choice when portability, maintainability, and multi-backend support matter. NVIDIA NPP is the better choice when the goal is maximum CUDA-specific throughput on NVIDIA hardware.

The measured runtime ratio on this machine is 358.11x in favor of NVIDIA NPP for this input and parameter set.

## GPU Build Validation

The application sources are now compiled as CUDA translation units in the generated build files. The build uses `/usr/bin/nvcc` for [src/main.cpp](src/main.cpp), [src/pgm_io.cpp](src/pgm_io.cpp), [src/gaussian.cpp](src/gaussian.cpp), [src/derivative.cpp](src/derivative.cpp), [src/nms.cpp](src/nms.cpp), and [src/hysteresis.cpp](src/hysteresis.cpp).

## Reproducible Commands

Build and compare:

```bash
./scripts/compare_canny_raja_vs_npp.sh build/div2k_0801.pgm 2.0 0.5 0.9 3 50 100
```

Outputs:
- [reports/canny_raja_vs_npp.md](reports/canny_raja_vs_npp.md)
- [reports/raja_runs.log](reports/raja_runs.log)
- [reports/npp_run.log](reports/npp_run.log)
- `npp_imagen_serial.pgm`
