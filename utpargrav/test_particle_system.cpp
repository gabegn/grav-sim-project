#include "particle_system.hpp"

#include <gtest/gtest.h>

namespace {

  common::particle make_particle(std::size_t id, double mass, common::point position) {
    return {
      .id       = id,
      .mass     = mass,
      .radius   = 1.0,
      .position = position,
      .velocity = {0.0, 0.0},
    };
  }

}  // namespace

TEST(test_pargrav_particle_system, step_uses_parallel_acceleration) {
  pargrav::particle_system system{
    {.width = 100.0, .height = 100.0},
    {make_particle(0, 1.0, {20.0, 50.0}),
     make_particle(1, 1.0e12, {30.0, 50.0})}
  };
  system.step(1.0, {.work_division = pargrav::partitioner::static_, .grain_size = 1});
  EXPECT_NEAR(system.bodies().at(0).acceleration.x, 0.6674, 1e-12);
  EXPECT_DOUBLE_EQ(system.bodies().at(0).acceleration.y, 0.0);
}

TEST(test_pargrav_particle_system, resolves_collisions) {
  pargrav::particle_system system{
    {.width = 100.0, .height = 100.0},
    {make_particle(0, 1.0, {10.0, 50.0}),
     make_particle(1, 2.0, {11.0, 50.0})}
  };
  system.resolve_collisions();
  ASSERT_EQ(system.size(), 1U);
  EXPECT_EQ(system.bodies().at(0).state.id, 1U);
  EXPECT_EQ(system.bodies().at(0).state.mass, 3.0);
}
