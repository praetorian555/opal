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

if (OPAL_TEST_EXPECT_TRACY)
    set(opal_test_consumer_warnings "")
elseif (MSVC)
    set(opal_test_consumer_warnings /W4 /WX)
else ()
    set(opal_test_consumer_warnings -Wall -Wextra -Werror)
endif ()

add_executable(profile_consumer main.cpp second.cpp)
target_link_libraries(profile_consumer PRIVATE opal::opal)
target_compile_definitions(profile_consumer PRIVATE OPAL_TEST_EXPECT_TRACY=$<BOOL:${OPAL_TEST_EXPECT_TRACY}>)
target_compile_options(profile_consumer PRIVATE ${opal_test_consumer_warnings})
add_test(NAME profile_consumer COMMAND profile_consumer)

# Compile the same consumer with only the public include directory and a foreign Tracy define.
# There is no Opal target or Tracy target on this executable's link line.
add_executable(profile_foreign_tracy main.cpp second.cpp)
target_compile_features(profile_foreign_tracy PRIVATE cxx_std_20)
target_include_directories(profile_foreign_tracy PRIVATE ../../include)
target_compile_definitions(profile_foreign_tracy PRIVATE OPAL_TEST_EXPECT_TRACY=0 OPAL_TEST_FOREIGN_TRACY TRACY_ENABLE)
target_compile_options(profile_foreign_tracy PRIVATE ${opal_test_consumer_warnings})
add_test(NAME profile_foreign_tracy COMMAND profile_foreign_tracy)

set(opal_test_wrong_arguments scope_name scope_id run_id message_text message_id)
set(opal_test_wrong_argument_index 0)
foreach (wrong_argument IN LISTS opal_test_wrong_arguments)
    math(EXPR opal_test_wrong_argument_index "${opal_test_wrong_argument_index} + 1")
    set(wrong_target profile_wrong_${wrong_argument})
    add_library(${wrong_target} OBJECT EXCLUDE_FROM_ALL second.cpp)
    target_link_libraries(${wrong_target} PRIVATE opal::opal)
    target_compile_definitions(${wrong_target} PRIVATE OPAL_TEST_EXPECT_TRACY=$<BOOL:${OPAL_TEST_EXPECT_TRACY}>
                                                       OPAL_TEST_WRONG_ARGUMENT=${opal_test_wrong_argument_index})
    add_test(NAME profile_rejects_wrong_${wrong_argument}
             COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${wrong_target} "$<$<BOOL:$<CONFIG>>:--config;$<CONFIG>>"
             COMMAND_EXPAND_LISTS)
    set_tests_properties(profile_rejects_wrong_${wrong_argument} PROPERTIES WILL_FAIL TRUE RESOURCE_LOCK profile_consumer_build_tree)
endforeach ()
