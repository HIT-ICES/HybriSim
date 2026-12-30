cmake_minimum_required(VERSION 3.20)

# 用来下载和管理外部依赖项
include(FetchContent)

project(hybrisim_external_libs LANGUAGES CXX)

# Keep the project-wide standard available before third-party dependencies are
# configured; target_compile_features below is too late for their checks.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SRC_DIR "${CMAKE_CURRENT_LIST_DIR}/src")
set(INCLUDE_DIR "${CMAKE_CURRENT_LIST_DIR}/include")
set(HYBRISIM_OUTPUT_DIR "" CACHE PATH "Override runtime output directory")
if(HYBRISIM_OUTPUT_DIR)
  set(BIN_DIR "${HYBRISIM_OUTPUT_DIR}")
else()
  set(BIN_DIR "${CMAKE_CURRENT_LIST_DIR}/bin")
endif()

option(HYBRISIM_ENABLE_WARN_LOG "Compile in warn log calls" ON)
option(HYBRISIM_ENABLE_INFO_LOG "Compile in info log calls (requires warn)" OFF)
option(HYBRISIM_ENABLE_DEBUG_LOG "Compile in trace/debug log calls (requires info and warn)" OFF)

if(HYBRISIM_ENABLE_INFO_LOG AND NOT HYBRISIM_ENABLE_WARN_LOG)
  message(FATAL_ERROR
    "HYBRISIM_ENABLE_INFO_LOG=ON requires HYBRISIM_ENABLE_WARN_LOG=ON")
endif()
if(HYBRISIM_ENABLE_DEBUG_LOG AND NOT HYBRISIM_ENABLE_INFO_LOG)
  message(FATAL_ERROR
    "HYBRISIM_ENABLE_DEBUG_LOG=ON requires HYBRISIM_ENABLE_INFO_LOG=ON")
endif()

option(HYBRISIM_SAFE_CHECK_CONFIG "Enable config/input validation checks" ON)
option(HYBRISIM_SAFE_CHECK_API "Enable API boundary validation checks" OFF)
option(HYBRISIM_SAFE_CHECK_INVARIANT "Enable internal invariant checks" OFF)

option(HYBRISIM_OPTIMIZE_FOR_SPEED "Prioritize runtime performance optimizations" ON)
option(HYBRISIM_AGGRESSIVE_SPEED_OPT "Enable aggressive CPU-specific optimizations for maximum speed" ON)

# For single-config generators (Ninja/Makefiles), default to Release when not specified.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

# Keep all build products together, mirroring the Makefile layout.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${BIN_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${BIN_DIR}")

# 防止在/Bin/Debug等子目录下生成文件
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG "${BIN_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${BIN_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${BIN_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_DEBUG "${BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELEASE "${BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${BIN_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${BIN_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${BIN_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${BIN_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_MINSIZEREL "${BIN_DIR}")

# ================================================================
# 外部依赖项
# ================================================================

# Dependency: DuckDB >= 1.4.  Statistics use only the stable C API; keeping
# DuckDB as a toolchain package avoids vendoring its large source tree.
find_package(DuckDB CONFIG REQUIRED)
if(DEFINED DuckDB_VERSION)
  string(REGEX REPLACE "^[vV]" "" HYBRISIM_DUCKDB_VERSION
         "${DuckDB_VERSION}")
  if(HYBRISIM_DUCKDB_VERSION VERSION_LESS 1.4)
    message(FATAL_ERROR
      "DuckDB >= 1.4 is required (found ${DuckDB_VERSION})")
  endif()
endif()

# 依赖：nlohmann/json v3.12.0
FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.12.0
)
FetchContent_MakeAvailable(json)

# 依赖：spdlog v1.17.0
FetchContent_Declare(
    spdlog
    URL https://codeload.github.com/gabime/spdlog/tar.gz/refs/tags/v1.17.0
    URL_HASH SHA256=d8862955c6d74e5846b3f580b1605d2428b11d97a410d86e2fb13e857cd3a744
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(spdlog)

# Dependency: libhv v1.3.4. Its deferred HttpContext response API lets
# listeners release the IO callback while a simulated request is pending.
set(BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(BUILD_STATIC ON CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_UNITTEST OFF CACHE BOOL "" FORCE)
set(WITH_PROTOCOL OFF CACHE BOOL "" FORCE)
set(WITH_EVPP ON CACHE BOOL "" FORCE)
set(WITH_HTTP ON CACHE BOOL "" FORCE)
set(WITH_HTTP_SERVER ON CACHE BOOL "" FORCE)
set(WITH_HTTP_CLIENT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    libhv
    GIT_REPOSITORY https://github.com/ithewei/libhv.git
    GIT_TAG        v1.3.4
)
FetchContent_MakeAvailable(libhv)

# libhv is an older standalone project and changes directory-level defaults.
# Restore this project's standard and artifact layout for targets below.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${BIN_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${BIN_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${BIN_DIR}")

# ================================================================
# 本地库目标
# ================================================================

# 自动收集所有 C++ 源文件，避免手工维护列表。
file(GLOB_RECURSE LIB_SOURCES CONFIGURE_DEPENDS 
  "${SRC_DIR}/*.cpp"
  "${SRC_DIR}/*.hpp"
  "${SRC_DIR}/*.h"
)

add_library(hybrisim_runtime SHARED ${LIB_SOURCES})

target_include_directories(hybrisim_runtime PRIVATE "${SRC_DIR}" "${INCLUDE_DIR}")
target_compile_features(hybrisim_runtime PRIVATE cxx_std_20)

if(HYBRISIM_ENABLE_WARN_LOG)
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_ENABLE_WARN_LOG=1)
else()
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_ENABLE_WARN_LOG=0)
endif()

