# CMake generated Testfile for 
# Source directory: /Users/yashanshisajwan/orderbook3
# Build directory: /Users/yashanshisajwan/orderbook3/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(unit_tests "/Users/yashanshisajwan/orderbook3/build/orderbook_tests")
set_tests_properties(unit_tests PROPERTIES  _BACKTRACE_TRIPLES "/Users/yashanshisajwan/orderbook3/CMakeLists.txt;40;add_test;/Users/yashanshisajwan/orderbook3/CMakeLists.txt;0;")
add_test(fuzz_test "/Users/yashanshisajwan/orderbook3/build/orderbook_fuzz" "100000" "42")
set_tests_properties(fuzz_test PROPERTIES  _BACKTRACE_TRIPLES "/Users/yashanshisajwan/orderbook3/CMakeLists.txt;41;add_test;/Users/yashanshisajwan/orderbook3/CMakeLists.txt;0;")
