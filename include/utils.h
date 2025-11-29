#ifndef CTYFTP_UTILS_H
#define CTYFTP_UTILS_H

#include <string>
#include <vector>

namespace ctyftp {

// String utilities
std::string to_lower(const std::string& str);
std::string to_upper(const std::string& str);
bool starts_with(const std::string& str, const std::string& prefix);
bool ends_with(const std::string& str, const std::string& suffix);

// Path utilities
std::string join_path(const std::string& part1, const std::string& part2);
std::string normalize_path(const std::string& path);
std::string basename(const std::string& path);
std::string dirname(const std::string& path);
bool is_absolute_path(const std::string& path);

// File system utilities
bool file_exists(const std::string& path);
bool is_directory(const std::string& path);
size_t file_size(const std::string& path);
std::vector<std::string> list_directory(const std::string& path);
bool create_directory(const std::string& path);
std::string get_home_directory();
std::string get_current_directory();
bool change_current_directory(const std::string& path);

// Wildcard matching
std::vector<std::string> expand_wildcards(const std::string& pattern,
                                         const std::vector<std::string>& files);

// Input utilities
bool confirm_action(const std::string& message);

// Terminal utilities
bool is_terminal_color_supported();
void clear_line();
void move_cursor_up(int lines);

} // namespace ctyftp

#endif // CTYFTP_UTILS_H
