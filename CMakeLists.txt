cmake_minimum_required(VERSION 3.16)
project(TelemetrySimulator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build type default
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Compiler warnings
add_compile_options(-Wall -Wextra -Wpedantic)

# ── Dependencies ──────────────────────────────────────────────────────────────

# OpenSSL
find_package(OpenSSL REQUIRED)

# Threads (pthreads)
find_package(Threads REQUIRED)

# Google Test
find_package(GTest QUIET)
if(NOT GTest_FOUND)
  # Fallback: build from system source (libgtest-dev installs source here)
  set(GTEST_SOURCE_DIR /usr/src/googletest)
  if(EXISTS ${GTEST_SOURCE_DIR}/CMakeLists.txt)
    add_subdirectory(${GTEST_SOURCE_DIR} ${CMAKE_BINARY_DIR}/googletest EXCLUDE_FROM_ALL)
    set(GTEST_LIBRARIES gtest gtest_main)
    set(GTEST_INCLUDE_DIRS ${GTEST_SOURCE_DIR}/googletest/include)
  else()
    message(WARNING "Google Test not found — unit tests will be skipped")
    set(GTEST_LIBRARIES "")
    set(GTEST_INCLUDE_DIRS "")
  endif()
else()
  set(GTEST_LIBRARIES GTest::GTest GTest::Main)
  set(GTEST_INCLUDE_DIRS "")
endif()

# ── Include paths ─────────────────────────────────────────────────────────────
include_directories(include)

# ── Main executable ───────────────────────────────────────────────────────────
add_executable(telemetry_simulator
  src/main.cpp
  src/server.cpp
  src/device.cpp
  src/rogue_device.cpp
  src/anomaly_detector.cpp
  src/auth.cpp
  src/tls.cpp
  src/dashboard.cpp
)

target_link_libraries(telemetry_simulator
  PRIVATE
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
)

# ── Unit tests ────────────────────────────────────────────────────────────────
if(GTEST_LIBRARIES)
  enable_testing()

  add_executable(telemetry_tests
    tests/test_telemetry.cpp
    tests/test_anomaly.cpp
    tests/test_auth.cpp
    src/anomaly_detector.cpp
    src/auth.cpp
  )

  target_include_directories(telemetry_tests PRIVATE ${GTEST_INCLUDE_DIRS})

  target_link_libraries(telemetry_tests
    PRIVATE
      ${GTEST_LIBRARIES}
      OpenSSL::SSL
      OpenSSL::Crypto
      Threads::Threads
  )

  include(GoogleTest)
  gtest_discover_tests(telemetry_tests)
endif()
