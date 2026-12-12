#!/usr/bin/env bash
# Runs the whole pargrav evaluation on the stan node of avignon: it writes the list of
# configurations to measure (configs.txt, once) and keeps submitting job.sbatch until every
# configuration has a line in results.csv. Each job measures what fits in the 10-minute limit
# of student jobs, and at most two jobs are queued at a time (students may queue three).
#
# Configurations: partitioners simple, static and auto; 1 to 256 threads (powers of 2);
# grain sizes 1 to 1024 for the official 10K case (10000 objects, 100 iterations) and 1 to 256
# for the official 1K case (1000 objects, 500 iterations); 3 repetitions each; plus pargrav's
# default configuration.
#
# Usage, from the project folder, after building with the default preset:
#   nohup evaluation/pargrav/run_all.sh > evaluation/pargrav/run_all.log 2>&1 &
# It can be stopped and started again at any time: measured configurations are kept.
set -euo pipefail

cd "$(dirname "$0")/../.."
here="evaluation/pargrav"
configs="${here}/configs.txt"
results="${here}/results.csv"
repetitions="${REPETITIONS:-3}"
max_jobs=60  # safety stop if jobs keep failing without measuring anything
mkdir -p "${here}/logs"

if [[ ! -f "${configs}" ]]; then
  {
    for repetition in $(seq 1 "${repetitions}"); do
      echo "10k default default 0 ${repetition}"
      echo "1k default default 0 ${repetition}"
    done
    for workload in 10k 1k; do
      grains="1 4 16 64 256 1024"
      if [[ "${workload}" == "1k" ]]; then grains="1 16 64 256"; fi
      for partitioner in simple static auto; do
        for threads in 1 2 4 8 16 32 64 128 256; do
          for grain in ${grains}; do
            for repetition in $(seq 1 "${repetitions}"); do
              echo "${workload} ${partitioner} ${threads} ${grain} ${repetition}"
            done
          done
        done
      done
    done
  } > "${configs}"
  echo "Wrote $(wc -l < "${configs}") configurations to ${configs}"
fi

# Number of configurations without a result yet
pending() {
  awk -F'[ ,]' 'NR == FNR { done[$1 "," $2 "," $3 "," $4 "," $5] = 1; next }
                !(($1 "," $2 "," $3 "," $4 "," $5) in done) { n++ }
                END { print n + 0 }' "${results}" "${configs}" 2> /dev/null ||
    wc -l < "${configs}"
}

submitted=0
while (( $(pending) > 0 )); do
  if (( submitted >= max_jobs )); then
    echo "Stopped after ${max_jobs} jobs with $(pending) configurations left: check the logs"
    exit 1
  fi
  queued=$(squeue -h -u "${USER}" -n pargrav-eval | wc -l)
  all_jobs=$(squeue -h -u "${USER}" | wc -l)
  if (( queued < 2 && all_jobs < 3 )); then
    echo "$(date '+%H:%M:%S') $(pending) configurations left; submitting a job"
    sbatch evaluation/pargrav/job.sbatch
    submitted=$((submitted + 1))
  fi
  sleep 30
done
echo "$(date '+%H:%M:%S') All configurations measured: ${results}"
