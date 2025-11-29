# CtyFTP Architecture

This document describes the architecture and design of CtyFTP.

## Overview

CtyFTP is organized into modular components, each with specific responsibilities. The architecture follows object-oriented principles with clear separation of concerns.

## Component Diagram

```
┌─────────────────────────────────────────────────────────┐
│                        main.cpp                         │
│              (CLI argument parsing & routing)           │
└──────────────────────┬──────────────────────────────────┘
                       │
       ┌───────────────┼───────────────┐
       │               │               │
       ▼               ▼               ▼
┌─────────────┐ ┌─────────────┐ ┌─────────────┐
│ FTPClient   │ │ SFTPClient  │ │ Bookmarks   │
│  (libcurl)  │ │  (libssh)   │ │  Manager    │
└──────┬──────┘ └──────┬──────┘ └──────┬──────┘
       │               │               │
       └───────────────┴───────────────┘
                       │
       ┌───────────────┼───────────────┬──────────────┐
       │               │               │              │
       ▼               ▼               ▼              ▼
┌─────────────┐ ┌─────────────┐ ┌───────────┐ ┌──────────┐
│  Command    │ │  Listing    │ │ Progress  │ │ Transfer │
│  Parser     │ │  Formatter  │ │   Bar     │ │ Manager  │
└─────────────┘ └─────────────┘ └───────────┘ └──────────┘
       │               │               │              │
       └───────────────┴───────────────┴──────────────┘
                       │
                       ▼
                ┌─────────────┐
                │    Utils    │
                │   Common    │
                └─────────────┘
```

## Core Components

### main.cpp

**Responsibility**: Application entry point and command-line interface.

**Key Functions**:
- Parse command-line arguments
- Route to appropriate protocol handler
- Manage bookmark operations
- Display help and usage information

**Dependencies**: All other components

---

### FTPClient

**Responsibility**: FTP/FTPS protocol implementation.

**Key Features**:
- Connection management
- Directory operations (ls, cd, pwd, mkdir, rmdir)
- File transfers (get, put)
- File operations (delete, rename)
- FTPS support via TLS/SSL

**Implementation**: Uses libcurl for all FTP operations.

**Header**: `include/ftp_client.h`
**Source**: `src/ftp_client.cpp`

**Key Methods**:
```cpp
bool connect(const std::string& username, const std::string& password);
std::vector<FileInfo> list(const std::string& path);
bool get(const std::string& remote, const std::string& local, ProgressCallback progress);
bool put(const std::string& local, const std::string& remote, ProgressCallback progress);
```

---

### SFTPClient

**Responsibility**: SFTP protocol implementation.

**Key Features**:
- SSH connection and authentication
- Directory operations
- File transfers
- File metadata (stat)

**Implementation**: Uses libssh for SSH and SFTP operations.

**Header**: `include/sftp_client.h`
**Source**: `src/sftp_client.cpp`

**Conditional Compilation**: Only compiled if `HAVE_LIBSSH` is defined.

**Key Methods**:
```cpp
bool connect(const std::string& username, const std::string& password);
std::vector<FileInfo> list(const std::string& path);
std::optional<FileInfo> stat(const std::string& filename);
```

---

### BookmarkManager

**Responsibility**: Connection bookmark storage and retrieval.

**Key Features**:
- Save/load connections from disk
- Add/remove/list bookmarks
- Simple INI-style configuration format

**Storage Location**: `~/.ctyftp/connections.conf`

**Header**: `include/bookmarks.h`
**Source**: `src/bookmarks.cpp`

**Configuration Format**:
```ini
[myserver]
protocol = ftp
host = ftp.example.com
port = 21
user = john
description = Production FTP server
```

---

### CommandParser

**Responsibility**: Parse and process user commands in the REPL.

**Key Features**:
- Command parsing with argument support
- Command history management
- "Did you mean...?" suggestions using Jaro-Winkler similarity
- Background execution support (commands ending with `&`)

**Header**: `include/command_parser.h`
**Source**: `src/command_parser.cpp`

**History Location**: `~/.ctyftp/history`

---

### ListingFormatter

**Responsibility**: Format directory listings for display.

**Key Features**:
- Long format (`-l`) with permissions, size, and date
- Sorting by name, size, or time
- File type icons (directories, archives, images, etc.)
- Colorized output

**Header**: `include/listing.h`
**Source**: `src/listing.cpp`

---

### ProgressBar

**Responsibility**: Display transfer progress.

**Key Features**:
- Progress bar visualization
- Speed calculation
- ETA estimation
- Keyboard input detection (ESC to cancel, Ctrl+B for background)

