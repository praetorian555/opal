cmake_minimum_required(VERSION 3.28)
project(OpalSharedChecks LANGUAGES CXX)

option(OPAL_TEST_USE_INSTALLED_OPAL "Find Opal from an installation prefix" OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if (OPAL_TEST_USE_INSTALLED_OPAL)
    find_package(opal CONFIG REQUIRED)
else ()
    set(OPAL_BUILD_TESTS OFF)
    add_subdirectory(../.. opal EXCLUDE_FROM_ALL)
endif ()

enable_testing()

add_executable(shared_consumer main.cpp)
target_link_libraries(shared_consumer PRIVATE opal::opal)
add_test(NAME shared_consumer COMMAND shared_consumer)
if (OPAL_TEST_USE_INSTALLED_OPAL)
    cmake_path(SET opal_runtime_dir NORMALIZE "${opal_DIR}/../../../bin")
    set_tests_properties(shared_consumer PROPERTIES ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${opal_runtime_dir}")
endif ()

add_executable(shared_release_consumer EXCLUDE_FROM_ALL main.cpp)
target_link_libraries(shared_release_consumer PRIVATE opal::opal)
target_compile_definitions(shared_release_consumer PRIVATE NDEBUG)
add_test(NAME shared_rejects_release_consumer_of_debug_opal
         COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config $<CONFIG> --target shared_release_consumer
         CONFIGURATIONS Debug)
set_tests_properties(shared_rejects_release_consumer_of_debug_opal PROPERTIES WILL_FAIL TRUE)

if (NOT OPAL_TEST_USE_INSTALLED_OPAL AND OPAL_PROFILER STREQUAL "tracy")
    foreach (variant match mismatch)
        add_executable(shared_${variant}_profiling EXCLUDE_FROM_ALL main.cpp)
        add_dependencies(shared_${variant}_profiling opal)
        target_compile_features(shared_${variant}_profiling PRIVATE cxx_std_20)
        target_include_directories(shared_${variant}_profiling PRIVATE ../../include ../../third-party/rapidhash/include)
        target_link_libraries(shared_${variant}_profiling PRIVATE $<TARGET_LINKER_FILE:opal> Tracy::TracyClient)
        if (WIN32)
            target_link_libraries(shared_${variant}_profiling PRIVATE synchronization ws2_32 dbghelp)
        else ()
            target_link_libraries(shared_${variant}_profiling PRIVATE ${CMAKE_DL_LIBS})
        endif ()
    endforeach ()
    target_compile_definitions(shared_match_profiling PRIVATE OPAL_PROFILING OPAL_PROFILER_TRACY)
    add_test(NAME shared_links_profiling_consumer_of_profiling_opal
             COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config $<CONFIG> --target shared_match_profiling)
    add_test(NAME shared_rejects_unprofiled_consumer_of_profiling_opal
             COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --config $<CONFIG> --target shared_mismatch_profiling)
    set_tests_properties(shared_rejects_unprofiled_consumer_of_profiling_opal PROPERTIES WILL_FAIL TRUE)
endif ()
