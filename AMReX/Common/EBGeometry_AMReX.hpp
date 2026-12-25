// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// What the AMReX integrations share: EBGeometry's memory taken from an AMReX arena, a pool copied to where AMReX's
// kernels run, and an EB2 implicit function made from any EBGeometry shape (in a build with EB). It is part of the
// integrations, not of the library: copy it into your own code and change it as you need. See README.md.

#ifndef EBGEOMETRY_INTEGRATIONS_AMREX_HPP
#define EBGEOMETRY_INTEGRATIONS_AMREX_HPP

#include <AMReX_Arena.H>
#include <AMReX_Array.H>
#include <AMReX_Gpu.H>

#if defined(AMREX_USE_EB)
#include <AMReX_EB2_IF_Base.H>
#endif

#include "../../Submodules/EBGeometry/EBGeometry.hpp"

#include <cstdint>
#include <cstring>
#include <map>
#include <optional>

#if defined(AMREX_USE_GPU) && !defined(AMREX_USE_CUDA) && !defined(AMREX_USE_HIP)
#error "The AMReX integrations support CPU, CUDA and HIP builds of AMReX; EBGeometry has no SYCL memory resource yet."
#endif

namespace EBGeometryAMReX {

// EBGeometry's memory, taken from an AMReX arena: device memory in a GPU build, host memory otherwise. A GPU build of
// AMReX reserves most of the device's memory for its main arena when it starts, so EBGeometry allocates from it,
// beside AMReX's own data, rather than from the GPU runtime. A pool on this resource is where the arena says its
// memory is, and a build into it runs there. The arena must outlive the resource.
class ArenaResource final : public EBGeometry::MemoryResource
{
public:
  explicit ArenaResource(amrex::Arena* a_arena = amrex::The_Arena()) noexcept : m_arena(a_arena)
  {}

  // The arena hands out blocks aligned to Arena::align_size. Where that is less than the alignment asked for (the
  // pool's, with an AMReX older than 26.05), the block is allocated larger, the pointer is moved up to the alignment,
  // and the arena's own pointer is kept to free it with. The record of moved blocks is not guarded: allocate from one
  // thread at a time.
  [[nodiscard]] void*
  allocate(const std::size_t a_bytes, const std::size_t a_alignment) override
  {
    const std::size_t bytes = a_bytes > 0 ? a_bytes : 1;

    if (a_alignment <= amrex::Arena::align_size) {
      return m_arena->alloc(bytes);
    }

    void* const          raw     = m_arena->alloc(bytes + a_alignment);
    const std::uintptr_t address = reinterpret_cast<std::uintptr_t>(raw);
    void* const          aligned = reinterpret_cast<void*>((address + a_alignment - 1) / a_alignment * a_alignment);

    m_moved[aligned] = raw;

    return aligned;
  }

  void
  deallocate(void* a_ptr, std::size_t, std::size_t) noexcept override
  {
    if (a_ptr == nullptr) {
      return;
    }

    const auto moved = m_moved.find(a_ptr);

    if (moved != m_moved.end()) {
      m_arena->free(moved->second);
      m_moved.erase(moved);
    }
    else {
      m_arena->free(a_ptr);
    }
  }

  [[nodiscard]] bool
  isHostAccessible() const noexcept override
  {
    return m_arena->isHostAccessible();
  }

  [[nodiscard]] bool
  isDeviceAccessible() const noexcept override
  {
    return m_arena->isDeviceAccessible();
  }

  // A copy to or from the arena's memory, on AMReX's stream, finished on return.
  void
  copy(void*                             a_dst,
       const EBGeometry::MemoryResource& a_dstResource,
       const void*                       a_src,
       const EBGeometry::MemoryResource& a_srcResource,
       const std::size_t                 a_bytes) const noexcept override
  {
    const bool hostDst = a_dstResource.isHostAccessible() && !a_dstResource.isDeviceAccessible();
    const bool hostSrc = a_srcResource.isHostAccessible() && !a_srcResource.isDeviceAccessible();

    if (hostDst && hostSrc) {
      std::memcpy(a_dst, a_src, a_bytes);
    }
    else if (hostSrc) {
      amrex::Gpu::htod_memcpy(a_dst, a_src, a_bytes);
    }
    else if (hostDst) {
      amrex::Gpu::dtoh_memcpy(a_dst, a_src, a_bytes);
    }
    else {
      amrex::Gpu::dtod_memcpy(a_dst, a_src, a_bytes);
    }
  }

private:
  amrex::Arena* m_arena;