**Header**: `include/progress.h`
**Source**: `src/progress.cpp`

**Note**: Currently implemented but not fully integrated with file transfers.

---

### TransferManager

**Responsibility**: Manage background file transfers.

**Key Features**:
- Background transfer execution
- Job tracking and status
- Cancel operations
- Thread-safe job management

**Header**: `include/transfer_manager.h`
**Source**: `src/transfer_manager.cpp`

**Note**: Framework implemented but not yet integrated into FTP/SFTP clients.

---

### Utilities (utils.h/common.h)

**Responsibility**: Common utility functions.

**Categories**:
- String operations (trim, split, case conversion)
- Path operations (join, normalize, basename, dirname)
- File system operations (exists, directory listing, file size)
- Terminal operations (colors, cursor movement)
- Formatting (size, time)
- Pattern matching (wildcards)

**Headers**: `include/utils.h`, `include/common.h`
**Sources**: `src/utils.cpp`, `src/common.cpp`

---

## Data Flow

### Connection Flow

1. User executes `ctyftp ftp --host example.com --user john`
2. `main.cpp` parses arguments
3. Password is prompted via `get_password()`
4. `FTPClient` instance is created
5. `connect()` establishes connection
6. REPL loop starts via `run_ftp_client()`

### Command Execution Flow

1. User enters command in REPL (e.g., `ls -l`)
2. `CommandParser::parse()` tokenizes command
3. Command is added to history
4. Command handler executes appropriate client method
5. `ListingFormatter` formats output
6. Result displayed to user

### File Transfer Flow

1. User enters `get filename.txt`
2. Client resolves remote path
3. Opens local file for writing
4. Initiates transfer with optional progress callback
5. Data is transferred in chunks
6. Transfer completion message displayed

---

## Threading Model

Currently, CtyFTP is primarily single-threaded with the following exceptions:

- **TransferManager**: Uses worker threads for background transfers (not yet integrated)
- **ProgressBar**: May use non-blocking I/O for keyboard input detection

Future enhancements may include:
- Background transfers with progress updates
- Concurrent multi-file transfers

---

## Error Handling

Error handling follows these patterns:

1. **libcurl errors**: Checked via `CURLcode`, errors printed with `curl_easy_strerror()`
2. **libssh errors**: Checked via return codes, errors retrieved with `ssh_get_error()`
3. **File I/O errors**: Checked with standard C++ patterns (`ifstream::is_open()`, etc.)
4. **User errors**: Displayed with colored error messages

All errors are reported to the user with descriptive messages. Fatal errors cause the REPL to exit gracefully.

---

## Configuration

### Build-time Configuration

- `HAVE_LIBSSH`: Defined by CMake if libssh is found, enables SFTP support

### Runtime Configuration

- `~/.ctyftp/connections.conf`: Saved connections
- `~/.ctyftp/history`: Command history

---

## Protocol Support

### FTP

- **Implementation**: libcurl with `ftp://` URLs
- **Features**: All standard FTP commands
- **Security**: Optional FTPS via TLS/SSL

### FTPS

- **Implementation**: libcurl with `ftps://` URLs and `CURLOPT_USE_SSL`
- **Features**: Same as FTP but encrypted
- **Security**: TLS/SSL encryption with certificate verification

### SFTP

- **Implementation**: libssh with SSH session + SFTP subsystem
- **Features**: SSH authentication, file metadata, full SFTP support
- **Security**: SSH public key or password authentication

---

## Future Architecture Enhancements

1. **Plugin System**: Allow protocol plugins (e.g., WebDAV, S3)
2. **Async I/O**: Non-blocking transfers with progress updates
3. **Connection Pooling**: Reuse connections for multiple operations
4. **Configuration File**: User preferences (default paths, colors, etc.)
5. **Scripting**: Batch command execution from files

---

## Code Style

- **Language**: C++17
- **Naming**:
  - Classes: `PascalCase`
  - Methods/functions: `snake_case`
  - Variables: `snake_case`
  - Constants: `UPPER_SNAKE_CASE`
- **Headers**: Include guards with `CTYFTP_<MODULE>_H` pattern
- **Namespace**: All code in `ctyftp` namespace
- **Comments**: Doxygen-style for public APIs

---

## Dependencies

### Required

- **libcurl**: FTP/FTPS protocol support
- **C++ Standard Library**: Core functionality

### Optional

- **libssh**: SFTP protocol support

### Development

- **CMake**: Build system
- **GCC/Clang/MSVC**: C++17 compiler
- **pkg-config**: Library detection

---

This architecture is designed to be modular, extensible, and maintainable. Each component has clear responsibilities and minimal coupling to other components.
