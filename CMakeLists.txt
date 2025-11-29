cmake_minimum_required(VERSION 3.15)
project(CtyFTP VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Find required packages
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

# Optional: Find libssh for SFTP support
find_package(PkgConfig)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(LIBSSH libssh)
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CURL_INCLUDE_DIRS})
if(LIBSSH_FOUND)
    include_directories(${LIBSSH_INCLUDE_DIRS})
    add_definitions(-DHAVE_LIBSSH)
endif()

# Source files
set(SOURCES
    src/main.cpp
    src/common.cpp
    src/utils.cpp
    src/progress.cpp
    src/listing.cpp
    src/bookmarks.cpp
    src/command_parser.cpp
    src/transfer_manager.cpp
    src/ftp_client.cpp
)

# Add SFTP client if libssh is available
if(LIBSSH_FOUND)
    list(APPEND SOURCES src/sftp_client.cpp)
endif()

# Executable
add_executable(ctyftp ${SOURCES})

# Link libraries
target_link_libraries(ctyftp
    ${CURL_LIBRARIES}
    Threads::Threads
)

if(LIBSSH_FOUND)
    target_link_libraries(ctyftp ${LIBSSH_LIBRARIES})
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(ctyftp PRIVATE /W4)
else()
    target_compile_options(ctyftp PRIVATE -Wall -Wextra -pedantic)
endif()

# Install target
install(TARGETS ctyftp DESTINATION bin)
