# SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
#
# SPDX-License-Identifier: BSD-3-Clause

# Standalone build file for the ParticleFill Cabana integration. It needs an installation of Cabana and of the Kokkos
# it was built with (find_package(Cabana)), and is not part of the top-level EBGeometry build. For a CUDA build of
# Kokkos, configure with Kokkos's compiler wrapper: -DCMAKE_CXX_COMPILER=<kokkos>/bin/nvcc_wrapper.
cmake_minimum_required(VERSION 3.16)
project(ParticleFill CXX)

# An optimized build unless asked otherwise.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# EBGEOMETRY_HOME is the directory that contains EBGeometry.hpp (the EBGeometry library's root); it defaults to the
# library's submodule in this repository, Submodules/EBGeometry.
set(EBGEOMETRY_HOME "${CMAKE_CURRENT_SOURCE_DIR}/../../Submodules/EBGeometry" CACHE PATH "Path to the directory containing EBGeometry.hpp")

find_package(Cabana REQUIRED)

add_executable(ParticleFill main.cpp)

# The binary is ParticleFill.ex in this folder (covered by the *.ex rule of .gitignore).
set_target_properties(ParticleFill PROPERTIES
  SUFFIX ".ex"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(ParticleFill PRIVATE cxx_std_17)
target_include_directories(ParticleFill PRIVATE "${EBGEOMETRY_HOME}")
target_link_libraries(ParticleFill PRIVATE Cabana::Core)

# EBGEOMETRY_EXPECT() runtime assertions, OFF by default.
option(EBGEOMETRY_ENABLE_ASSERTIONS "Enable EBGEOMETRY_EXPECT() runtime assertion checks" OFF)
if(EBGEOMETRY_ENABLE_ASSERTIONS)
  target_compile_definitions(ParticleFill PRIVATE EBGEOMETRY_ENABLE_ASSERTIONS)
endif()