if(HYBRISIM_ENABLE_INFO_LOG)
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_ENABLE_INFO_LOG=1)
else()
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_ENABLE_INFO_LOG=0)
endif()

if(HYBRISIM_ENABLE_DEBUG_LOG)
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_ENABLE_DEBUG_LOG=1)
else()
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_ENABLE_DEBUG_LOG=0)
endif()

if(HYBRISIM_SAFE_CHECK_CONFIG)
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_SAFE_CHECK_CONFIG=1)
else()
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_SAFE_CHECK_CONFIG=0)
endif()

if(HYBRISIM_SAFE_CHECK_API)
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_SAFE_CHECK_API=1)
else()
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_SAFE_CHECK_API=0)
endif()

if(HYBRISIM_SAFE_CHECK_INVARIANT)
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_SAFE_CHECK_INVARIANT=1)
else()
  target_compile_definitions(hybrisim_runtime PRIVATE HYBRISIM_SAFE_CHECK_INVARIANT=0)
endif()

if(MSVC)
  target_compile_options(hybrisim_runtime PRIVATE /W4)
else()
  target_compile_options(hybrisim_runtime PRIVATE -Wall -Wextra -Wpedantic)
  set_target_properties(hybrisim_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

if(HYBRISIM_OPTIMIZE_FOR_SPEED)
  if(MSVC)
    target_compile_options(hybrisim_runtime PRIVATE
      $<$<CONFIG:Release>:/O2 /Ot /GL>
      $<$<CONFIG:RelWithDebInfo>:/O2 /Ot /GL>
    )
    target_link_options(hybrisim_runtime PRIVATE
      $<$<CONFIG:Release>:/LTCG>
      $<$<CONFIG:RelWithDebInfo>:/LTCG>
    )
    if(HYBRISIM_AGGRESSIVE_SPEED_OPT)
      target_compile_options(hybrisim_runtime PRIVATE
        $<$<CONFIG:Release>:/arch:AVX2 /fp:fast>
        $<$<CONFIG:RelWithDebInfo>:/arch:AVX2 /fp:fast>
      )
    endif()
  else()
    target_compile_options(hybrisim_runtime PRIVATE
      $<$<CONFIG:Release>:-O3>
      $<$<CONFIG:RelWithDebInfo>:-O3>
    )
    target_link_options(hybrisim_runtime PRIVATE
      $<$<CONFIG:Release>:-O3>
      $<$<CONFIG:RelWithDebInfo>:-O3>
    )
    if(HYBRISIM_AGGRESSIVE_SPEED_OPT)
      target_compile_options(hybrisim_runtime PRIVATE
        $<$<CONFIG:Release>:-march=native -mtune=native -ffast-math>
        $<$<CONFIG:RelWithDebInfo>:-march=native -mtune=native -ffast-math>
      )
    endif()
  endif()
endif()

# Keep all shared artifacts together; let CMake choose the right extension per platform.
set_target_properties(hybrisim_runtime PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${BIN_DIR}"
  LIBRARY_OUTPUT_DIRECTORY "${BIN_DIR}"
  ARCHIVE_OUTPUT_DIRECTORY "${BIN_DIR}"
)

# 链接外部依赖项
target_link_libraries(hybrisim_runtime
  PRIVATE
    duckdb
    nlohmann_json::nlohmann_json
    spdlog::spdlog
    hv_static
)

if(WIN32)
  target_link_libraries(hybrisim_runtime PRIVATE ws2_32 bcrypt winmm)
endif()

# Keep the linked DuckDB DLL beside hybrisim_runtime for MWORKS.
add_custom_command(TARGET hybrisim_runtime POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "$<TARGET_FILE:duckdb>" "$<TARGET_FILE_DIR:hybrisim_runtime>"
  VERBATIM
)
