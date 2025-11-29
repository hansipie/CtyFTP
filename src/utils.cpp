#include "utils.h"
#include "common.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <cstring>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define getcwd _getcwd
#define chdir _chdir
#else
#include <pwd.h>
#endif

namespace ctyftp {

// String utilities
std::string to_lower(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(),
                  [](unsigned char c) { return std::tolower(c); });
    return result;
}

std::string to_upper(const std::string& str) {
    std::string result = str;
    std::transform(result.begin(), result.end(), result.begin(),
                  [](unsigned char c) { return std::toupper(c); });
    return result;
}

bool starts_with(const std::string& str, const std::string& prefix) {
    return str.size() >= prefix.size() &&
           str.compare(0, prefix.size(), prefix) == 0;
}

bool ends_with(const std::string& str, const std::string& suffix) {
    return str.size() >= suffix.size() &&
           str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

// Path utilities
std::string join_path(const std::string& part1, const std::string& part2) {
    if (part1.empty()) return part2;
    if (part2.empty()) return part1;

    if (part1.back() == '/' || part2.front() == '/') {
        return part1 + part2;
    }
    return part1 + "/" + part2;
}

std::string normalize_path(const std::string& path) {
    if (path.empty()) return ".";

    std::vector<std::string> components;
    std::string current;

    for (char c : path) {
        if (c == '/') {
            if (!current.empty()) {
                if (current == "..") {
                    if (!components.empty() && components.back() != "..") {
                        components.pop_back();
                    } else {
                        components.push_back(current);
                    }
                } else if (current != ".") {
                    components.push_back(current);
                }
                current.clear();
            }
        } else {
            current += c;
        }
    }

    if (!current.empty()) {
        if (current == "..") {
            if (!components.empty() && components.back() != "..") {
                components.pop_back();
            } else {
                components.push_back(current);
            }
        } else if (current != ".") {
            components.push_back(current);
        }
    }

    if (components.empty()) {
        return path[0] == '/' ? "/" : ".";
    }

    std::string result;
    if (path[0] == '/') result = "/";

    for (size_t i = 0; i < components.size(); ++i) {
        if (i > 0) result += "/";
        result += components[i];
    }

    return result;
}

std::string basename(const std::string& path) {
    size_t pos = path.find_last_of('/');
    if (pos == std::string::npos) {
        return path;
    }
    return path.substr(pos + 1);
}

std::string dirname(const std::string& path) {
    size_t pos = path.find_last_of('/');
    if (pos == std::string::npos) {
        return ".";
    }
    if (pos == 0) {
        return "/";
    }
    return path.substr(0, pos);
}

bool is_absolute_path(const std::string& path) {
    return !path.empty() && path[0] == '/';
}

// File system utilities
bool file_exists(const std::string& path) {
    struct stat buffer;
    return (stat(path.c_str(), &buffer) == 0);
}

bool is_directory(const std::string& path) {
    struct stat buffer;
    if (stat(path.c_str(), &buffer) != 0) {
        return false;
    }
    return S_ISDIR(buffer.st_mode);
}

size_t file_size(const std::string& path) {
    struct stat buffer;
    if (stat(path.c_str(), &buffer) != 0) {
        return 0;
    }
    return buffer.st_size;
}

std::vector<std::string> list_directory(const std::string& path) {
    std::vector<std::string> files;

    DIR* dir = opendir(path.c_str());
    if (!dir) return files;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name != "." && name != "..") {
            files.push_back(name);
        }
    }
    closedir(dir);

    return files;
}

bool create_directory(const std::string& path) {
#ifdef _WIN32
    return _mkdir(path.c_str()) == 0;
#else
    return mkdir(path.c_str(), 0755) == 0;
#endif
}

std::string get_home_directory() {
#ifdef _WIN32
    const char* home = getenv("USERPROFILE");
    if (!home) home = getenv("HOMEDRIVE");
    return home ? home : "";
#else
    const char* home = getenv("HOME");
    if (home) return home;

    struct passwd* pw = getpwuid(getuid());
    return pw ? pw->pw_dir : "";
#endif
}

std::string get_current_directory() {
    char buffer[4096];
    if (getcwd(buffer, sizeof(buffer)) != nullptr) {
        return buffer;
    }
    return "";
}

bool change_current_directory(const std::string& path) {
    return chdir(path.c_str()) == 0;
}

// Wildcard matching
std::vector<std::string> expand_wildcards(const std::string& pattern,
                                         const std::vector<std::string>& files) {
    std::vector<std::string> matches;

    for (const auto& file : files) {
        if (matches_pattern(file, pattern)) {
            matches.push_back(file);
        }
    }

    return matches;
}

// Input utilities
bool confirm_action(const std::string& message) {
    std::cout << message << " (y/n): ";
    std::string response;
    std::getline(std::cin, response);

    return !response.empty() && (response[0] == 'y' || response[0] == 'Y');
}

// Terminal utilities
bool is_terminal_color_supported() {
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return false;

    DWORD mode = 0;
    if (!GetConsoleMode(hOut, &mode)) return false;

    mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    return SetConsoleMode(hOut, mode);
#else
    const char* term = getenv("TERM");
    return term && std::strcmp(term, "dumb") != 0;
#endif
}

void clear_line() {
    std::cout << "\r\033[K" << std::flush;
}

void move_cursor_up(int lines) {
    if (lines > 0) {
        std::cout << "\033[" << lines << "A" << std::flush;
    }
}

} // namespace ctyftp
