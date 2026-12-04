cmake_minimum_required(VERSION 3.24)

project(EdgeSentinel VERSION 0.1.0 LANGUAGES C CXX)

include(CTest)
include(FetchContent)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "EdgeSentinel retained core requires Linux/POSIX")
endif()

set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
FetchContent_MakeAvailable(nlohmann_json)
find_package(Threads REQUIRED)

option(EDGESENTINEL_WARNINGS_AS_ERRORS "Treat project warnings as errors" ON)
option(EDGESENTINEL_BUILD_HMI "Build the optional Qt 6 read-only HMI" OFF)
set(EDGESENTINEL_SANITIZER "none" CACHE STRING "Sanitizer: none, address, or thread")
set_property(CACHE EDGESENTINEL_SANITIZER PROPERTY STRINGS none address thread)

add_library(edge_project_options INTERFACE)
target_compile_features(edge_project_options INTERFACE cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(edge_project_options INTERFACE
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
  if(EDGESENTINEL_WARNINGS_AS_ERRORS)
    target_compile_options(edge_project_options INTERFACE -Werror)
  endif()
elseif(MSVC)
  target_compile_options(edge_project_options INTERFACE /W4 /permissive-)
  if(EDGESENTINEL_WARNINGS_AS_ERRORS)
    target_compile_options(edge_project_options INTERFACE /WX)
  endif()
endif()

add_library(edge_dsp STATIC src/dsp/edge_dsp.c)
add_library(EdgeSentinel::dsp ALIAS edge_dsp)
set_target_properties(edge_dsp PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(edge_dsp PUBLIC include)
target_link_libraries(edge_dsp PUBLIC m)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(edge_dsp PRIVATE
    -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
  if(EDGESENTINEL_WARNINGS_AS_ERRORS)
    target_compile_options(edge_dsp PRIVATE -Werror)
  endif()
endif()
if(EDGESENTINEL_SANITIZER STREQUAL "address")
  target_compile_options(edge_dsp PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(edge_dsp PUBLIC -fsanitize=address,undefined)
elseif(EDGESENTINEL_SANITIZER STREQUAL "thread")
  target_compile_options(edge_dsp PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
  target_link_options(edge_dsp PUBLIC -fsanitize=thread)
endif()

if(EDGESENTINEL_SANITIZER STREQUAL "address")
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "The address/undefined sanitizer preset requires GCC or Clang")
  endif()
  target_compile_options(edge_project_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(edge_project_options INTERFACE -fsanitize=address,undefined)
elseif(EDGESENTINEL_SANITIZER STREQUAL "thread")
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "The thread sanitizer preset requires GCC or Clang")
  endif()
  target_compile_options(edge_project_options INTERFACE -fsanitize=thread -fno-omit-frame-pointer)
  target_link_options(edge_project_options INTERFACE -fsanitize=thread)
elseif(NOT EDGESENTINEL_SANITIZER STREQUAL "none")
  message(FATAL_ERROR "Unknown EDGESENTINEL_SANITIZER=${EDGESENTINEL_SANITIZER}")
endif()

add_library(edge_core STATIC
  src/core/config.cpp
  src/core/protocol.cpp
  src/core/work_scheduler.cpp
  src/net/frame_decoder.cpp
  src/net/reactor.cpp)
add_library(EdgeSentinel::core ALIAS edge_core)
target_include_directories(edge_core PUBLIC include)
target_link_libraries(edge_core PUBLIC
  EdgeSentinel::dsp
  edge_project_options
  nlohmann_json::nlohmann_json
  Threads::Threads)

add_executable(edge_daemon apps/daemon/main.cpp)
target_link_libraries(edge_daemon PRIVATE EdgeSentinel::core)

add_executable(edge_supervisor apps/supervisor/main.cpp)
target_link_libraries(edge_supervisor PRIVATE EdgeSentinel::core)

add_executable(edge_dsp_benchmark benchmarks/dsp_benchmark.cpp)
target_link_libraries(edge_dsp_benchmark PRIVATE EdgeSentinel::dsp edge_project_options)

if(EDGESENTINEL_BUILD_HMI)
  find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network Qml Quick)
  qt_standard_project_setup()
  qt_add_executable(edge_hmi apps/hmi/main.cpp apps/hmi/monitor_client.cpp)
  target_include_directories(edge_hmi PRIVATE apps/hmi)
  target_link_libraries(edge_hmi PRIVATE Qt6::Core Qt6::Network Qt6::Qml Qt6::Quick)
  set_source_files_properties(apps/hmi/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
  qt_add_qml_module(edge_hmi URI EdgeSentinelHmi VERSION 1.0 QML_FILES apps/hmi/Main.qml)
endif()

if(BUILD_TESTING)
  # GoogleTest is pinned to its upstream v1.15.2 release tag. The dependency is
  # fetched only for test builds; edge_core and both executables have no ORT/Qt dependency.
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(googletest)

  add_executable(edge_unit_tests
    tests/unit/config_test.cpp
    tests/unit/dsp_test.cpp
    tests/unit/frame_decoder_test.cpp
    tests/unit/hmi_state_test.cpp
    tests/unit/protocol_test.cpp
    tests/unit/work_scheduler_test.cpp
    tests/unit/unique_fd_test.cpp)
  target_link_libraries(edge_unit_tests PRIVATE EdgeSentinel::core GTest::gtest_main)
  target_compile_definitions(edge_unit_tests PRIVATE
    EDGESENTINEL_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")

  # GCC ThreadSanitizer cannot reserve its shadow-memory layout under WSL2's
  # default ASLR. Disable ASLR for the TSan test process only; sanitizer
  # instrumentation and error reporting remain enabled.
  if(EDGESENTINEL_SANITIZER STREQUAL "thread" AND EXISTS "/proc/sys/kernel/osrelease")
    file(READ "/proc/sys/kernel/osrelease" EDGESENTINEL_KERNEL_RELEASE)
    if(EDGESENTINEL_KERNEL_RELEASE MATCHES "[Mm]icrosoft.*WSL2")
      find_program(EDGESENTINEL_SETARCH_EXECUTABLE setarch REQUIRED)
      set(EDGESENTINEL_TSAN_TEST_LAUNCHER
        "${EDGESENTINEL_SETARCH_EXECUTABLE};${CMAKE_SYSTEM_PROCESSOR};-R")
      set_property(TARGET edge_unit_tests PROPERTY CROSSCOMPILING_EMULATOR
        "${EDGESENTINEL_TSAN_TEST_LAUNCHER}")
      message(STATUS "WSL2 detected: TSan tests will run with ASLR disabled")
    endif()
  endif()

  include(GoogleTest)
  gtest_discover_tests(edge_unit_tests DISCOVERY_TIMEOUT 30)

  if(NOT CMAKE_CROSSCOMPILING)
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    add_test(
      NAME edge_network_integration
      COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/network_integration.py"
              --daemon "$<TARGET_FILE:edge_daemon>")
    set_tests_properties(edge_network_integration PROPERTIES TIMEOUT 30)
    add_test(
      NAME edge_concurrency_integration
      COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/concurrency_integration.py"
              --daemon "$<TARGET_FILE:edge_daemon>")
    set_tests_properties(edge_concurrency_integration PROPERTIES TIMEOUT 30)
    add_test(
      NAME edge_supervisor_integration
      COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/tests/integration/supervisor_integration.py"
              --supervisor "$<TARGET_FILE:edge_supervisor>"
              --daemon "$<TARGET_FILE:edge_daemon>")
    set_tests_properties(edge_supervisor_integration PROPERTIES TIMEOUT 30)
    add_test(
      NAME edge_sil_integration
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/sil_runner.py"
              --daemon "$<TARGET_FILE:edge_daemon>"
              --supervisor "$<TARGET_FILE:edge_supervisor>"
              --unit-tests "$<TARGET_FILE:edge_unit_tests>"
              --source-dir "${CMAKE_CURRENT_SOURCE_DIR}")
    set_tests_properties(edge_sil_integration PROPERTIES TIMEOUT 60)
    if(EDGESENTINEL_TSAN_TEST_LAUNCHER)
      string(JOIN " " EDGESENTINEL_TSAN_DAEMON_LAUNCHER
        ${EDGESENTINEL_TSAN_TEST_LAUNCHER})
      set_tests_properties(edge_network_integration edge_concurrency_integration
        edge_supervisor_integration edge_sil_integration PROPERTIES
        ENVIRONMENT "EDGESENTINEL_DAEMON_LAUNCHER=${EDGESENTINEL_TSAN_DAEMON_LAUNCHER}")
    endif()
  endif()
endif()

