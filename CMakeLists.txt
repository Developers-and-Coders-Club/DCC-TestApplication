cmake_minimum_required(VERSION 3.16)
project(dcc_core VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================================
# Build Type Configuration
# ============================================================================

# Default to Debug if not specified
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Choose build type" FORCE)
endif()

# Build type specific flags
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fno-omit-frame-pointer -fno-inline")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-g -O2 -fno-omit-frame-pointer")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
set(CMAKE_CXX_FLAGS_MINSIZEREL "-Os -DNDEBUG")

# ============================================================================
# Debugging Options (Blender-style)
# ============================================================================

option(DCC_ENABLE_ASSERTS "Enable assertions (BLI_assert style)" ON)
option(DCC_ENABLE_DEBUG_LOG "Enable debug logging (DLOG macros)" ON)
option(DCC_ASSERT_ABORT "Abort on assertion failure" ON)
option(DCC_ENABLE_SANITIZERS "Enable Address/Undefined/Thread sanitizers" OFF)
option(DCC_ENABLE_MEMORY_DEBUG "Enable memory debugging (guard bytes, leak detection)" OFF)
option(DCC_GENERATE_COMPILE_COMMANDS "Generate compile_commands.json for IDE/LSP" ON)

# Assertion behavior: Abort, Break, Continue, Throw
set(DCC_ASSERT_BEHAVIOR "Abort" CACHE STRING "Assertion behavior: Abort, Break, Continue, Throw")

# ============================================================================
# Sanitizers
# ============================================================================

if(DCC_ENABLE_SANITIZERS)
    # AddressSanitizer
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address -fno-omit-frame-pointer")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -fsanitize=address")
    
    # UndefinedBehaviorSanitizer
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=undefined")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=undefined")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -fsanitize=undefined")
    
    # ThreadSanitizer (optional, can conflict with ASan)
    # set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=thread")
    # set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=thread")
    
    message(STATUS "Sanitizers enabled: Address + UndefinedBehavior")
endif()

# ============================================================================
# Memory Debugging (Blender-style MEM_mallocN)
# ============================================================================

if(DCC_ENABLE_MEMORY_DEBUG)
    add_compile_definitions(DCC_MEMORY_DEBUG=1)
    message(STATUS "Memory debugging enabled (guard bytes, leak tracking)")
endif()

# ============================================================================
# Compile Commands for IDE/LSP Support
# ============================================================================

if(DCC_GENERATE_COMPILE_COMMANDS)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    message(STATUS "Generating compile_commands.json for IDE support")
endif()

# ============================================================================
# Warning Flags (scoped to application and test targets)
# ============================================================================

set(DCC_WARNING_FLAGS "")
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(DCC_WARNING_FLAGS
        -Wall
        -Wextra
        -Wpedantic
        -Wno-unused-parameter
        -Wno-missing-field-initializers
        "$<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wconversion>"
        "$<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wsign-conversion>"
        "$<$<OR:$<CONFIG:Debug>,$<CONFIG:RelWithDebInfo>>:-Wshadow>"
    )
endif()

# ============================================================================
# Vendored Dependencies
# ============================================================================

set(EXTERN_DIR ${CMAKE_SOURCE_DIR}/extern)

# Suppress developer warnings from vendored deps
cmake_policy(SET CMP0077 NEW)  # option() honors normal variables

# pybind11
add_subdirectory(${EXTERN_DIR}/pybind11 EXCLUDE_FROM_ALL)

# nlohmann_json (header-only)
add_subdirectory(${EXTERN_DIR}/nlohmann_json EXCLUDE_FROM_ALL)

# yaml-cpp (build static only)
set(YAML_CPP_BUILD_TOOLS OFF)
set(YAML_CPP_BUILD_CONTRIB OFF)
set(YAML_CPP_INSTALL OFF)
# Suppress warnings from yaml-cpp's old CMake syntax
set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS ON)
add_subdirectory(${EXTERN_DIR}/yaml-cpp EXCLUDE_FROM_ALL)
set(CMAKE_SUPPRESS_DEVELOPER_WARNINGS OFF)

# OpenSSL (system)
find_package(OpenSSL REQUIRED)

# ============================================================================
# Library Target
# ============================================================================

add_library(dcc_core SHARED
    src/parser.cpp
    src/network.cpp
    src/crypto.cpp
    src/collator.cpp
    src/html_templates.cpp
    src/utils.cpp
    src/bindings.cpp
)

