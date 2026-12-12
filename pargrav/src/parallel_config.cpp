#include "parallel_config.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <format>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <system_error>

namespace pargrav {

  namespace {

    /// Program name plus the four simulation arguments.
    constexpr std::size_t simulation_argument_count = 5;
    /// threads, partitioner and grain size.
    constexpr std::size_t max_parallel_arguments = 3;

    /// Converts a whole string into a positive integer.
    std::size_t parse_positive(std::string const & name, std::string const & text) {
      std::size_t value        = 0;
      auto const * const first = std::to_address(text.begin());
      auto const * const last  = std::to_address(text.end());
      auto const [ptr, ec]     = std::from_chars(first, last, value);
      if (ec != std::errc{} or ptr != last or value == 0) {
        throw std::invalid_argument{std::format("Invalid value for {}: {}", name, text)};
      }
      return value;
    }

  }  // namespace

  std::pair<std::vector<std::string>, std::vector<std::string>> split_arguments(
      std::vector<std::string> const & args) {
    auto const split =
        std::next(args.begin(),
                  static_cast<std::ptrdiff_t>(std::min(args.size(), simulation_argument_count)));
    return {
      std::vector<std::string>{args.begin(),      split},
      std::vector<std::string>{       split, args.end()}
    };
  }

  partitioner parse_partitioner(std::string const & name) {
    if (name == "simple") { return partitioner::simple; }
    if (name == "static") { return partitioner::static_; }
    if (name == "auto") { return partitioner::auto_; }
    throw std::invalid_argument{
      std::format("Invalid partitioner: {} (expected simple, static or auto)", name)};
  }

  parallel_config parse_parallel_config(std::span<std::string const> args) {
    if (args.size() > max_parallel_arguments) {
      throw std::invalid_argument{
        std::format("Too many arguments: expected at most {} optional arguments "
                    "<threads> <partitioner> <grain>",
                    max_parallel_arguments)};
    }
    parallel_config config;
    if (not args.empty()) { config.threads = parse_positive("threads", args.front()); }
    if (args.size() > 1) { config.work_division = parse_partitioner(args.subspan(1).front()); }
    if (args.size() > 2) { config.grain_size = parse_positive("grain", args.back()); }
    return config;
  }

}  // namespace pargrav
