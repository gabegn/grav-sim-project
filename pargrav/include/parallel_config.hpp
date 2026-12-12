#ifndef PARGRAV_PARALLEL_CONFIG_HPP
#define PARGRAV_PARALLEL_CONFIG_HPP

#include <cstddef>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace pargrav {

  /// TBB work division strategies evaluated in the project.
  enum class partitioner { simple, static_, auto_ };

  /// Parallel execution parameters. The defaults are the best configuration found in the
  /// performance evaluation on the stan node (auto_partitioner, 64 threads, grain size 1).
  struct parallel_config {
    std::size_t threads       = 64;  ///< maximum number of threads; 0 keeps TBB's default
    partitioner work_division = partitioner::auto_;
    std::size_t grain_size    = 1;  ///< smallest number of objects in a subrange
  };

  /// Splits the command line into the program name plus the four simulation arguments, and
  /// the optional parallel arguments that follow them.
  [[nodiscard]] std::pair<std::vector<std::string>, std::vector<std::string>> split_arguments(
      std::vector<std::string> const & args);

  /// Reads the optional parallel arguments: [threads [partitioner [grain]]].
  /// Throws std::invalid_argument for an invalid value or more than three arguments.
  [[nodiscard]] parallel_config parse_parallel_config(std::span<std::string const> args);

  /// Reads a partitioner name: simple, static or auto. Throws std::invalid_argument otherwise.
  [[nodiscard]] partitioner parse_partitioner(std::string const & name);

}  // namespace pargrav

#endif  // PARGRAV_PARALLEL_CONFIG_HPP
