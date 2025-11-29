# Building CtyFTP

This guide covers building CtyFTP from source on different platforms.

## Prerequisites

### All Platforms

- C++17 compatible compiler
- CMake 3.15 or later
- libcurl (required for FTP/FTPS)
- libssh (optional for SFTP support)

### Ubuntu/Debian

```bash
sudo apt-get update
sudo apt-get install -y \
    build-essential \
    cmake \
    libcurl4-openssl-dev \
    libssh-dev \
    pkg-config
```

### Fedora/RHEL/CentOS

```bash
sudo dnf install -y \
    gcc-c++ \
    cmake \
    libcurl-devel \
    libssh-devel \
    pkgconfig
```

### macOS

```bash
brew install cmake curl libssh pkg-config
```

### Windows

1. Install Visual Studio 2017 or later with C++ support
2. Install [CMake](https://cmake.org/download/)
3. Install [vcpkg](https://github.com/microsoft/vcpkg)

```powershell
vcpkg install curl libssh
```

## Building

### Linux/macOS

```bash
# Clone the repository
git clone https://github.com/yourusername/ctyftp.git
cd ctyftp

# Create build directory
mkdir build
cd build

# Configure
cmake ..

# Build
make -j$(nproc)

# Optional: Install
sudo make install
```

### Building without SFTP support

If you don't have libssh installed, the build will automatically disable SFTP support:

```bash
cmake ..
make
```

### Building with verbose output

```bash
cmake .. -DCMAKE_VERBOSE_MAKEFILE=ON
make VERBOSE=1
```

### Custom installation prefix

```bash
cmake .. -DCMAKE_INSTALL_PREFIX=/usr/local
make
sudo make install
```

### Building for debugging

```bash
cmake .. -DCMAKE_BUILD_TYPE=Debug
make
```

### Building for release with optimizations

```bash
cmake .. -DCMAKE_BUILD_TYPE=Release
make
```

## Windows Build

Using Visual Studio:

```powershell
# Clone the repository
git clone https://github.com/yourusername/ctyftp.git
cd ctyftp

# Create build directory
mkdir build
cd build

# Configure with vcpkg
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake

# Build
cmake --build . --config Release
```

## Testing the Build

After building, test the binary:

```bash
# From the build directory
./ctyftp --help

# Or if installed
ctyftp --help
```

## Troubleshooting

### libcurl not found

Make sure libcurl development files are installed:

```bash
# Ubuntu/Debian
sudo apt-get install libcurl4-openssl-dev

# Fedora/RHEL
sudo dnf install libcurl-devel

# macOS
brew install curl
```

### libssh not found

If you want SFTP support, install libssh:

```bash
# Ubuntu/Debian
sudo apt-get install libssh-dev

# Fedora/RHEL
sudo dnf install libssh-devel

# macOS
brew install libssh
```

If you don't need SFTP, the build will continue without it.

### CMake version too old

Update CMake to at least version 3.15:

```bash
# Ubuntu/Debian (if available in repos)
sudo apt-get install cmake

# Or download from https://cmake.org/download/

# macOS
brew upgrade cmake
```

## Cross-Compilation

### For ARM (Raspberry Pi, etc.)

```bash
cmake .. \
    -DCMAKE_SYSTEM_NAME=Linux \
    -DCMAKE_SYSTEM_PROCESSOR=arm \
    -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc \
    -DCMAKE_CXX_COMPILER=arm-linux-gnueabihf-g++
make
```

## Static Linking

To create a fully static binary:

```bash
cmake .. \
    -DCMAKE_EXE_LINKER_FLAGS="-static" \
    -DBUILD_SHARED_LIBS=OFF
make
```

Note: Static linking may not work on all platforms and may require static versions of libraries.
