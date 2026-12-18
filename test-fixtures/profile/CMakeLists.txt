cmake_minimum_required(VERSION 3.28)
project(OpalProfileConsumer LANGUAGES CXX)

option(OPAL_TEST_EXPECT_TRACY "Expect Opal to propagate Tracy usage requirements" OFF)
option(OPAL_TEST_USE_INSTALLED_OPAL "Find Opal from an installation prefix" OFF)

if (OPAL_TEST_USE_INSTALLED_OPAL)
    find_package(opal CONFIG REQUIRED)
else ()
    set(OPAL_BUILD_TESTS OFF)
    add_subdirectory(../.. opal)
endif ()

set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

enable_testing()

add_executable(profile_consumer main.cpp second.cpp)
target_link_libraries(profile_consumer PRIVATE opal::opal)
target_compile_definitions(profile_consumer PRIVATE OPAL_TEST_EXPECT_TRACY=$<BOOL:${OPAL_TEST_EXPECT_TRACY}>)
add_test(NAME profile_consumer COMMAND profile_consumer)

# Compile the same consumer with only the public include directory and a foreign Tracy define.
# There is no Opal target or Tracy target on this executable's link line.
add_executable(profile_foreign_tracy main.cpp second.cpp)
target_compile_features(profile_foreign_tracy PRIVATE cxx_std_20)
target_include_directories(profile_foreign_tracy PRIVATE ../../include)
target_compile_definitions(profile_foreign_tracy PRIVATE OPAL_TEST_EXPECT_TRACY=0 OPAL_TEST_FOREIGN_TRACY TRACY_ENABLE)
add_test(NAME profile_foreign_tracy COMMAND profile_foreign_tracy)
