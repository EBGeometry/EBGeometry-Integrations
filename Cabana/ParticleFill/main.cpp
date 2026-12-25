// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// Cabana particles in a solid read from a .ebg model: particles seeded at random in the model's bounding box and kept
// where they are inside it, then stepped under gravity. A particle that would leave through a surface takes that
// surface's label: at a surface labeled wall it bounces off, along the surface's normal, and at one labeled outlet it
// leaves and is removed. The same code runs on a host backend of Kokkos and, in a CUDA or HIP build, on GPUs. See
// README.md.

#include <Cabana_Core.hpp>
#include <Kokkos_Core.hpp>

#include "../../Submodules/EBGeometry/EBGeometry.hpp"
#include "../../Submodules/EBGeometry/Source/EBGeometry_Language.hpp"
#include "../Common/EBGeometry_Kokkos.hpp"

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <type_traits>

using T     = double;
using Vec3  = EBGeometry::Vec3T<T>;
using AABB  = EBGeometry::BoundingVolumes::AABBT<T>;
using Tape  = EBGeometry::Tape<T>;
using Label = EBGeometry::SurfaceLabelId;

using ExecutionSpace = Kokkos::DefaultExecutionSpace;
using MemorySpace    = ExecutionSpace::memory_space;

// Each particle has a position and a velocity.
struct Velocity : Cabana::Field::Vector<double, 3>
{
  static std::string
  label()
  {
    return "velocity";
  }
};

using Position  = Cabana::Field::Position<3>;
using Particles = decltype(Cabana::createParticleList<MemorySpace>("", Cabana::ParticleTraits<Position, Velocity>()));

// An option given on the command line as name=value, or its default.
std::string
option(const int argc, char* argv[], const std::string& a_name, const std::string& a_default)
{
  for (int i = 1; i < argc; i++) {
    const std::string arg(argv[i]);

    if (arg.rfind(a_name + "=", 0) == 0) {
      return arg.substr(a_name.size() + 1);
    }
  }

  return a_default;
}

// A numeric option, or its default; a value that is not a number of the option's type stops the program.
template <class N>
N
number(const int argc, char* argv[], const std::string& a_name, const std::string& a_default)
{
  const std::string value = option(argc, argv, a_name, a_default);
  std::size_t       used  = 0;
  N                 n     = N(0);

  try {
    n = std::is_integral_v<N> ? N(std::stoi(value, &used)) : N(std::stod(value, &used));
  } catch (const std::exception&) {
    used = 0;
  }

  if (used == 0 || used != value.size()) {
    std::fprintf(stderr, "ParticleFill: %s=%s is not a valid value\n", a_name.c_str(), value.c_str());
    std::exit(1);
  }

  return n;
}

// The particles as a legacy VTK file of points, with their velocity, which ParaView and VisIt open.
void
writeVTK(const std::string& a_file, Particles& a_particles)
{
  const auto host     = Cabana::create_mirror_view_and_copy(Kokkos::HostSpace(), a_particles.aosoa());
  const auto position = Cabana::slice<0>(host);
  const auto velocity = Cabana::slice<1>(host);
  const int  n        = int(host.size());
  std::FILE* f        = std::fopen(a_file.c_str(), "wb");

  if (f == nullptr) {
    std::fprintf(stderr, "ParticleFill: cannot write %s\n", a_file.c_str());
    std::exit(1);
  }

  std::fprintf(f, "# vtk DataFile Version 3.0\nParticleFill\nASCII\nDATASET POLYDATA\nPOINTS %d double\n", n);

  for (int i = 0; i < n; i++) {
    std::fprintf(f, "%.9g %.9g %.9g\n", position(i, 0), position(i, 1), position(i, 2));
  }

  std::fprintf(f, "VERTICES %d %d\n", n, 2 * n);

  for (int i = 0; i < n; i++) {
    std::fprintf(f, "1 %d\n", i);
  }

  std::fprintf(f, "POINT_DATA %d\nVECTORS velocity double\n", n);

  for (int i = 0; i < n; i++) {
    std::fprintf(f, "%.9g %.9g %.9g\n", velocity(i, 0), velocity(i, 1), velocity(i, 2));
  }

  std::fclose(f);
}

