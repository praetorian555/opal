cmake_minimum_required(VERSION 3.28)
project(OPAL VERSION 0.13.1 LANGUAGES CXX)

option(OPAL_BUILD_TESTS "Build tests" ON)
message(STATUS "OPAL_BUILD_TESTS: ${OPAL_BUILD_TESTS}")
option(OPAL_HARDENING "Enable hardening options" ON)
message(STATUS "OPAL_HARDENING: ${OPAL_HARDENING}")
option(OPAL_BUILD_BENCHMARKS "Build the benchmarks. Fetches Google Benchmark at configure time" OFF)
message(STATUS "OPAL_BUILD_BENCHMARKS: ${OPAL_BUILD_BENCHMARKS}")
option(OPAL_TEST_PER_CASE "Register one CTest test per test case instead of one for the whole test program" OFF)
message(STATUS "OPAL_TEST_PER_CASE: ${OPAL_TEST_PER_CASE}")

set(OPAL_PROFILER "none" CACHE STRING "CPU profiler for OPAL_PROFILE_* markers")
set_property(CACHE OPAL_PROFILER PROPERTY STRINGS none tracy)
message(STATUS "OPAL_PROFILER: ${OPAL_PROFILER}")
if (OPAL_PROFILER STREQUAL "tracy")
    if (NOT CMAKE_SYSTEM_NAME MATCHES "^(Windows|Linux|Darwin)$")
        message(FATAL_ERROR "OPAL_PROFILER=tracy requires Windows, Linux or macOS. Use -DOPAL_PROFILER=none on ${CMAKE_SYSTEM_NAME}.")
    endif ()
elseif (NOT OPAL_PROFILER STREQUAL "none")
    message(FATAL_ERROR "Unknown OPAL_PROFILER='${OPAL_PROFILER}'. Choose none or tracy.")
endif ()

