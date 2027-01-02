cmake_minimum_required(VERSION 3.16)

# clust (EM_clust): clusters a triangular similarity (RMSD) matrix.
# Its only library dependency is the command-line parser (chacon::cli), from chaconlib.
#
#   cmake -B build && cmake --build build      -> <CLUST_BIN_DIR>/clust_gcc
#
# The old build was an Intel makefile only (icpx -O3 -inline-level=2, -static);
# CLUST_INTEL=ON reproduces it. The GCC flags are new (-O3 -Wall -Wextra).

option(CLUST_USE_ENV_FLAGS "Honour CXXFLAGS/CPPFLAGS/LDFLAGS from the environment" OFF)
if(NOT CLUST_USE_ENV_FLAGS)
  foreach(_v CXXFLAGS CFLAGS CPPFLAGS LDFLAGS)
    unset(ENV{${_v}})
  endforeach()
endif()

option(CLUST_INTEL "Build with the Intel oneAPI compiler (icpx)" OFF)
if(CLUST_INTEL AND NOT CMAKE_CXX_COMPILER)
  find_program(CLUST_ICPX icpx)
  if(NOT CLUST_ICPX)
    message(FATAL_ERROR "CLUST_INTEL=ON but 'icpx' was not found. "
                        "Source the oneAPI environment or pass -DCMAKE_CXX_COMPILER=<path/to/icpx>.")
  endif()
  set(CMAKE_CXX_COMPILER ${CLUST_ICPX})
endif()

project(clust VERSION 1.0 LANGUAGES CXX)

# CLUST_WERROR=ON turns every compiler warning into an error, chaconlib included (it is
# fetched below, so it gets the flag too). The sources build without a warning under
# gcc 13 with the flags of this file; off by default so a newer compiler that adds a
# warning does not break the build. Verification builds should turn it on.
option(CLUST_WERROR "Treat compiler warnings as errors" OFF)
if(CLUST_WERROR)
  add_compile_options(-Werror)
endif()

if(CLUST_INTEL AND NOT CMAKE_CXX_COMPILER_ID MATCHES "Intel")
  message(FATAL_ERROR "CLUST_INTEL=ON but the C++ compiler is '${CMAKE_CXX_COMPILER}' "
                      "(id '${CMAKE_CXX_COMPILER_ID}'), not Intel.")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
foreach(_cfg RELEASE DEBUG RELWITHDEBINFO MINSIZEREL)
  set(CMAKE_CXX_FLAGS_${_cfg} "")
endforeach()

set(CLUST_BIN_DIR "${CMAKE_SOURCE_DIR}/bin" CACHE PATH "Directory receiving the executable")

#   local checkout instead of the download:
#   cmake -B build -DFETCHCONTENT_SOURCE_DIR_CHACONLIB=/path/to/chaconlib
set(CLUST_CHACONLIB_TAG "92bef4910e1011fd5d301b812b451e499bd59781" CACHE STRING "chaconlib commit or tag to build against")
include(FetchContent)
FetchContent_Declare(chaconlib
  GIT_REPOSITORY https://github.com/chaconlab/chaconlib.git
  GIT_TAG        ${CLUST_CHACONLIB_TAG})
FetchContent_MakeAvailable(chaconlib)

add_executable(clust src/clust.cpp)
target_link_libraries(clust PRIVATE chacon::cli)
if(CLUST_INTEL)
  target_compile_options(clust PRIVATE -O3 -inline-level=2)
  target_link_options(clust PRIVATE -static)
  set(_name clust)
else()
  target_compile_options(clust PRIVATE -O3 -Wall -Wextra -fmessage-length=0)
  set(_name clust_gcc)
endif()
set_target_properties(clust PROPERTIES OUTPUT_NAME ${_name} RUNTIME_OUTPUT_DIRECTORY ${CLUST_BIN_DIR})

enable_testing()
add_test(NAME golden COMMAND ${CMAKE_SOURCE_DIR}/tests/check.sh ${CLUST_BIN_DIR}/${_name})
