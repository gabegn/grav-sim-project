#include "particle_system.hpp"

#include <config_io.hpp>
#include <physics.hpp>

#include <tbb/blocked_range.h>
#include <tbb/parallel_for.h>
#include <tbb/partitioner.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace pargrav {

  namespace {

    using body_iterator       = std::vector<body>::iterator;
    using const_body_iterator = std::vector<body>::const_iterator;

    // Runs function on subranges of [first, last) in parallel, using the configured work
    // division strategy and grain size
    template <typename Iterator, typename Function>
    void parallel_over(Iterator first, Iterator last, parallel_config const & config,
                       Function const & function) {
      tbb::blocked_range<Iterator> const range{first, last, config.grain_size};
      switch (config.work_division) {
        case partitioner::simple:
          tbb::parallel_for(range, function, tbb::simple_partitioner{});
          break;
        case partitioner::static_:
          tbb::parallel_for(range, function, tbb::static_partitioner{});
          break;
        case partitioner::auto_: tbb::parallel_for(range, function, tbb::auto_partitioner{}); break;
      }
    }

    // Sum of the forces applied to *current by every other object, added in increasing id
    // order. Each term is computed exactly as in the sequential version (-F_ji for earlier
    // objects, F_ij for later ones), so the result is bit-identical to it
    common::point total_force(const_body_iterator first, const_body_iterator last,
                              const_body_iterator current) {
      common::point sum{0.0, 0.0};
      for (auto other = first; other != current; ++other) {
        sum = sum - common::gravitational_force(other->state.mass, current->state.mass,
                                                current->state.position - other->state.position);
      }
      for (auto other = std::next(current); other != last; ++other) {
        sum = sum + common::gravitational_force(current->state.mass, other->state.mass,
                                                other->state.position - current->state.position);
      }
      return sum;
    }

  }  // namespace

  // Constructor: copies input particles into internal bodies with zero initial acceleration
  particle_system::particle_system(common::enclosure const & box,
                                   std::vector<common::particle> const & particles,
                                   parallel_config const & config)
      : box_{box}, config_{config} {
    bodies_.reserve(particles.size());
    for (auto const & p : particles) {
      body const b{
        .state        = p,
        .acceleration = {0.0, 0.0},
      };
      bodies_.push_back(b);
    }
  }

  // Finds all colliding pairs in parallel, then merges them in id order. A merge never moves
  // the surviving object or changes its radius, so the colliding pairs do not change while
  // merging: applying them in id order, skipping objects already absorbed, gives the same
  // result as scanning the pairs and restarting from the lowest id after every merge
  void particle_system::resolve_collisions() {
    auto const partners = colliding_partners();
    if (std::ranges::all_of(partners, [](auto const & row) { return row.empty(); })) { return; }
    std::vector<bool> absorbed(bodies_.size(), false);
    for (std::size_t i = 0; i < partners.size(); ++i) {
      for (std::size_t const j : partners.at(i)) {
        if (absorbed.at(i)) { break; }
        if (absorbed.at(j)) { continue; }
        body & first  = bodies_.at(i);
        body & second = bodies_.at(j);
        // The merged object takes the absorber's place, so the vector stays ordered by id
        if (common::absorbs(common::key_of(first.state), common::key_of(second.state))) {
          first.state    = common::merge(first.state, second.state);
          absorbed.at(j) = true;
        } else {
          second.state   = common::merge(second.state, first.state);
          absorbed.at(i) = true;
        }
      }
    }
    std::vector<body> survivors;
    survivors.reserve(bodies_.size());
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
      if (not absorbed.at(i)) { survivors.push_back(bodies_.at(i)); }
    }
    bodies_ = std::move(survivors);
  }

  // Advances the system by one time step: forces -> movement -> collisions
  void particle_system::step(double time_step) {
    compute_accelerations();
    move(time_step);
    resolve_collisions();
  }

  // Runs the simulation for a given number of iterations
  void particle_system::simulate(std::size_t num_iterations, double time_step) {
    for (std::size_t iteration = 0; iteration < num_iterations; ++iteration) { step(time_step); }
  }

  // Writes the enclosure header and all particle states to a stream
  void particle_system::write(std::ostream & output, double time_step) const {
    common::write_header(output, box_, time_step, bodies_.size());
    for (auto const & b : bodies_) { common::write_particle(output, b.state); }
  }

  // Opens a file and writes the current system configuration to disk
  void particle_system::save(std::filesystem::path const & path, double time_step) const {
    std::ofstream output{path};
    if (not output) {
      throw std::runtime_error{std::format("Cannot open output file: {}", path.string())};
    }
    write(output, time_step);
    if (not output) {
      throw std::runtime_error{std::format("Error writing output file: {}", path.string())};
    }
  }

  // Each task computes the accelerations of its own objects: tasks only read the masses and
  // positions of the others, so no synchronization is needed
  void particle_system::compute_accelerations() {
    auto const first = bodies_.cbegin();
    auto const last  = bodies_.cend();
    parallel_over(bodies_.begin(), bodies_.end(), config_,
                  [first, last](tbb::blocked_range<body_iterator> const & range) {
                    for (auto current = range.begin(); current != range.end(); ++current) {
                      current->acceleration = common::acceleration(
                          total_force(first, last, current), current->state.mass);
                    }
                  });
  }

  // Updates velocity and position for each particle, then handles boundary bounces
  void particle_system::move(double time_step) {
    parallel_over(bodies_.begin(), bodies_.end(), config_,
                  [this, time_step](tbb::blocked_range<body_iterator> const & range) {
                    for (body & b : range) {
                      b.state.velocity =
                          common::update_velocity(b.state.velocity, b.acceleration, time_step);
                      // Equation 5 uses the velocity just updated by equation 4
                      b.state.position =
                          common::update_position(b.state.position, b.state.velocity, time_step);
                      common::rebound(b.state, box_);
                    }
                  });
  }

  // Each task checks the pairs of its own objects with every later object and writes only
  // its own rows of the result, so no synchronization is needed
  std::vector<std::vector<std::size_t>> particle_system::colliding_partners() const {
    std::vector<std::vector<std::size_t>> partners(bodies_.size());
    auto const first = bodies_.cbegin();
    auto const last  = bodies_.cend();
    parallel_over(first, last, config_,
                  [first, last, &partners](tbb::blocked_range<const_body_iterator> const & range) {
                    for (auto current = range.begin(); current != range.end(); ++current) {
                      auto & row = partners.at(static_cast<std::size_t>(current - first));
                      for (auto other = std::next(current); other != last; ++other) {
                        if (common::collide(current->state.position, current->state.radius,
                                            other->state.position, other->state.radius))
                        {
                          row.push_back(static_cast<std::size_t>(other - first));
                        }
                      }
                    }
                  });
    return partners;
  }

}  // namespace pargrav
