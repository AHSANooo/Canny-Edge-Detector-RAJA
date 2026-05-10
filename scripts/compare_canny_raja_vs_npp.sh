#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
input_image="${1:-$root_dir/build/phase_checks/vertical_step.pgm}"
raja_sigma="${2:-2.0}"
raja_tlow="${3:-0.5}"
raja_thigh="${4:-0.9}"
runs="${5:-10}"
npp_low="${6:-50}"
npp_high="${7:-100}"

raja_bin="$root_dir/build/bin/canny_raja_baseline"
npp_src="$root_dir/scripts/npp_canny_benchmark.cu"
npp_bin="$root_dir/build/npp_canny_benchmark"
report_dir="$root_dir/reports"
report_file="$report_dir/canny_raja_vs_npp.md"
raja_log="$report_dir/raja_runs.log"
npp_log="$report_dir/npp_run.log"

if [[ ! -f "$input_image" ]]; then
  echo "Input image not found: $input_image" >&2
  exit 1
fi

if [[ ! -x "$raja_bin" ]]; then
  echo "RAJA binary not found: $raja_bin" >&2
  exit 1
fi

mkdir -p "$report_dir"

if [[ ! -x "$npp_bin" || "$npp_src" -nt "$npp_bin" ]]; then
  nvcc -O3 -std=c++17 -I"$root_dir/include" "$npp_src" -o "$npp_bin" \
    -lnppif -lnppc -lnppial -lnppig -lnppim -lnppisu -lnppitc -lnpps -lcudart
fi

raja_times="$report_dir/raja_times.txt"
: > "$raja_times"
for _ in $(seq 1 "$runs"); do
  "$raja_bin" "$input_image" "$raja_sigma" "$raja_tlow" "$raja_thigh" | tee "$raja_log" >/dev/null
  awk '/Tiempo total del programa:/ {print $5; exit}' "$raja_log" >> "$raja_times"
done

raja_avg_sec="$(awk '{sum += $1} END {if (NR > 0) printf "%.6f", sum / NR; else printf "0.000000"}' "$raja_times")"
npp_summary="$("$npp_bin" "$input_image" "$npp_low" "$npp_high" "$runs" | tee "$npp_log")"
npp_avg_ms="$(printf '%s\n' "$npp_summary" | sed -n 's/^NPP average_ms=\([0-9.]*\).*/\1/p')"

if [[ -z "$npp_avg_ms" ]]; then
  echo "Failed to parse NPP benchmark output." >&2
  exit 1
fi

raja_avg_ms="$(awk -v sec="$raja_avg_sec" 'BEGIN { printf "%.6f", sec * 1000.0 }')"

raja_speedup_vs_npp="$(awk -v r="$raja_avg_ms" -v n="$npp_avg_ms" 'BEGIN { if (n > 0) printf "%.2f", r / n; else printf "0.00" }')"
winner_runtime="NPP"
if awk -v r="$raja_avg_ms" -v n="$npp_avg_ms" 'BEGIN { exit !(r < n) }'; then
  winner_runtime="RAJA"
fi

cat > "$report_file" <<EOF
# Canny Edge Detector Comparison

Input image: [${input_image#$root_dir/}](${input_image#$root_dir/})

Benchmark settings:
- RAJA: sigma=${raja_sigma}, tlow=${raja_tlow}, thigh=${raja_thigh}
- NPP: low=${npp_low}, high=${npp_high}
- Repeats: ${runs}

## Measured Runtime

| Implementation | Average time | Notes |
| --- | ---: | --- |
| RAJA | ${raja_avg_sec} s | Portable RAJA/Chai/Umpire implementation |
| NVIDIA NPP | ${npp_avg_ms} ms | CUDA vision primitive |

## Perspective Table

| Perspective | Better choice | Why |
| --- | --- | --- |
| Raw GPU throughput | ${winner_runtime} | Lower average runtime on this machine (${raja_avg_ms} ms vs ${npp_avg_ms} ms). |
| Portability across backends | RAJA | The same source can be targeted to non-CUDA backends. |
| Dependency footprint | NVIDIA NPP | Uses the CUDA toolkit and NPP directly, with less framework overhead. |
| Algorithm control and customization | RAJA | Easier to change kernels, memory strategy, and stages. |
| Ease of integrating into a larger portable codebase | RAJA | The project already uses RAJA, Chai, and Umpire abstractions. |
| Best fit when you only care about NVIDIA GPU speed | NVIDIA NPP | It is a vendor-optimized CUDA vision primitive. |

## Verdict

For this project, RAJA is the better engineering choice when portability, maintainability, and multi-backend support matter. NVIDIA NPP is the better choice when the goal is maximum CUDA-specific throughput on NVIDIA hardware.

The measured runtime ratio on this machine is ${raja_speedup_vs_npp}x in favor of ${winner_runtime} for this input and parameter set.

## Reproducible Commands

Build and compare:

```bash
./scripts/compare_canny_raja_vs_npp.sh ${input_image#$root_dir/} ${raja_sigma} ${raja_tlow} ${raja_thigh} ${runs} ${npp_low} ${npp_high}
```

Outputs:
- [reports/canny_raja_vs_npp.md](reports/canny_raja_vs_npp.md)
- [reports/raja_runs.log](reports/raja_runs.log)
- [reports/npp_run.log](reports/npp_run.log)
- `npp_imagen_serial.pgm`
EOF

echo "Wrote $report_file"