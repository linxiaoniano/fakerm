cmake_minimum_required(VERSION 3.16)

project(fakerm)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

set(SOURCES
    src/main.cpp
    src/fake_shells.cpp
    src/docker_shell.cpp
)

set(EMBEDDED_IMAGE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_images.hpp")
add_custom_command(
    OUTPUT "${EMBEDDED_IMAGE_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/container/bash-only/embed_images.py"
            --amd64 "${CMAKE_CURRENT_SOURCE_DIR}/container/bash-only/images/bash-only-linux-amd64.tar.gz"
            --arm64 "${CMAKE_CURRENT_SOURCE_DIR}/container/bash-only/images/bash-only-linux-arm64.tar.gz"
            --output "${EMBEDDED_IMAGE_HEADER}"
    DEPENDS
        container/bash-only/embed_images.py
        container/bash-only/images/bash-only-linux-amd64.tar.gz
        container/bash-only/images/bash-only-linux-arm64.tar.gz
    VERBATIM
)

add_executable(fakerm ${SOURCES} "${EMBEDDED_IMAGE_HEADER}")
target_include_directories(fakerm PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

install(TARGETS fakerm RUNTIME DESTINATION bin)
