// SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
//
// SPDX-License-Identifier: BSD-3-Clause

// What a Kokkos code needs to query EBGeometry in its kernels: EBGeometry's memory taken from a Kokkos memory space,
// and a pool copied to where the kernels run. It is part of the integrations, not of the library: copy it into your
// own code and change it as you need. See README.md.

#ifndef EBGEOMETRY_INTEGRATIONS_KOKKOS_HPP
#define EBGEOMETRY_INTEGRATIONS_KOKKOS_HPP

#include <Kokkos_Core.hpp>

#include "../../Submodules/EBGeometry/EBGeometry.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <type_traits>

#if defined(KOKKOS_ENABLE_SYCL) || defined(KOKKOS_ENABLE_OPENMPTARGET) || defined(KOKKOS_ENABLE_OPENACC)
#error "The Kokkos integration supports host, CUDA and HIP backends; EBGeometry has no other device backend."
#endif

namespace EBGeometryKokkos {

// EBGeometry's memory, taken from a Kokkos memory space (kokkos_malloc), so that EBGeometry's allocations are seen by
// Kokkos's own tools. A pool on this resource is where the memory space is, and a build into it runs there.
template <class MemorySpace = Kokkos::DefaultExecutionSpace::memory_space>
class Resource final : public EBGeometry::MemoryResource
{
public:
  // Kokkos documents no alignment for its blocks, so only the fundamental alignment is taken for granted. Where more
  // is asked for, the block is allocated larger, the pointer is moved up to the alignment, and Kokkos's own pointer is
  // kept to free it with. The record of moved blocks is not guarded: allocate from one thread at a time.
  [[nodiscard]] void*
  allocate(const std::size_t a_bytes, const std::size_t a_alignment) override
  {
    const std::size_t bytes = a_bytes > 0 ? a_bytes : 1;

    if (a_alignment <= alignof(std::max_align_t)) {
      return Kokkos::kokkos_malloc<MemorySpace>("EBGeometry", bytes);
    }

    void* const          raw     = Kokkos::kokkos_malloc<MemorySpace>("EBGeometry", bytes + a_alignment);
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
      Kokkos::kokkos_free<MemorySpace>(moved->second);
      m_moved.erase(moved);
    }
    else {
      Kokkos::kokkos_free<MemorySpace>(a_ptr);
    }
  }

  [[nodiscard]] bool
  isHostAccessible() const noexcept override
  {
    return Kokkos::SpaceAccessibility<Kokkos::HostSpace, MemorySpace>::accessible;
  }

  // Device memory in EBGeometry's sense: memory that GPU kernels read. A host backend's memory space is not, and
  // neither, by this test, is a host space that GPU kernels can also read (CUDA's pinned host memory), whose execution
  // space is the host's: a DevicePool on it shares the host's views, which is right, but code that needs to know
  // whether kernels can read such a space must not rely on this.
  [[nodiscard]] bool
  isDeviceAccessible() const noexcept override
  {
    return !std::is_same_v<typename MemorySpace::execution_space::memory_space, Kokkos::HostSpace> &&
           Kokkos::SpaceAccessibility<typename MemorySpace::execution_space, MemorySpace>::accessible;
  }

  // A copy to or from this memory space, finished on return.
  void
  copy(void*                             a_dst,
       const EBGeometry::MemoryResource& a_dstResource,
       const void*                       a_src,
       const EBGeometry::MemoryResource& a_srcResource,
       const std::size_t                 a_bytes) const noexcept override
  {
    using Bytes     = Kokkos::View<char*, MemorySpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;
    using HostBytes = Kokkos::View<char*, Kokkos::HostSpace, Kokkos::MemoryTraits<Kokkos::Unmanaged>>;

    const bool hostDst = a_dstResource.isHostAccessible() && !a_dstResource.isDeviceAccessible();
    const bool hostSrc = a_srcResource.isHostAccessible() && !a_srcResource.isDeviceAccessible();
    char*      dst     = static_cast<char*>(a_dst);
    char*      src     = const_cast<char*>(static_cast<const char*>(a_src));

    if (hostDst && hostSrc) {
      std::memcpy(a_dst, a_src, a_bytes);
    }
    else if (hostSrc) {
      Kokkos::deep_copy(Bytes(dst, a_bytes), HostBytes(src, a_bytes));
    }
    else if (hostDst) {
      Kokkos::deep_copy(HostBytes(dst, a_bytes), Bytes(src, a_bytes));
    }
    else {
      Kokkos::deep_copy(Bytes(dst, a_bytes), Bytes(src, a_bytes));
    }
  }

private:
  // The blocks whose pointer was moved up to their alignment, by that pointer: Kokkos's own pointer to each.
  std::map<void*, void*> m_moved;
};

// A shape twice: as a view of the host pool and as a view of its device copy (the same object for a host memory
// space). shape() returns the one for the side the code is compiled for, so one object serves host code and kernels.
template <class Shape>
class HostDevice
{
public:
  HostDevice(const Shape& a_host, const Shape& a_device) noexcept : m_host(a_host), m_device(a_device)
  {}

  KOKKOS_INLINE_FUNCTION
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

// A host pool where kernels in a memory space can read it: frozen, and, when the host cannot read that space, copied in
// one piece into it. views() rebases a shape built in the host pool onto that copy. Both pools must outlive everything
// built from it.
template <class MemorySpace = Kokkos::DefaultExecutionSpace::memory_space>
class DevicePool
{
public:
  explicit DevicePool(EBGeometry::Pool& a_hostPool) : m_host(a_hostPool)
  {
    if (!m_host.isFrozen()) {
      m_host.freeze();
    }

    if constexpr (!Kokkos::SpaceAccessibility<Kokkos::HostSpace, MemorySpace>::accessible) {
      m_device.emplace(EBGeometry::Pool::mirror(m_host, m_resource));
    }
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
    if (m_device) {
      return HostDevice<Shape>(a_onHost, a_onHost.rebasedView(*m_device));
    }

    return HostDevice<Shape>(a_onHost, a_onHost);
  }

private:
  EBGeometry::Pool&               m_host;
  Resource<MemorySpace>           m_resource;
  std::optional<EBGeometry::Pool> m_device;
};

} // namespace EBGeometryKokkos

#endif
