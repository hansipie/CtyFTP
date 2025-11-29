#include "common.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <ctime>

namespace ctyftp {

std::string protocol_to_string(Protocol proto) {
    switch (proto) {
        case Protocol::FTP:  return "ftp";
        case Protocol::FTPS: return "ftps";
        case Protocol::SFTP: return "sftp";
        default: return "unknown";
    }
}

Protocol string_to_protocol(const std::string& str) {
    std::string lower = str;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    if (lower == "ftp") return Protocol::FTP;
    if (lower == "ftps") return Protocol::FTPS;
    if (lower == "sftp") return Protocol::SFTP;

    return Protocol::FTP; // default
}

std::string format_size(size_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unit_index = 0;
    double size = static_cast<double>(bytes);

    while (size >= 1024.0 && unit_index < 4) {
        size /= 1024.0;
        unit_index++;
    }

    std::ostringstream oss;
    if (unit_index == 0) {
        oss << static_cast<size_t>(size) << " " << units[unit_index];
    } else {
        oss << std::fixed << std::setprecision(2) << size << " " << units[unit_index];
    }
    return oss.str();
}

std::string format_time(std::time_t time) {
    char buffer[100];
    std::tm* tm_info = std::localtime(&time);

    std::time_t now = std::time(nullptr);
    double diff = std::difftime(now, time);

    // If less than 6 months old, show month and day
    if (diff < 6 * 30 * 24 * 60 * 60) {
        std::strftime(buffer, sizeof(buffer), "%b %d %H:%M", tm_info);
    } else {
        std::strftime(buffer, sizeof(buffer), "%b %d  %Y", tm_info);
    }

    return buffer;
}

std::vector<std::string> split_string(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::string token;
    std::istringstream token_stream(str);

    while (std::getline(token_stream, token, delimiter)) {
        tokens.push_back(token);
    }

    return tokens;
}

std::string trim(const std::string& str) {
    auto start = str.begin();
    while (start != str.end() && std::isspace(*start)) {
        start++;
    }

    auto end = str.end();
    do {
        end--;
    } while (std::distance(start, end) > 0 && std::isspace(*end));

    return std::string(start, end + 1);
}

bool matches_pattern(const std::string& filename, const std::string& pattern) {
    size_t i = 0, j = 0;
    size_t star_idx = std::string::npos;
    size_t match_idx = 0;

    while (i < filename.length()) {
        if (j < pattern.length() && (pattern[j] == '?' || pattern[j] == filename[i])) {
            i++;
            j++;
        } else if (j < pattern.length() && pattern[j] == '*') {
            star_idx = j;
            match_idx = i;
            j++;
        } else if (star_idx != std::string::npos) {
            j = star_idx + 1;
            match_idx++;
            i = match_idx;
        } else {
            return false;
        }
    }

    while (j < pattern.length() && pattern[j] == '*') {
        j++;
    }

    return j == pattern.length();
}

} // namespace ctyftp
