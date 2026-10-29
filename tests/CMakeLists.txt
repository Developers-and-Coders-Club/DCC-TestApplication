# Tests
find_package(Python REQUIRED COMPONENTS Interpreter Development)

# Parser test
add_executable(test_parser test_parser.cpp ${CMAKE_SOURCE_DIR}/src/parser.cpp)
target_include_directories(test_parser PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/extern/yaml-cpp/include)
target_link_libraries(test_parser PRIVATE yaml-cpp)
add_test(NAME parser_test COMMAND test_parser)

# Debug system test
add_executable(test_debug test_debug.cpp)
target_include_directories(test_debug PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_debug PRIVATE dcc_core)
add_test(NAME debug_test COMMAND test_debug)

# Run tests with debug logging enabled
add_test(NAME debug_test_verbose 
    COMMAND test_debug
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)