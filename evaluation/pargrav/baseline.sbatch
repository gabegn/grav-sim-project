#!/bin/bash
# Sequential baseline for the pargrav evaluation: runs grav-aos and grav-soa on the stan node with
# the two official use cases, 3 times each, and writes evaluation/pargrav/baseline.csv.
# Run from the project root after building the release version: sbatch evaluation/pargrav/baseline.sbatch
#SBATCH --job-name=pargrav-baseline
#SBATCH --partition=stan
#SBATCH --nodes=1
#SBATCH --exclusive
#SBATCH --time=00:10:00
#SBATCH --output=evaluation/pargrav/logs/baseline-%j.log

set -euo pipefail
export LC_ALL=C  # decimal points instead of commas in perf output

root=$(pwd)
here="${root}/evaluation/pargrav"
results="${here}/baseline.csv"
build="${root}/out/build/default"
input1k="${root}/ftest/official_1k/input.txt"
input10k="${INPUT10K:-${HOME}/inputs/input10K.txt}"

for file in "${build}/aos/Release/grav-aos" "${build}/soa/Release/grav-soa" "${input1k}" "${input10k}"; do
  if [[ ! -e "${file}" ]]; then
    echo "Missing: ${file}" >&2
    exit 1
  fi
done

available=$(perf list 2> /dev/null || true)
events="duration_time"
for counter in power/energy-pkg/ power/energy-ram/; do
  if grep -qF "${counter}" <<< "${available}"; then events="${events},${counter}"; fi
done
echo "Node $(hostname): $(lscpu | grep 'Model name' | sed 's/.*: *//'), $(nproc) logical CPUs"
echo "perf events: ${events}"
echo "version,workload,repetition,seconds,energy_pkg_j,energy_ram_j" > "${results}"

work=$(mktemp -d)
trap 'rm -rf "${work}"' EXIT
mkdir -p "${work}/input"

for workload in 1k 10k; do
  case "${workload}" in
    1k) cp "${input1k}" "${work}/input/input.txt"; simulation_args=(500 1000 1000 0.25) ;;
    10k) cp "${input10k}" "${work}/input/input.txt"; simulation_args=(100 1000 1000 0.25) ;;
  esac
  for version in aos soa; do
    for repetition in 1 2 3; do
      (cd "${work}" && perf stat -x, -a -o "${work}/perf.csv" -e "${events}" \
        "${build}/${version}/Release/grav-${version}" "${simulation_args[@]}" < /dev/null > /dev/null)
      seconds=$(awk -F, '$3 == "duration_time" { printf "%.6f", $1 / 1e9 }' "${work}/perf.csv")
      pkg=$(awk -F, '$3 == "power/energy-pkg/" { print $1 }' "${work}/perf.csv")
      ram=$(awk -F, '$3 == "power/energy-ram/" { print $1 }' "${work}/perf.csv")
      echo "grav-${version},${workload},${repetition},${seconds},${pkg},${ram}" | tee -a "${results}"
    done
  done
done