  // The blocks whose pointer was moved up to their alignment, by that pointer: the arena's own pointer to each.
  std::map<void*, void*> m_moved;
};

// A shape twice: as a view of the host pool and as a view of its device copy (the same object in a CPU build).
// shape() returns the one for the side the code is compiled for, so one object serves host code and kernels.
template <class Shape>
class HostDevice
{
public:
  HostDevice(const Shape& a_host, const Shape& a_device) noexcept : m_host(a_host), m_device(a_device)
  {}

  AMREX_GPU_HOST_DEVICE
  const Shape&
  shape() const noexcept
  {
#if defined(EBGEOMETRY_DEVICE_COMPILE)
    return m_device;
#else
    return m_host;
#endif
  }

private:
  Shape m_host;
  Shape m_device;
};

// A host pool where AMReX's kernels can read it: frozen, and in a GPU build copied in one piece into an arena (device
// memory, beside AMReX's data). views() rebases a shape built in the host pool onto that copy. Both pools must outlive
// everything built from it, including AMReX's own copies of an implicit function (EB2::IndexSpace::clear() first).
class DevicePool
{
public:
  explicit DevicePool(EBGeometry::Pool& a_hostPool, amrex::Arena* a_arena = amrex::The_Arena())
    : m_host(a_hostPool), m_resource(a_arena)
  {
    if (!m_host.isFrozen()) {
      m_host.freeze();
    }

#if defined(AMREX_USE_GPU)
    m_device.emplace(EBGeometry::Pool::mirror(m_host, m_resource));
#endif
  }

  // The resource and the copy are referred to by the views: the object stays where it was made.
  DevicePool(const DevicePool&) = delete;
  DevicePool&
  operator=(const DevicePool&) = delete;

  // A shape built in the host pool, as a view of each copy.
  template <class Shape>
  [[nodiscard]] HostDevice<Shape>
  views(const Shape& a_onHost) const
  {
#if defined(AMREX_USE_GPU)
    return HostDevice<Shape>(a_onHost, a_onHost.rebasedView(*m_device));
#else
    return HostDevice<Shape>(a_onHost, a_onHost);
#endif
  }

private:
  EBGeometry::Pool&               m_host;
  ArenaResource                   m_resource;
  std::optional<EBGeometry::Pool> m_device;
};

#if defined(AMREX_USE_EB)

// Where the fluid is: inside the object, or around it.
enum class Fluid
{
  Inside,
  Outside
};

// An EB2 implicit function from any EBGeometry shape in amrex::Real precision. EBGeometry's value is negative inside
// the object and AMReX reads negative values as fluid, so the value is passed on as it is for a fluid inside the
// object, and negated for a fluid around it: the sign is flipped here, and nowhere else. Deriving from GPUable lets EB2
// and ParallelFor evaluate it in device kernels. Derive from it to add point queries (a surface's label, a part). It
// needs a 3D build of AMReX.
template <class Shape>
class ImplicitFunction : public amrex::GPUable
{
public:
  ImplicitFunction(const HostDevice<Shape>& a_shape, const Fluid a_fluid) noexcept
    : m_shape(a_shape), m_sign(a_fluid == Fluid::Inside ? amrex::Real(1) : amrex::Real(-1))
  {}

  AMREX_GPU_HOST_DEVICE
  amrex::Real
  operator()(AMREX_D_DECL(const amrex::Real x, const amrex::Real y, const amrex::Real z)) const noexcept
  {
    return m_sign * m_shape.shape().signedDistance(EBGeometry::Vec3T<amrex::Real>(x, y, z));
  }

  amrex::Real
  operator()(const amrex::RealArray& p) const noexcept
  {
    return this->operator()(AMREX_D_DECL(p[0], p[1], p[2]));
  }

  AMREX_GPU_HOST_DEVICE
  const Shape&
  shape() const noexcept
  {
    return m_shape.shape();
  }

private:
  HostDevice<Shape> m_shape;
  amrex::Real       m_sign;
};

#endif // AMREX_USE_EB

} // namespace EBGeometryAMReX

#endif
