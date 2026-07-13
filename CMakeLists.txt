cmake_minimum_required(VERSION 3.16)
project(orderbook LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# -O3            aggressive optimization (inlining, vectorization)
# -march=native  use every instruction set the *build* machine supports.
#                Only safe if you'll run the binary on the same machine
#                you compiled it on -- remove for portable builds.
# -DNDEBUG       strips assert() calls from the hot path in release builds
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")

# One shared library for OrderBook.cpp and FlatOrderBook.cpp so the demo,
# unit tests, fuzz binary, and benchmark all link the same compiled
# objects instead of each recompiling them independently.
add_library(orderbook_lib STATIC src/OrderBook.cpp src/FlatOrderBook.cpp src/SyntheticFeed.cpp)
target_include_directories(orderbook_lib PUBLIC include)

add_executable(orderbook src/main.cpp)
target_link_libraries(orderbook PRIVATE orderbook_lib)

add_executable(orderbook_tests tests/test_orderbook.cpp)
target_link_libraries(orderbook_tests PRIVATE orderbook_lib)

add_executable(orderbook_fuzz tests/fuzz_test.cpp)
target_link_libraries(orderbook_fuzz PRIVATE orderbook_lib)

add_executable(orderbook_bench bench/benchmark.cpp)
target_link_libraries(orderbook_bench PRIVATE orderbook_lib)
add_executable(orderbook_synth_bench bench/synthetic_benchmark.cpp)

target_link_libraries(orderbook_synth_bench PRIVATE orderbook_lib)
enable_testing()

add_test(NAME unit_tests COMMAND orderbook_tests)
add_test(NAME fuzz_test COMMAND orderbook_fuzz 100000 42)