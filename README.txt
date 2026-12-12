Gravitational simulation: sequential AOS and SOA versions (project 1) and parallel TBB version (project 2)

Build with G++15 and CMake 4

  CXX=g++-15 cmake --preset default
  cmake --build --preset release

To run:

  Put the input file in input/input.txt, then:

  out/build/default/aos/Release/grav-aos <num_iterations> <width> <height> <time_step>
  out/build/default/soa/Release/grav-soa <num_iterations> <width> <height> <time_step>

  Example: out/build/default/aos/Release/grav-aos 500 1000 1000 0.25

Parallel version (project 2):

  out/build/default/pargrav/Release/pargrav <num_iterations> <width> <height> <time_step> [threads [partitioner [grain]]]

  Example: out/build/default/pargrav/Release/pargrav 500 1000 1000 0.25

  The optional arguments set the maximum number of threads, the TBB work division strategy
  (simple, static or auto) and the grain size. Without them the best configuration found in
  the evaluation (auto_partitioner, 64 threads, grain size 1) is used. pargrav uses the AOS
  layout and gives the same results as grav-aos.

  The output is written to init_config.txt and final_config.txt in the current folder.

Test:

  ./utest.sh    unit tests (builds the project first)
  ./ftest.sh    functional tests (builds the project first)

Performance and energy evaluation of pargrav (avignon, stan node; run from the project folder
after building with the default preset):

  nohup evaluation/pargrav/run_all.sh > evaluation/pargrav/run_all.log 2>&1 &
      submits evaluation/pargrav/job.sbatch until every configuration is measured
      (results in evaluation/pargrav/results.csv)
  sbatch evaluation/pargrav/baseline.sbatch
      sequential baseline: grav-aos and grav-soa (results in evaluation/pargrav/baseline.csv)
  python3 evaluation/pargrav/plot.py
      figures and summary.md from results.csv (needs matplotlib)

  results-no-energy.csv and logs/no-energy are from a first run in which the energy counters
  were not recorded; they are not used in the report.