target_include_directories(dcc_core PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_include_directories(dcc_core SYSTEM PRIVATE
    ${EXTERN_DIR}/yaml-cpp/include
    ${EXTERN_DIR}/nlohmann_json/include
)

if(DCC_WARNING_FLAGS)
    target_compile_options(dcc_core PRIVATE ${DCC_WARNING_FLAGS})
endif()

target_link_libraries(dcc_core PRIVATE
    pybind11::module
    yaml-cpp
    OpenSSL::SSL
    OpenSSL::Crypto
)

if(WIN32)
    target_link_libraries(dcc_core PRIVATE iphlpapi ws2_32)
elseif(APPLE)
    find_library(APPLE_NETWORK_FRAMEWORK Network REQUIRED)
    target_link_libraries(dcc_core PRIVATE ${APPLE_NETWORK_FRAMEWORK})
    set_source_files_properties(src/network.cpp PROPERTIES COMPILE_OPTIONS "-fblocks")
endif()

# Python module naming
set_target_properties(dcc_core PROPERTIES
    PREFIX ""
    SUFFIX "${PYTHON_MODULE_EXTENSION}"
    OUTPUT_NAME "dcc_core"
)

if(WIN32)
    set_target_properties(dcc_core PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

# Debug-specific target properties
if(CMAKE_BUILD_TYPE STREQUAL "Debug" OR CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    # Keep debug symbols in the shared library
    set_target_properties(dcc_core PROPERTIES
        COMPILE_FLAGS "-g"
        LINK_FLAGS "-g"
    )
endif()

# Apply debug configuration defines based on options
if(DCC_ENABLE_ASSERTS)
    target_compile_definitions(dcc_core PRIVATE DCC_ENABLE_ASSERTS=1)
else()
    target_compile_definitions(dcc_core PRIVATE DCC_ENABLE_ASSERTS=0)
endif()

if(DCC_ENABLE_DEBUG_LOG)
    target_compile_definitions(dcc_core PRIVATE DCC_ENABLE_DEBUG_LOG=1)
else()
    target_compile_definitions(dcc_core PRIVATE DCC_ENABLE_DEBUG_LOG=0)
endif()

if(DCC_ASSERT_ABORT)
    target_compile_definitions(dcc_core PRIVATE DCC_ASSERT_ABORT=1)
else()
    target_compile_definitions(dcc_core PRIVATE DCC_ASSERT_ABORT=0)
endif()

# Assertion behavior
if(DCC_ASSERT_BEHAVIOR STREQUAL "Break")
    target_compile_definitions(dcc_core PRIVATE DCC_ASSERT_BEHAVIOR_BREAK=1)
elseif(DCC_ASSERT_BEHAVIOR STREQUAL "Continue")
    target_compile_definitions(dcc_core PRIVATE DCC_ASSERT_BEHAVIOR_CONTINUE=1)
elseif(DCC_ASSERT_BEHAVIOR STREQUAL "Throw")
    target_compile_definitions(dcc_core PRIVATE DCC_ASSERT_BEHAVIOR_THROW=1)
endif()

# Template directory for HTML export
set(DCC_TEMPLATE_DIR "${CMAKE_SOURCE_DIR}/src/templates")
target_compile_definitions(dcc_core PRIVATE DCC_TEMPLATE_DIR="${DCC_TEMPLATE_DIR}")

# Copy templates to build directory for runtime access
file(COPY "${CMAKE_SOURCE_DIR}/src/templates"
     DESTINATION "${CMAKE_BINARY_DIR}"
     FILES_MATCHING PATTERN "*.template" PATTERN "*.css")

# Also copy to install directory
install(DIRECTORY "${CMAKE_SOURCE_DIR}/src/templates"
        DESTINATION "templates"
        FILES_MATCHING PATTERN "*.template" PATTERN "*.css")

# Install target (for pip wheel / PyInstaller)
install(TARGETS dcc_core
    LIBRARY DESTINATION .
    RUNTIME DESTINATION .
    ARCHIVE DESTINATION .
)

# ============================================================================
# Testing
# ============================================================================

enable_testing()
add_subdirectory(tests)

# ============================================================================
# Development Targets
# ============================================================================

# Target to rebuild with debug symbols
add_custom_target(debug-build
    COMMAND ${CMAKE_COMMAND} -DCMAKE_BUILD_TYPE=Debug -DDCC_ENABLE_ASSERTS=ON -DDCC_ENABLE_DEBUG_LOG=ON ..
    COMMAND ${CMAKE_COMMAND} --build . --config Debug
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Building Debug configuration with assertions and logging"
)

# Target to rebuild with RelWithDebInfo
add_custom_target(relwithdebinfo-build
    COMMAND ${CMAKE_COMMAND} -DCMAKE_BUILD_TYPE=RelWithDebInfo -DDCC_ENABLE_ASSERTS=ON -DDCC_ENABLE_DEBUG_LOG=ON ..
    COMMAND ${CMAKE_COMMAND} --build . --config RelWithDebInfo
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Building RelWithDebInfo configuration"
)

# Target to run tests with debugger
add_custom_target(debug-test
    COMMAND gdb --args ${CMAKE_CTEST_COMMAND} --output-on-failure
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Running tests under GDB"
)