option(OPAL_SHARED "Build opal as a shared library" OFF)
message(STATUS "OPAL_SHARED: ${OPAL_SHARED}")
if (OPAL_SHARED)
    if (CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
        message(FATAL_ERROR "OPAL_SHARED=ON is not supported on the web, which has no shared libraries. Use -DOPAL_SHARED=OFF.")
    endif ()
    if (OPAL_PROFILER STREQUAL "tracy")
        message(FATAL_ERROR "OPAL_SHARED=ON does not support OPAL_PROFILER=tracy yet. Use -DOPAL_SHARED=OFF or -DOPAL_PROFILER=none.")
    endif ()
endif ()

# Report the toolchain being used to ease debugging of platform-specific issues.
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
if (WIN32)
    # The Visual Studio generator records the targeted SDK in this variable. With other
    # generators (e.g. Ninja) the SDK is selected by the environment, so fall back to the
    # WindowsSDKVersion variable set by vcvarsall.bat.
    if (CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION)
        set(OPAL_WINDOWS_SDK_VERSION "${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")
    elseif (DEFINED ENV{WindowsSDKVersion})
        # Strip the trailing backslash the environment variable carries (e.g. "10.0.22621.0\").
        string(REGEX REPLACE "\\\\$" "" OPAL_WINDOWS_SDK_VERSION "$ENV{WindowsSDKVersion}")
    else ()
        set(OPAL_WINDOWS_SDK_VERSION "unknown")
    endif ()
    message(STATUS "Windows SDK: ${OPAL_WINDOWS_SDK_VERSION}")
endif ()

# Don't use C++ 20 modules
set(CMAKE_CXX_SCAN_FOR_MODULES 0)

# Configure desired compilation options and warnings
include(cmake/compiler-warnings.cmake)
include(cmake/compiler-options.cmake)
add_library(opal_warnings INTERFACE)
add_library(opal_options INTERFACE)
setup_compiler_warnings(opal_warnings)
setup_compiler_options(opal_options)

if (OPAL_HARDENING)
    include(cmake/sanitizers.cmake)
    setup_sanitizers(opal_options)
endif ()

# Setup opal library target
set(OPAL_FILES
        src/assert.cpp
        src/stack-trace.cpp
        src/allocator.cpp
        src/small-block-allocator.cpp
        src/time.cpp
        src/string-encoding.cpp
        src/string-format.cpp
        src/paths.cpp
        src/bit.cpp
        src/hash.cpp
        src/sha256.cpp
        src/rng.cpp
        src/file-system.cpp
        src/file.cpp
        src/program-arguments.cpp
        src/string.cpp
        src/thread.cpp
        src/atomic.cpp
        src/mutex.cpp
        src/read-write-mutex.cpp
        src/condition-variable.cpp
        src/signal.cpp
        src/logging.cpp
        src/thread-pool.cpp
        src/build-settings.cpp
        src/task-queue.cpp
        src/profile.cpp
        src/json-reader.cpp
        src/json-writer.cpp
        src/optional.cpp
        src/socket.cpp
        src/process.cpp
        src/platform-path.h
        src/work-allocator.h
        src/file-transfer.h
        src/os-error.cpp
        include/opal/defines.h
        include/opal/assert.h
        include/opal/stack-trace.h
        include/opal/try.h
        include/opal/scope-guard.h
        include/opal/type-traits.h
        include/opal/casts.h
        include/opal/allocator.h
        include/opal/small-block-allocator.h
        include/opal/types.h
        include/opal/error-codes.h
        include/opal/os-error.h
        include/opal/time.h
        include/opal/paths.h
        include/opal/file-system.h
        include/opal/file.h
        include/opal/socket.h
        include/opal/process.h
        include/opal/common.h
        include/opal/source-location.h
        include/opal/bit.h
        include/opal/hash.h
        include/opal/sha256.h
        include/opal/rng.h
        include/opal/program-arguments.h
        include/opal/math-base.h
        include/opal/math-constants.h
        include/opal/container/iterator.h
        include/opal/container/expected.h
        include/opal/container/function.h
        include/opal/container/optional.h
        include/opal/container/deque.h
        include/opal/container/array-view.h
        include/opal/container/string.h
        include/opal/container/string-encoding.h
        include/opal/container/string-hash.h
        include/opal/container/dynamic-array.h
        include/opal/container/in-place-array.h
        include/opal/container/in-place-string.h
        include/opal/container/hash-table-base.h
        include/opal/container/hash-set.h
        include/opal/container/hash-map.h
        include/opal/container/scope-ptr.h
        include/opal/container/ref.h
        include/opal/delegate.h
        include/opal/sort.h
        third-party/rapidhash/include/rapidhash/rapidhash.h
        include/opal/math/fixed-point.h
        include/opal/math/fixed-point-vector.h
        include/opal/math/vector2.h
        include/opal/math/vector3.h
        include/opal/math/vector4.h
        include/opal/math/point2.h
        include/opal/math/point3.h
        include/opal/math/point4.h
        include/opal/math/normal3.h
        include/opal/math/bounds2.h
        include/opal/math/bounds3.h
        include/opal/math/matrix.h
        include/opal/math/rotator.h
        include/opal/math/quaternion.h
        include/opal/math/dual-quaternion.h
        include/opal/math/transform.h
        include/opal/logging.h
        include/opal/profile.h
        include/opal/export.h
        include/opal/threading/atomic.h
        include/opal/threading/thread.h
        include/opal/threading/mutex.h
        include/opal/threading/read-write-mutex.h
        include/opal/threading/condition-variable.h
        include/opal/threading/signal.h
        include/opal/threading/channel-spsc.h
        include/opal/threading/channel-mpmc.h
        include/opal/threading/channel-mpsc.h
        include/opal/threading/thread-pool.h
        include/opal/threading/future.h
        include/opal/threading/executor.h
        include/opal/threading/task-queue.h
        include/opal/clonable-base.h
        include/opal/variant.h
        include/opal/container/string-format.h
)
if (OPAL_SHARED)
    add_library(opal SHARED ${OPAL_FILES})
    target_compile_definitions(opal PUBLIC OPAL_SHARED PRIVATE OPAL_SHARED_BUILD)
else ()
    add_library(opal STATIC ${OPAL_FILES})
endif ()
set_target_properties(opal PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
add_library(opal::opal ALIAS opal)
target_include_directories(opal PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_include_directories(opal PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third-party/rapidhash/include>)
target_include_directories(opal PUBLIC $<INSTALL_INTERFACE:include>)
target_link_libraries(opal PRIVATE $<BUILD_INTERFACE:opal_warnings>)
target_link_libraries(opal PRIVATE $<BUILD_INTERFACE:opal_options>)
if (WIN32)
    target_link_libraries(opal PRIVATE synchronization ws2_32 dbghelp)
else ()
    target_link_libraries(opal PRIVATE ${CMAKE_DL_LIBS})
endif ()
target_compile_features(opal PUBLIC cxx_std_20)

if (OPAL_PROFILER STREQUAL "tracy")
    if (NOT TARGET Tracy::TracyClient)
        include(FetchContent)
        block()
            set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
            set(TRACY_ENABLE ON)
            set(TRACY_ON_DEMAND ON)
            set(TRACY_STATIC ON)
            FetchContent_Declare(
                    tracy
                    URL https://github.com/wolfpld/tracy/archive/refs/tags/v0.11.1.tar.gz
                    URL_HASH SHA256=2c11ca816f2b756be2730f86b0092920419f3dabc7a7173829ffd897d91888a1
                    SYSTEM
                    EXCLUDE_FROM_ALL)
            FetchContent_MakeAvailable(tracy)
        endblock()
    endif ()
    get_target_property(OPAL_TRACY_TYPE Tracy::TracyClient TYPE)
    get_target_property(OPAL_TRACY_VERSION Tracy::TracyClient VERSION)
    get_target_property(OPAL_TRACY_DEFINES Tracy::TracyClient INTERFACE_COMPILE_DEFINITIONS)
    if (NOT OPAL_TRACY_TYPE STREQUAL "STATIC_LIBRARY"
            OR NOT OPAL_TRACY_VERSION VERSION_EQUAL "0.11.1"
            OR NOT OPAL_TRACY_DEFINES MATCHES "(^|;)TRACY_ENABLE(=1)?(;|$)"
            OR NOT OPAL_TRACY_DEFINES MATCHES "(^|;)TRACY_ON_DEMAND(=1)?(;|$)"
            OR OPAL_TRACY_DEFINES MATCHES "(^|;)TRACY_MANUAL_LIFETIME(=[^;]*)?(;|$)")
        message(FATAL_ERROR "Opal requires Tracy::TracyClient v0.11.1 built from source as a static library, with TRACY_STATIC, TRACY_ENABLE and TRACY_ON_DEMAND on and TRACY_MANUAL_LIFETIME off. Add Tracy with FetchContent or add_subdirectory, or use -DOPAL_PROFILER=none.")
    endif ()
    target_link_libraries(opal PUBLIC $<BUILD_INTERFACE:Tracy::TracyClient>)
    target_compile_definitions(opal PUBLIC OPAL_PROFILING OPAL_PROFILER_TRACY)
    install(CODE "message(FATAL_ERROR \"Refusing to install: OPAL_PROFILER=tracy supports only build-tree use. Reconfigure with -DOPAL_PROFILER=none and -DOPAL_HARDENING=OFF to install.\")")
endif ()

# Install the library
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(OPAL_INSTALL_CMAKEDIR ${CMAKE_INSTALL_LIBDIR}/cmake/opal)

# A hardened build bakes sanitizer instrumentation into opal, producing an install that
# consumers cannot link without enabling the same sanitizers. Refuse to install such a build.
if (OPAL_HARDENING)
    install(CODE "message(FATAL_ERROR \"Refusing to install: OPAL_HARDENING=ON bakes sanitizers into opal, so the install is not consumable. Reconfigure with -DOPAL_HARDENING=OFF to install.\")")
endif ()

install(TARGETS opal
        EXPORT opalTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
if (OPAL_SHARED AND MSVC)
    install(FILES $<TARGET_PDB_FILE:opal> DESTINATION ${CMAKE_INSTALL_BINDIR} OPTIONAL)
endif ()
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.h"
        PATTERN "*.hpp")
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/third-party/rapidhash/include/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.h")

# Generate and install the CMake package config so consumers can use find_package(opal)
install(EXPORT opalTargets
        FILE opalTargets.cmake
        NAMESPACE opal::
        DESTINATION ${OPAL_INSTALL_CMAKEDIR})

configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/opalConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/opalConfig.cmake
        INSTALL_DESTINATION ${OPAL_INSTALL_CMAKEDIR})

write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/opalConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion)

install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/opalConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/opalConfigVersion.cmake
        DESTINATION ${OPAL_INSTALL_CMAKEDIR})

