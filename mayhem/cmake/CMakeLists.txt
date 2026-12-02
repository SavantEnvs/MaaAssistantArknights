# Fuzz build of MaaCore. Stand-in for the repo's top-level CMakeLists.txt, which includes
# src/MaaUtils/MaaUtils.cmake from the (absent) submodule path; this one takes MaaUtils from
# MAAUTILS_ROOT (/opt/toolchains/deps/maautils) and otherwise sets up MaaCore exactly as upstream does.
cmake_minimum_required(VERSION 3.28)
project(MAA_fuzz)

cmake_path(ABSOLUTE_PATH CMAKE_CURRENT_LIST_DIR NORMALIZE OUTPUT_VARIABLE _here)
cmake_path(GET _here PARENT_PATH _mayhem_dir)
cmake_path(GET _mayhem_dir PARENT_PATH MAA_ROOT)

set(RPATH_LIBRARY_INSTALL_DIR .)
set(BUILD_MAA_UTILS OFF CACHE BOOL "" FORCE)
include(${MAAUTILS_ROOT}/MaaUtils.cmake)

# MaaCore's CMakeLists refers to the repo root as PROJECT_SOURCE_DIR.
set(PROJECT_SOURCE_DIR ${MAA_ROOT})
list(APPEND CMAKE_MODULE_PATH "${MAA_ROOT}/cmake/modules")
include(${MAA_ROOT}/cmake/config.cmake)
include(${MAA_ROOT}/cmake/utils.cmake)

# Upstream builds with -Werror for its pinned clang-20; the fuzz build uses the base image's clang-19
# plus sanitizer flags, so warnings stay warnings here.
get_directory_property(_opts COMPILE_OPTIONS)
list(REMOVE_ITEM _opts "-Werror")
set_directory_properties(PROPERTIES COMPILE_OPTIONS "${_opts}")

add_subdirectory(${MAAUTILS_ROOT}/source ${CMAKE_BINARY_DIR}/MaaUtils)

add_library(HeaderOnlyLibraries INTERFACE)
target_include_directories(HeaderOnlyLibraries INTERFACE ${MAA_ROOT}/3rdparty/include)

add_subdirectory(${MAA_ROOT}/src/MaaCore ${CMAKE_BINARY_DIR}/MaaCore)
