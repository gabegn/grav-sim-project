#include "parallel_config.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

TEST(test_parallel_config, split_simulation_arguments_only) {
  std::vector<std::string> const args{"pargrav", "10", "100", "50", "0.25"};
  auto const [simulation, parallel] = pargrav::split_arguments(args);
  EXPECT_EQ(simulation, args);
  EXPECT_TRUE(parallel.empty());
}

TEST(test_parallel_config, split_with_parallel_arguments) {
  std::vector<std::string> const args{"pargrav", "10", "100", "50", "0.25", "8", "auto", "16"};
  auto const [simulation, parallel] = pargrav::split_arguments(args);
  EXPECT_EQ(simulation.size(), 5U);
  std::vector<std::string> const expected{"8", "auto", "16"};
  EXPECT_EQ(parallel, expected);
}

TEST(test_parallel_config, split_too_few_arguments) {
  std::vector<std::string> const args{"pargrav", "10", "100"};
  auto const [simulation, parallel] = pargrav::split_arguments(args);
  EXPECT_EQ(simulation, args);
  EXPECT_TRUE(parallel.empty());
}

TEST(test_parallel_config, defaults_without_arguments) {
  pargrav::parallel_config const config = pargrav::parse_parallel_config({});
  pargrav::parallel_config const defaults;
  EXPECT_EQ(config.threads, defaults.threads);
  EXPECT_EQ(config.work_division, defaults.work_division);
  EXPECT_EQ(config.grain_size, defaults.grain_size);
}

TEST(test_parallel_config, threads_only) {
  std::vector<std::string> const args{"16"};
  pargrav::parallel_config const config = pargrav::parse_parallel_config(args);
  EXPECT_EQ(config.threads, 16U);
  EXPECT_EQ(config.work_division, pargrav::parallel_config{}.work_division);
}

TEST(test_parallel_config, all_arguments) {
  std::vector<std::string> const args{"4", "static", "32"};
  pargrav::parallel_config const config = pargrav::parse_parallel_config(args);
  EXPECT_EQ(config.threads, 4U);
  EXPECT_EQ(config.work_division, pargrav::partitioner::static_);
  EXPECT_EQ(config.grain_size, 32U);
}

TEST(test_parallel_config, invalid_threads) {
  for (std::string const value : {"0", "-2", "abc", "4x", ""}) {
    std::vector<std::string> const args{value};
    EXPECT_THROW(static_cast<void>(pargrav::parse_parallel_config(args)), std::invalid_argument)
        << value;
  }
}

TEST(test_parallel_config, invalid_grain) {
  std::vector<std::string> const args{"4", "auto", "0"};
  EXPECT_THROW(static_cast<void>(pargrav::parse_parallel_config(args)), std::invalid_argument);
}

TEST(test_parallel_config, too_many_arguments) {
  std::vector<std::string> const args{"4", "auto", "8", "extra"};
  EXPECT_THROW(static_cast<void>(pargrav::parse_parallel_config(args)), std::invalid_argument);
}

TEST(test_parallel_config, parse_each_partitioner) {
  EXPECT_EQ(pargrav::parse_partitioner("simple"), pargrav::partitioner::simple);
  EXPECT_EQ(pargrav::parse_partitioner("static"), pargrav::partitioner::static_);
  EXPECT_EQ(pargrav::parse_partitioner("auto"), pargrav::partitioner::auto_);
}

TEST(test_parallel_config, invalid_partitioner) {
  EXPECT_THROW(static_cast<void>(pargrav::parse_partitioner("affinity")), std::invalid_argument);
  EXPECT_THROW(static_cast<void>(pargrav::parse_partitioner("")), std::invalid_argument);
}