if (OPAL_BUILD_TESTS)
    set(OPAL_TEST_FILES
            test/main-test.cpp
            test/assert-test.cpp
            test/stack-trace-test.cpp
            test/try-test.cpp
            test/scope-guard-test.cpp
            test/allocation-failure-test.cpp
            test/allocator-test.cpp
            test/small-block-allocator-test.cpp
            test/dynamic-array-test.cpp
            test/deque-test.cpp
            test/array-view-test.cpp
            test/code-point-test.cpp
            test/string-encoding-test.cpp
            test/string-test.cpp
            test/string-view-test.cpp
            test/expected-test.cpp
            test/optional-test.cpp
            test/time-test.cpp
            test/sort-test.cpp
            test/paths-test.cpp
            test/os-error-test.cpp
            test/file-test.cpp
            test/in-place-string-test.cpp
            test/scope-ptr-test.cpp
            test/in-place-array-test.cpp
            test/common-test.cpp
            test/hash-set-test.cpp
            test/hash-map-test.cpp
            test/bit-test.cpp
            test/sha256-test.cpp
            test/rng-test.cpp
            test/math-base-test.cpp
            test/fixed-point-test.cpp
            test/fixed-point-matrix-test.cpp
            test/vector2-test.cpp
            test/vector3-test.cpp
            test/vector4-test.cpp
            test/point2-test.cpp
            test/point3-test.cpp
            test/point4-test.cpp
            test/normal3-test.cpp
            test/bounds2-test.cpp
            test/bounds3-test.cpp
            test/matrix-test.cpp
            test/rotator-test.cpp
            test/quaternion-test.cpp
            test/dual-quaternion-test.cpp
            test/transform-test.cpp
            test/file-system-test.cpp
            test/socket-test.cpp
            test/process-test.cpp
            test/program-arguments-test.cpp
            test/shared-ptr-test.cpp
            test/atomic-test.cpp
            test/thread-test.cpp
            test/profile-test.cpp
            test/profile-threads-test.cpp
            test/shared-library-test.cpp
            test/future-test.cpp
            test/executor-test.cpp
            test/delegate-test.cpp
            test/function-test.cpp
            test/logging-test.cpp
            test/enum-flags-test.cpp
            test/type-traits-test.cpp
            test/variant-test.cpp
            test/json-reader-test.cpp
            test/json-value-test.cpp
            test/json-writer-test.cpp
            test/string-format-test.cpp
            test/web-test.cpp
            third-party/catch2/src/catch_amalgamated.cpp)
    add_executable(opal_test ${OPAL_TEST_FILES})
    target_include_directories(opal_test SYSTEM PRIVATE third-party/catch2/include)
    target_include_directories(opal_test SYSTEM PRIVATE third-party/catch2/include/catch2)
    target_link_libraries(opal_test opal)
    target_link_libraries(opal_test opal_warnings)
    target_link_libraries(opal_test opal_options)
    target_compile_definitions(opal_test PRIVATE CATCH_AMALGAMATED_CUSTOM_MAIN)
    target_compile_definitions(opal_test PRIVATE cxx_std_20)

    target_precompile_headers(opal_test PRIVATE test/test-helpers.h)

    if (OPAL_SHARED)
        add_library(opal_test_shared_helper SHARED test-fixtures/shared/helper/shared-helper.cpp)
        target_include_directories(opal_test_shared_helper PUBLIC test-fixtures/shared/helper)
        target_compile_definitions(opal_test_shared_helper PRIVATE OPAL_TEST_HELPER_BUILD)
        target_link_libraries(opal_test_shared_helper PRIVATE opal opal_warnings opal_options)
        target_link_libraries(opal_test opal_test_shared_helper)
        target_compile_definitions(opal_test PRIVATE OPAL_TEST_SHARED)
    endif ()

    # A small program the process tests start: it echoes arguments, writes to its streams, exits with a given code, sleeps and
    # starts a grandchild, so the tests depend on no shell being installed.
    add_executable(opal_test_process_helper test/process-test-helper.cpp)
    target_link_libraries(opal_test_process_helper opal opal_warnings opal_options)
    if (WIN32)
        target_link_libraries(opal_test_process_helper shell32)
    endif ()
    add_dependencies(opal_test opal_test_process_helper)
    target_compile_definitions(opal_test PRIVATE OPAL_TEST_PROCESS_HELPER="$<TARGET_FILE:opal_test_process_helper>")

    # Catch2's own amalgamated translation unit is not ours and includes what it needs. Force-feeding it our header only makes
    # it recompile whenever the header changes.
    set_source_files_properties(third-party/catch2/src/catch_amalgamated.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

    # CTest runs the test program once by default. OPAL_TEST_PER_CASE registers one CTest test per test case instead, each with
    # a timeout, so a hang fails in minutes and names its test case. It starts the program once per test case, which takes
    # minutes where the single run takes seconds, so it is for chasing a hang and not for everyday runs.
    enable_testing()
    if (OPAL_TEST_PER_CASE)
        include(third-party/catch2/extras/Catch.cmake)
        catch_discover_tests(opal_test PROPERTIES TIMEOUT 300)
    else ()
        add_test(NAME opal_test COMMAND opal_test)
        set_tests_properties(opal_test PROPERTIES TIMEOUT 1800)
    endif ()
endif ()

# Google Benchmark is not vendored: it is a full CMake project rather than a file or two, and nothing in the default build needs
# it. Fetching it only when asked keeps the default configure offline and dependency-free.
if (OPAL_BUILD_BENCHMARKS)
    if (OPAL_HARDENING)
        message(WARNING "OPAL_HARDENING=ON: the benchmarks will run under the sanitizers and measure their overhead rather than the library.")
    endif ()

    include(FetchContent)
    set(BENCHMARK_ENABLE_TESTING OFF)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF)
    set(BENCHMARK_ENABLE_INSTALL OFF)
    set(BENCHMARK_INSTALL_DOCS OFF)
    set(BENCHMARK_ENABLE_WERROR OFF)
    FetchContent_Declare(
            benchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG v1.9.5
            GIT_SHALLOW TRUE
            SYSTEM
            EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(benchmark)

    set(OPAL_BENCHMARK_FILES
            benchmark/main-benchmark.cpp
            benchmark/hash-set-benchmark.cpp
            benchmark/hash-map-benchmark.cpp
            benchmark/channel-benchmark.cpp
            benchmark/thread-pool-benchmark.cpp)
    add_executable(opal_benchmark ${OPAL_BENCHMARK_FILES})
    target_link_libraries(opal_benchmark opal)
    target_link_libraries(opal_benchmark opal_warnings)
    target_link_libraries(opal_benchmark opal_options)
    target_link_libraries(opal_benchmark benchmark::benchmark)
endif ()
