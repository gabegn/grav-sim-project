#ifndef PARGRAV_PARTICLE_SYSTEM_HPP
#define PARGRAV_PARTICLE_SYSTEM_HPP

#include <enclosure.hpp>
#include <particle.hpp>
#include <point.hpp>

#include <cstddef>
#include <filesystem>
#include <ostream>
#include <vector>

namespace pargrav {

  enum class partitioner { simple, static_, auto_ };

  struct parallel_config {
    partitioner work_division = partitioner::auto_;
    std::size_t grain_size    = 1;
  };

  struct body {
    common::particle state;
    common::point acceleration;
  };

  class particle_system {
  public:
    particle_system(common::enclosure const & box,
                    std::vector<common::particle> const & particles);

    [[nodiscard]] std::size_t size() const noexcept { return bodies_.size(); }
    [[nodiscard]] std::vector<body> const & bodies() const noexcept { return bodies_; }

    void resolve_collisions();
    void step(double time_step, parallel_config const & config = {});
    void simulate(std::size_t num_iterations, double time_step,
                  parallel_config const & config = {});

    void write(std::ostream & output, double time_step) const;
    void save(std::filesystem::path const & path, double time_step) const;

  private:
    void compute_accelerations(parallel_config const & config);
    void move(double time_step, parallel_config const & config);

    common::enclosure box_;
    std::vector<body> bodies_;
  };

}  // namespace pargrav

#endif
