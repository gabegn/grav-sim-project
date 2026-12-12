#ifndef PARGRAV_PARTICLE_SYSTEM_HPP
#define PARGRAV_PARTICLE_SYSTEM_HPP

#include "parallel_config.hpp"

#include <enclosure.hpp>
#include <particle.hpp>
#include <point.hpp>

#include <cstddef>
#include <filesystem>
#include <ostream>
#include <vector>

namespace pargrav {

  /// One simulated object with all of its properties stored together.
  struct body {
    common::particle state;      ///< id, mass, radius, position and velocity
    common::point acceleration;  ///< acceleration computed in the last step
  };

  /// Parallel version of the array of structures (AOS) system: the objects are kept in a
  /// single vector of bodies, ordered by increasing id. The loops over the objects run with
  /// TBB according to the given parallel configuration. Results are identical to the
  /// sequential AOS version for any configuration.
  class particle_system {
  public:
    /// Creates the system from the objects read from the input file.
    particle_system(common::enclosure const & box, std::vector<common::particle> const & particles,
                    parallel_config const & config = {});

    /// Number of objects currently in the system.
    [[nodiscard]] std::size_t size() const noexcept { return bodies_.size(); }

    /// Read-only access to the objects (used by the unit tests).
    [[nodiscard]] std::vector<body> const & bodies() const noexcept { return bodies_; }

    /// Merges colliding objects until no pair of objects collides.
    void resolve_collisions();

    /// Runs one iteration: accelerations, velocities, positions, rebounds and collisions.
    void step(double time_step);

    /// Runs the given number of iterations.
    void simulate(std::size_t num_iterations, double time_step);

    /// Writes the configuration (header plus one line per object).
    void write(std::ostream & output, double time_step) const;

    /// Writes the configuration to a file. Throws std::runtime_error on failure.
    void save(std::filesystem::path const & path, double time_step) const;

  private:
    /// Computes the acceleration of every object from the gravitational forces, in parallel.
    void compute_accelerations();

    /// Updates velocities and positions, then applies the rebound on the walls, in parallel.
    void move(double time_step);

    /// For every object, the indices of the later objects it collides with, found in parallel.
    [[nodiscard]] std::vector<std::vector<std::size_t>> colliding_partners() const;

    common::enclosure box_;
    parallel_config config_;
    std::vector<body> bodies_;
  };

}  // namespace pargrav

#endif  // PARGRAV_PARTICLE_SYSTEM_HPP
