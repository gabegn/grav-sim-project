#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C

cd "$(dirname "$0")/.."
root=$(pwd)
input="${INPUT1000:-${root}/ftest/official_1k/input.txt}"
build="${root}/out/build/default/pargrav/Release/pargrav"
results="${root}/evaluation/pargrav-results.csv"
repetitions="${REPETITIONS:-5}"
iterations="${ITERATIONS:-500}"
grains="${GRAINS:-1 16 64 256}"

if [[ ! -x "${build}" ]]; then
  echo "Build pargrav first" >&2
  exit 1
fi
if [[ ! -f "${input}" ]]; then
  echo "Input file not found: ${input}" >&2
  exit 1
fi

work=$(mktemp -d)
trap 'rm -rf "${work}"' EXIT
mkdir -p "${work}/input"
cp "${input}" "${work}/input/input.txt"

if [[ ! -f "${results}" ]]; then
  echo "partitioner,threads,grain,repetition,seconds,energy_pkg_j,energy_cores_j" > "${results}"
fi

for partitioner in simple static auto; do
  for threads in 1 2 4 8 16 32 64 128 256; do
    for grain in ${grains}; do
      for repetition in $(seq 1 "${repetitions}"); do
        (cd "${work}" && perf stat -x, -a -o "${work}/perf.csv" \
          -e duration_time,power/energy-pkg/,power/energy-cores/ \
          "${build}" "${iterations}" 1000 1000 0.25 \
          "${threads}" "${partitioner}" "${grain}" > /dev/null)
        seconds=$(awk -F, '$3 == "duration_time" { printf "%.6f", $1 / 1e9 }' "${work}/perf.csv")
        pkg=$(awk -F, '$3 == "power/energy-pkg/" { print $1 }' "${work}/perf.csv")
        cores=$(awk -F, '$3 == "power/energy-cores/" { print $1 }' "${work}/perf.csv")
        echo "${partitioner},${threads},${grain},${repetition},${seconds},${pkg},${cores}" \
          | tee -a "${results}"
      done
    done
  done
done
