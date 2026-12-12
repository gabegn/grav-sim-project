#!/bin/bash
# One SLURM job of the pargrav evaluation, alone on the stan node. It measures the configurations
# of evaluation/pargrav/configs.txt that are not in results.csv yet, as many as fit in the
# 10-minute limit of student jobs; evaluation/pargrav/run_all.sh submits jobs until all are done.
# Each line of configs.txt is: workload partitioner threads grain repetition
# (workload 1k = 1000 objects x 500 iterations, 10k = 10000 objects x 100 iterations; threads
# "default" runs pargrav without parallel arguments, i.e. with its default configuration).
#SBATCH --job-name=pargrav-eval
#SBATCH --partition=stan
#SBATCH --nodes=1
#SBATCH --exclusive
#SBATCH --time=00:10:00
#SBATCH --output=evaluation/pargrav/logs/job-%j.log

set -euo pipefail
export LC_ALL=C  # decimal points instead of commas in perf output

root=$(pwd)
here="${root}/evaluation/pargrav"
configs="${here}/configs.txt"
results="${here}/results.csv"
pargrav="${root}/out/build/default/pargrav/Release/pargrav"
input1k="${root}/ftest/official_1k/input.txt"
input10k="${INPUT10K:-${HOME}/inputs/input10K.txt}"
budget="${BUDGET:-540}"  # seconds of measurements per job, to finish within 10 minutes

for file in "${pargrav}" "${input1k}" "${input10k}" "${configs}"; do
  if [[ ! -e "${file}" ]]; then
    echo "Missing: ${file}" >&2
    exit 1
  fi
done

# Energy counters available on this node (the columns stay empty for missing ones). The list is
# read into a variable first: piping perf list into grep -q would fail under pipefail
available=$(perf list 2> /dev/null || true)
events="duration_time"
for counter in power/energy-pkg/ power/energy-ram/; do
  if grep -qF "${counter}" <<< "${available}"; then events="${events},${counter}"; fi
done
echo "Node $(hostname): $(lscpu | grep 'Model name' | sed 's/.*: *//'), $(nproc) logical CPUs"
echo "perf events: ${events}"
if [[ ! -f "${results}" ]]; then
  echo "workload,partitioner,threads,grain,repetition,seconds,energy_pkg_j,energy_ram_j" > "${results}"
fi

work=$(mktemp -d)
trap 'rm -rf "${work}"' EXIT
mkdir -p "${work}/input"

start=${SECONDS}
last_run=0
while read -r workload partitioner threads grain repetition; do
  key="${workload},${partitioner},${threads},${grain},${repetition},"
  if grep -qF "${key}" "${results}"; then continue; fi
  # Stop before a run that would not fit in what is left of the time budget
  if (( SECONDS - start + (last_run * 3) / 2 > budget )); then
    echo "Time budget used; the next job continues"
    break
  fi
  case "${workload}" in
    1k) cp "${input1k}" "${work}/input/input.txt"; simulation_args=(500 1000 1000 0.25) ;;
    10k) cp "${input10k}" "${work}/input/input.txt"; simulation_args=(100 1000 1000 0.25) ;;
    *) echo "Unknown workload: ${workload}" >&2; exit 1 ;;
  esac
  parallel_args=()
  if [[ "${threads}" != "default" ]]; then parallel_args=("${threads}" "${partitioner}" "${grain}"); fi
  run_start=${SECONDS}
  (cd "${work}" && perf stat -x, -a -o "${work}/perf.csv" -e "${events}" \
    "${pargrav}" "${simulation_args[@]}" ${parallel_args[@]+"${parallel_args[@]}"} < /dev/null > /dev/null)
  last_run=$(( SECONDS - run_start + 1 ))
  seconds=$(awk -F, '$3 == "duration_time" { printf "%.6f", $1 / 1e9 }' "${work}/perf.csv")
  pkg=$(awk -F, '$3 == "power/energy-pkg/" { print $1 }' "${work}/perf.csv")
  ram=$(awk -F, '$3 == "power/energy-ram/" { print $1 }' "${work}/perf.csv")
  echo "${key}${seconds},${pkg},${ram}" | tee -a "${results}"
done < "${configs}"
