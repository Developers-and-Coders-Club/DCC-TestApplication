# Tests
find_package(Python REQUIRED COMPONENTS Interpreter Development)
add_executable(test_parser test_parser.cpp)
target_include_directories(test_parser PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_parser PRIVATE dcc_core Python::Python)
add_test(NAME parser_test COMMAND test_parser)