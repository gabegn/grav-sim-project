#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <config_io.hpp>
#include <enclosure.hpp>
#include <progargs.hpp>

#include <tbb/global_control.h>

#include "parallel_config.hpp"
#include "particle_system.hpp"

int main(int argc, char ** argv) try {
  // Read command line arguments: the four simulation arguments, then the optional
  // parallel arguments [threads [partitioner [grain]]]
  std::span const spnargs{argv, static_cast<std::size_t>(argc)};
  std::vector<std::string> const vecargs{spnargs.begin(), spnargs.end()};
  auto const [simulation_args, parallel_args] = pargrav::split_arguments(vecargs);
  common::program_arguments const progargs{simulation_args};
  pargrav::parallel_config const config = pargrav::parse_parallel_config(parallel_args);

  // Limit the number of threads (64 by default); a limit of 0 would keep TBB's own default
  std::optional<tbb::global_control> thread_limit;
  if (config.threads > 0) {
    thread_limit.emplace(tbb::global_control::max_allowed_parallelism, config.threads);
  }

  // Set up the boundary box and load the particles
  common::enclosure const box{.width = progargs.width(), .height = progargs.height()};
  pargrav::particle_system system{box, common::load_particles("input/input.txt", box), config};

  // Handle overlaps and save the starting state
  system.resolve_collisions();
  system.save("init_config.txt", progargs.time_step());

  // Run the simulation and save the final state
  system.simulate(progargs.num_iterations(), progargs.time_step());
  system.save("final_config.txt", progargs.time_step());

  return EXIT_SUCCESS;

} catch (std::exception const & e) {
  // Error handling: print the message and exit with a failure code
  std::cerr << "pargrav: " << e.what() << '\n';
  return EXIT_FAILURE;

} catch (...) {
  std::cerr << "pargrav: Unknown exception" << '\n';
  return EXIT_FAILURE;
}
