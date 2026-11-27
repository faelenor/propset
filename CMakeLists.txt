cmake_minimum_required(VERSION 3.16)
project(propset VERSION 0.1.0 LANGUAGES CXX)

option(PROPSET_BUILD_TESTS    "Build propset unit tests" OFF)
option(PROPSET_BUILD_EXAMPLES "Build propset examples"   OFF)

add_library(propset INTERFACE)
add_library(propset::propset ALIAS propset)

target_include_directories(propset INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(propset INTERFACE cxx_std_20)

if(PROPSET_BUILD_TESTS)
    enable_testing()
    add_executable(propset_test tests/propset_test.cpp)
    target_link_libraries(propset_test PRIVATE propset::propset)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(propset_test PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME propset_test COMMAND propset_test)
endif()

if(PROPSET_BUILD_EXAMPLES)
    add_executable(propset_config_ini examples/config_ini.cpp)
    target_link_libraries(propset_config_ini PRIVATE propset::propset)
endif()