int
main(int argc, char* argv[])
{
  Kokkos::ScopeGuard kokkos(argc, argv);

  const std::string model       = option(argc, argv, "model", "hopper.ebg");
  const int         candidates  = number<int>(argc, argv, "particles", "1000000");
  const int         steps       = number<int>(argc, argv, "steps", "1000");
  const T           dt          = number<T>(argc, argv, "dt", "0.001");
  const T           restitution = number<T>(argc, argv, "restitution", "0.5");
  const std::string output      = option(argc, argv, "output", "particles.vtk");

  // Read the model, compile its object into a tape in a host pool, and look its labels up by name.
  EBGeometry::Pool pool(EBGeometry::hostMemoryResource());

  const auto read = [&]() {
    try {
      return EBGeometry::Language::read<T>(model, pool);
    } catch (const EBGeometry::Language::Error& e) {
      std::fprintf(stderr, "%s\n", e.what());
      std::exit(1);
    }
  }();

  const Tape  tape(pool, read.object(), read.tapeOptions());
  const Label wall   = read.index().findSurfaceLabel("wall");
  const Label outlet = read.index().findSurfaceLabel("outlet");

  if (wall.isNone() || outlet.isNone()) {
    std::fprintf(stderr, "ParticleFill: the model must label its surfaces 'wall' and 'outlet'\n");
    return 1;
  }

  // The pool where the kernels read it (in a GPU build, a copy in device memory), and the tape's views of it. Both
  // must outlive the kernels.
  const EBGeometryKokkos::DevicePool<MemorySpace> device(pool);
  const auto                                      solid = device.views(tape);

  // Seed the candidates at random in the bounding box, and keep those inside the solid, at rest.
  const AABB box = tape.computeBoundingVolume();
  double     lo[3]{box.getLowCorner()[0], box.getLowCorner()[1], box.getLowCorner()[2]};
  double     hi[3]{box.getHighCorner()[0], box.getHighCorner()[1], box.getHighCorner()[2]};

  Particles particles("particles");

  const auto inside = KOKKOS_LAMBDA(const int, const double x[3], const double, Particles::particle_type& p)
  {
    if (solid.shape().signedDistance(Vec3(x[0], x[1], x[2])) >= T(0)) {
      return false;
    }

    for (int d = 0; d < 3; d++) {
      Cabana::get(p, Position(), d) = x[d];
      Cabana::get(p, Velocity(), d) = 0.0;
    }

    return true;
  };

  Cabana::createParticles(Cabana::InitRandom(), ExecutionSpace(), inside, particles, std::size_t(candidates), lo, hi);

  // Step them under gravity, along -y. A particle whose step would take it out of the solid stays where it is, and
  // the surface closest to where it would have gone decides what happens: an outlet removes it, any other surface
  // reflects its velocity along the normal there, losing the restitution's share of it.
  const Vec3 gravity(T(0), T(-9.81), T(0));
  const T    delta = T(1e-4) * (box.getHighCorner() - box.getLowCorner()).length();

  for (int step = 0; step < steps; step++) {
    const int n = int(particles.size());

    if (n == 0) {
      break;
    }

    auto                            position = particles.slice(Position());
    auto                            velocity = particles.slice(Velocity());
    Kokkos::View<int*, MemorySpace> keep("keep", n);

    int kept = 0;

    Kokkos::parallel_reduce(
      "step",
      Kokkos::RangePolicy<ExecutionSpace>(0, n),
      KOKKOS_LAMBDA(const int i, int& a_kept) {
        const Vec3 x(position(i, 0), position(i, 1), position(i, 2));
        Vec3       v = Vec3(velocity(i, 0), velocity(i, 1), velocity(i, 2)) + dt * gravity;
        Vec3       y = x + dt * v;

        keep(i) = 1;

        if (solid.shape().signedDistance(y) >= T(0)) {
          if (solid.shape().closestSurface(y).m_surfaceLabel == outlet) {
            keep(i) = 0;
          }
          else {
            const Vec3 normal = EBGeometry::normal(solid.shape(), y, delta);
            const T    vn     = v.dot(normal);

            // Moving into the surface, the velocity is reflected. Otherwise (at a sharp edge, where the closest
            // surface faces away from the step) the particle stops, so that it does not gather speed in place.
            if (vn > T(0)) {
              v = v - (T(1) + restitution) * vn * normal;
            }
            else {
              v = Vec3(T(0), T(0), T(0));
            }

            y = x;
          }
        }

        for (int d = 0; d < 3; d++) {
          position(i, d) = y[d];
          velocity(i, d) = v[d];
        }

        a_kept += keep(i);
      },
      kept);

    if (kept < n) {
      Cabana::remove(ExecutionSpace(), kept, keep, particles.aosoa());
    }
  }

  writeVTK(output, particles);

  return 0;
}
