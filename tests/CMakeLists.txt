# Tests
find_package(Python REQUIRED COMPONENTS Interpreter Development)

# Parser test
add_executable(test_parser test_parser.cpp ${CMAKE_SOURCE_DIR}/src/parser.cpp)
target_include_directories(test_parser PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_include_directories(test_parser SYSTEM PRIVATE ${CMAKE_SOURCE_DIR}/extern/yaml-cpp/include)
target_link_libraries(test_parser PRIVATE yaml-cpp)
if(DCC_WARNING_FLAGS)
    target_compile_options(test_parser PRIVATE ${DCC_WARNING_FLAGS})
endif()
add_test(NAME parser_test COMMAND test_parser)

# Debug system test
add_executable(test_debug test_debug.cpp)
target_include_directories(test_debug PRIVATE ${CMAKE_SOURCE_DIR}/src)
if(DCC_WARNING_FLAGS)
    target_compile_options(test_debug PRIVATE ${DCC_WARNING_FLAGS})
endif()
add_test(NAME debug_test COMMAND test_debug)

# Crypto test (production validation + RFC PBKDF2 test vectors)
add_executable(test_crypto test_crypto.cpp ${CMAKE_SOURCE_DIR}/src/crypto.cpp)
target_include_directories(test_crypto PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_crypto PRIVATE OpenSSL::Crypto)
if(DCC_WARNING_FLAGS)
    target_compile_options(test_crypto PRIVATE ${DCC_WARNING_FLAGS})
endif()
add_test(NAME crypto_test COMMAND test_crypto)

# Network monitor lifecycle test
add_executable(test_network test_network.cpp ${CMAKE_SOURCE_DIR}/src/network.cpp)
target_include_directories(test_network PRIVATE ${CMAKE_SOURCE_DIR}/src)
if(WIN32)
    target_link_libraries(test_network PRIVATE iphlpapi ws2_32)
elseif(APPLE)
    target_link_libraries(test_network PRIVATE ${APPLE_NETWORK_FRAMEWORK})
    set_source_files_properties(${CMAKE_SOURCE_DIR}/src/network.cpp PROPERTIES COMPILE_OPTIONS "-fblocks")
endif()
if(DCC_WARNING_FLAGS)
    target_compile_options(test_network PRIVATE ${DCC_WARNING_FLAGS})
endif()
add_test(NAME network_test COMMAND test_network)

# Run tests with debug logging enabled
add_test(NAME debug_test_verbose 
    COMMAND test_debug
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)