cmake_minimum_required(VERSION 3.16)
project(dcc_core VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Vendored dependencies ---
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

# --- Library target ---
add_library(dcc_core SHARED
    src/parser.cpp
    src/network.cpp
    src/crypto.cpp
    src/collator.cpp
    src/bindings.cpp
)

target_include_directories(dcc_core PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${EXTERN_DIR}/yaml-cpp/include
    ${EXTERN_DIR}/nlohmann_json/include
)

target_link_libraries(dcc_core PRIVATE
    pybind11::module
    yaml-cpp
    OpenSSL::SSL
    OpenSSL::Crypto
)

# Python module naming
set_target_properties(dcc_core PROPERTIES
    PREFIX ""
    SUFFIX "${PYTHON_MODULE_EXTENSION}"
    OUTPUT_NAME "dcc_core"
)

# Install target (for pip wheel / PyInstaller)
install(TARGETS dcc_core
    LIBRARY DESTINATION .
    RUNTIME DESTINATION .
    ARCHIVE DESTINATION .
)

# --- Testing ---
enable_testing()
add_subdirectory(tests)