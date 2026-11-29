cmake_minimum_required(VERSION 3.20)
project(airtrack LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


add_compile_options(-Wall -Wextra -Wpedantic)

add_library(airtrack_core src/sbs.cpp src/wire/wire.cpp)
target_include_directories(airtrack_core PUBLIC src)

add_executable(feed_receiver src/udpDest.cpp)
target_link_libraries(feed_receiver PRIVATE airtrack_core)
add_executable(replayer src/replayer/sender.cpp)
add_executable(publisher src/replayer/receiver.cpp)
target_link_libraries(publisher PRIVATE airtrack_core)

include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

add_executable(airtrack_tests tests/sbs_test.cpp tests/wire_test.cpp tests/history_test.cpp)
target_link_libraries(airtrack_tests PRIVATE airtrack_core GTest::gtest_main)
target_compile_definitions(airtrack_tests PRIVATE
    SBS_SAMPLE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/sample.sbs")
gtest_discover_tests(airtrack_tests)
