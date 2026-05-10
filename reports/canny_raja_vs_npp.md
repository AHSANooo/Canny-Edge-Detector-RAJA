# Canny Edge Detector Benchmark Report

## Objective

Compare the RAJA-based Canny edge detector in this repository against NVIDIA's CUDA vision-library implementation of Canny edge detection on Ubuntu with an NVIDIA GeForce GTX 1050.

This report focuses on the practical questions that matter for this project:

- Which implementation is faster on the tested NVIDIA GPU?
- Which implementation is easier to carry across backends?
- Which implementation is better suited for this codebase and report requirements?

## Test Environment

| Item | Value |
| --- | --- |
| Operating system | Ubuntu on Linux |
| Project | Canny Edge Detector (RAJA portability suite) |
| GPU | NVIDIA GeForce GTX 1050 |
| CUDA toolkit | 12.0.140 |
| CUDA architecture used for the build | 61 (Pascal) |
| Main application binary | `build/bin/canny_raja_baseline` |
| NVIDIA comparison binary | `build/npp_canny_benchmark` |
| Input image | `build/div2k_0801.pgm` |
| Input image source | `images/DIV2K_valid_HR/0801.png` converted to grayscale PGM |
| Input resolution | 2040 x 1356 |

The PGM input was generated from the bundled DIV2K PNG so the benchmark uses a real, larger image rather than a tiny smoke test.

## Benchmark Method

The comparison was run with the same source image and a fixed repeat count on both implementations.

| Item | RAJA run | NVIDIA NPP run |
| --- | --- | --- |
| Input image | `build/div2k_0801.pgm` | `build/div2k_0801.pgm` |
| Repeats | 3 | 3 |
| Threshold / tuning parameters | sigma = 2.0, tlow = 0.5, thigh = 0.9 | low = 50, high = 100 |
| Measurement style | End-to-end wall time reported by the application | CUDA event timing around the Canny call |
| Output image | `imagen_serial.pgm` | `npp_imagen_serial.pgm` |

Important interpretation note: the two implementations are not identical algorithms at the source level. The RAJA version is the project's own pipeline, while the NVIDIA run uses `nppiFilterCannyBorder_8u_C1R` from NPP. This means the comparison is best read as a practical performance and portability comparison, not as a pixel-for-pixel validation of two identical code paths.

## Overall Runtime

| Implementation | Average runtime | Result |
| --- | ---: | --- |
| RAJA | 740.590 ms | Slower on this benchmark |
| NVIDIA NPP | 2.635424 ms | Faster on this benchmark |

Measured speedup in favor of NPP:

$$
\frac{740.590}{2.635424} \approx 281.01\times
$$

So, on this GTX 1050 run, NVIDIA NPP was about 281x faster than the RAJA implementation for the tested image and parameter set.

## RAJA Stage Breakdown

The RAJA application prints stage timings, which are useful for understanding where time is spent in the pipeline. The values below come from the representative run recorded in `reports/raja_runs.log`.

| Stage | Time | Share of total |
| --- | ---: | ---: |
| Gaussian_Smooth | 0.065879 s | 7.88% |
| Derivate_x_y | 0.0032349 s | 0.39% |
| Magnitude_x_y | 0.0054491 s | 0.65% |
| Non_Max_Supp | 0.02266 s | 2.71% |
| Apply_Hysteresis | 0.72057 s | 86.16% |

The RAJA pipeline is dominated by hysteresis in this measurement, which is where most optimization effort would matter if the project goal were pure RAJA speedup rather than portability.

## Perspective Analysis

| Perspective | Better choice | Why |
| --- | --- | --- |
| Raw throughput on NVIDIA GPU | NVIDIA NPP | It delivered the lowest runtime on the tested GTX 1050. |
| Portability across backends | RAJA | The same codebase is built around RAJA, Chai, and Umpire abstractions. |
| Ease of adapting the pipeline | RAJA | The project can change memory strategy and kernel structure directly. |
| Dependency simplicity for NVIDIA-only work | NVIDIA NPP | It is a vendor library built for CUDA targets. |
| Fit for a performance-portability report | RAJA | It matches the project's stated portability goal. |
| Best choice if only CUDA speed matters | NVIDIA NPP | It is the clear winner on the measured NVIDIA hardware. |

## Conclusion

For this project, the better engineering choice is RAJA if the goal is portability, maintainability, and backend flexibility. NVIDIA NPP is the better choice if the goal is maximum performance on NVIDIA GPUs with minimal concern for portability.

For the measured benchmark on the GTX 1050, NVIDIA NPP was the faster implementation by a large margin.

## Reproducible Commands

If you want to reproduce the exact final benchmark used for this report:

1. Rebuild the PGM input from the bundled DIV2K PNG if needed:

```bash
/usr/bin/python3 - <<'PY'
from pathlib import Path
from PIL import Image

src = Path('images/DIV2K_valid_HR/0801.png')
dst = Path('build/div2k_0801.pgm')
img = Image.open(src).convert('L')
img.save(dst)
print(dst)
print(img.size)
PY
```

2. Run the comparison:

```bash
./scripts/compare_canny_raja_vs_npp.sh build/div2k_0801.pgm 2.0 0.5 0.9 3 50 100
```

3. Review the generated outputs:

- `reports/canny_raja_vs_npp.md`
- `reports/raja_runs.log`
- `reports/npp_run.log`
- `imagen_serial.pgm`
- `npp_imagen_serial.pgm`

## Final Answer

On the tested GTX 1050 and this large DIV2K image, NVIDIA NPP is faster in raw runtime, while RAJA is better for portability and codebase flexibility.