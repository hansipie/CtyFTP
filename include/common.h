#ifndef CTYFTP_COMMON_H
#define CTYFTP_COMMON_H

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <chrono>

namespace ctyftp {

// Protocol types
enum class Protocol {
    FTP,
    FTPS,
    SFTP
};

// File information structure
struct FileInfo {
    std::string name;
    bool is_directory;
    size_t size;
    std::time_t modified_time;
    std::string permissions;
};

// Transfer progress callback
using ProgressCallback = std::function<void(size_t downloaded, size_t total)>;

// Connection configuration
struct ConnectionConfig {
    Protocol protocol;
    std::string host;
    uint16_t port;
    std::string user;
    std::string description;
};

// Color codes for terminal output
namespace colors {
    const std::string RESET = "\033[0m";
    const std::string RED = "\033[31m";
    const std::string GREEN = "\033[32m";
    const std::string YELLOW = "\033[33m";
    const std::string BLUE = "\033[34m";
    const std::string MAGENTA = "\033[35m";
    const std::string CYAN = "\033[36m";
    const std::string BOLD = "\033[1m";
    const std::string DIM = "\033[2m";
}

// Utility functions
std::string protocol_to_string(Protocol proto);
Protocol string_to_protocol(const std::string& str);
std::string format_size(size_t bytes);
std::string format_time(std::time_t time);
std::vector<std::string> split_string(const std::string& str, char delimiter);
std::string trim(const std::string& str);
bool matches_pattern(const std::string& filename, const std::string& pattern);

} // namespace ctyftp

#endif // CTYFTP_COMMON_H
