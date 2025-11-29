# CtyFTP

![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![License](https://img.shields.io/badge/license-MIT-blue.svg)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20%7C%20macOS-lightgrey.svg)

**A modern, feature-rich FTP/FTPS/SFTP command-line client written in C++.**

CtyFTP is a powerful terminal-based file transfer client designed for developers and system administrators. It combines the robustness of C++ with a modern, user-friendly interface featuring command history, colorized output, and robust error handling.

> This project is a C++ implementation inspired by [RustyFTP](https://github.com/yourusername/rustyftp), demonstrating modern C++ programming patterns, network protocols, and CLI design.

---

## Features

### Protocol Support

- **FTP**: Standard File Transfer Protocol support
- **FTPS**: Secure FTP over TLS/SSL (via libcurl)
- **SFTP**: SSH File Transfer Protocol (via libssh)

### User Interface

- **Interactive REPL**: Full shell-like experience with command history
- **Colorized Output**: Visual feedback with ANSI color codes
- **Smart Suggestions**: "Did you mean...?" suggestions for mistyped commands

### Core Capabilities

- **Directory Operations**: Navigate and manipulate remote file systems
- **File Transfers**: Upload and download files with progress tracking
- **Bookmarks**: Save and manage favorite connections
- **Local Commands**: Manage local directory alongside remote operations

---

## Building

### Prerequisites

- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.15 or later
- libcurl (for FTP/FTPS support)
- libssh (optional, for SFTP support)

### Ubuntu/Debian

```bash
sudo apt-get install build-essential cmake libcurl4-openssl-dev libssh-dev
```

### macOS

```bash
brew install cmake curl libssh
```

### Building from Source

```bash
git clone https://github.com/yourusername/ctyftp.git
cd ctyftp
mkdir build && cd build
cmake ..
make
sudo make install
```

The binary will be available as `ctyftp`.

---

## Quick Start

### Connecting

```bash
# Connect to FTP server
ctyftp ftp --host ftp.example.com --user myuser

# Connect to FTPS server (secure)
ctyftp ftp --host ftp.example.com --user myuser --secure

# Connect to SFTP server
ctyftp sftp --host sftp.example.com --user myuser
```

### Common Commands

Once connected, you'll have an interactive shell:

| Command | Description | Example |
|---------|-------------|---------|
| `ls [-l]` | List remote files | `ls -l` |
| `cd <path>` | Change remote directory | `cd /var/www` |
| `pwd` | Print remote working directory | `pwd` |
| `lcd <path>` | Change local directory | `lcd ~/downloads` |
| `lpwd` | Print local working directory | `lpwd` |
| `get <file>` | Download file | `get backup.zip` |
| `put <file>` | Upload file | `put document.pdf` |
| `delete <file>` | Delete remote file | `delete oldfile.txt` |
| `mkdir <dir>` | Create directory | `mkdir newdir` |
| `rmdir <dir>` | Remove directory | `rmdir olddir` |
| `rename <from> <to>` | Rename file | `rename old.txt new.txt` |
| `stat <file>` | File information (SFTP) | `stat file.txt` |
| `help` | Show help | `help` |
| `quit` | Exit | `quit` |

### Managing Bookmarks

Save frequently used connections:

```bash
# In the REPL, save current connection
ftp> save-connection myserver

# Later, connect using the saved bookmark
ctyftp connect myserver

# List all saved connections
ctyftp list-connections

# Remove a saved connection
ctyftp remove-connection myserver
```

---

## Configuration

Connection bookmarks are stored in `~/.ctyftp/connections.conf`.

Command history is stored in `~/.ctyftp/history`.

---

## Architecture

The project is organized into modular components:

- **main.cpp**: Entry point and command-line argument parsing
- **ftp_client**: FTP/FTPS implementation using libcurl
- **sftp_client**: SFTP implementation using libssh
- **bookmarks**: Connection storage and management
- **command_parser**: Command parsing and history
- **listing**: File listing formatting
- **progress**: Progress bar implementation
- **transfer_manager**: Background transfer management
- **utils**: Common utilities and helpers

---

## Command-Line Options

### FTP Mode

```bash
ctyftp ftp [options]
  -h, --host <host>       Server hostname or IP
  -p, --port <port>       Port number (default: 21)
  -u, --user <user>       Username
  -s, --secure            Use FTPS
  -v, --verbose           Enable verbose output
```

### SFTP Mode

```bash
ctyftp sftp [options]
  -h, --host <host>       Server hostname or IP
  -p, --port <port>       Port number (default: 22)
  -u, --user <user>       Username
  -v, --verbose           Enable verbose output
```

### Connection Management

```bash
ctyftp connect <name>              # Connect using saved bookmark
ctyftp list-connections            # List all saved connections
ctyftp remove-connection <name>    # Remove a saved connection
```

---

## Examples

### FTP Connection

```bash
# Connect to an FTP server
$ ctyftp ftp --host ftp.example.com --user john
Password: ****

ftp:/home/john> ls -l
📁 drwxr-xr-x   4.0 KB  Nov 29 10:30  documents
📄 -rw-r--r--   1.2 MB  Nov 28 15:45  report.pdf
📝 -rw-r--r--  15.3 KB  Nov 27 09:12  notes.txt

ftp:/home/john> get report.pdf
Downloaded report.pdf to report.pdf

ftp:/home/john> quit
Goodbye!
```

### SFTP Connection

```bash
# Connect to an SFTP server
$ ctyftp sftp --host sftp.example.com --user admin
Password: ****

sftp:/home/admin> stat backup.tar.gz
  File: backup.tar.gz
  Type: file
  Size: 125.4 MB (131523584 bytes)
  Permissions: -rw-r--r--
  Modified: Nov 28 22:15

sftp:/home/admin> get backup.tar.gz
Downloaded backup.tar.gz to backup.tar.gz

sftp:/home/admin> quit
Goodbye!
```

---

## Differences from RustyFTP

This C++ implementation differs from the original RustyFTP in several ways:

- Uses libcurl for FTP/FTPS instead of suppaftp
- Uses libssh for SFTP instead of ssh2
- Simpler argument parsing (no clap equivalent)
- No background transfer support (yet)
- No wildcard mget/mput support (yet)
- Platform-specific implementations for some features

---

## Contributing

Contributions are welcome! Please feel free to submit issues or pull requests.

1. Fork the repository
2. Create your feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes (`git commit -m 'Add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing-feature`)
5. Open a Pull Request

---

## License

Distributed under the MIT License. See `LICENSE` for more information.

---

## Acknowledgments

- Inspired by [RustyFTP](https://github.com/yourusername/rustyftp)
- Built with [libcurl](https://curl.se/libcurl/)
- SFTP support via [libssh](https://www.libssh.org/)

---

Built with C++ 💻
