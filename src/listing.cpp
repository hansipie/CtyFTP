#include "listing.h"
#include "utils.h"
#include <sstream>
#include <iomanip>
#include <algorithm>

namespace ctyftp {

std::string ListingFormatter::get_file_icon(const FileInfo& file) const {
    if (file.is_directory) {
        return "📁";
    }

    std::string name_lower = to_lower(file.name);

    // Archive files
    if (ends_with(name_lower, ".zip") || ends_with(name_lower, ".tar") ||
        ends_with(name_lower, ".gz") || ends_with(name_lower, ".rar") ||
        ends_with(name_lower, ".7z")) {
        return "📦";
    }

    // Image files
    if (ends_with(name_lower, ".jpg") || ends_with(name_lower, ".jpeg") ||
        ends_with(name_lower, ".png") || ends_with(name_lower, ".gif") ||
        ends_with(name_lower, ".bmp") || ends_with(name_lower, ".svg")) {
        return "🖼️";
    }

    // Document files
    if (ends_with(name_lower, ".pdf") || ends_with(name_lower, ".doc") ||
        ends_with(name_lower, ".docx") || ends_with(name_lower, ".txt") ||
        ends_with(name_lower, ".md")) {
        return "📄";
    }

    // Code files
    if (ends_with(name_lower, ".cpp") || ends_with(name_lower, ".c") ||
        ends_with(name_lower, ".h") || ends_with(name_lower, ".hpp") ||
        ends_with(name_lower, ".py") || ends_with(name_lower, ".js") ||
        ends_with(name_lower, ".ts") || ends_with(name_lower, ".java") ||
        ends_with(name_lower, ".rs") || ends_with(name_lower, ".go")) {
        return "📝";
    }

    return "📃";
}

std::vector<FileInfo> ListingFormatter::sort_files(std::vector<FileInfo> files) const {
    switch (sort_mode_) {
        case SortMode::SIZE:
            std::sort(files.begin(), files.end(),
                     [](const FileInfo& a, const FileInfo& b) {
                         return a.size > b.size;
                     });
            break;

        case SortMode::TIME:
            std::sort(files.begin(), files.end(),
                     [](const FileInfo& a, const FileInfo& b) {
                         return a.modified_time > b.modified_time;
                     });
            break;

        case SortMode::NAME:
        default:
            std::sort(files.begin(), files.end(),
                     [](const FileInfo& a, const FileInfo& b) {
                         // Directories first
                         if (a.is_directory != b.is_directory) {
                             return a.is_directory;
                         }
                         return a.name < b.name;
                     });
            break;
    }

    return files;
}

std::string ListingFormatter::format_long_entry(const FileInfo& file,
                                                size_t max_size_width) const {
    std::ostringstream oss;

    // Icon
    oss << get_file_icon(file) << " ";

    // Permissions
    if (!file.permissions.empty()) {
        oss << file.permissions << " ";
    } else {
        oss << (file.is_directory ? "drwxr-xr-x" : "-rw-r--r--") << " ";
    }

    // Size (right-aligned)
    std::string size_str = format_size(file.size);
    oss << std::setw(max_size_width) << std::right << size_str << " ";

    // Modified time
    oss << format_time(file.modified_time) << " ";

    // Name (colored)
    if (file.is_directory) {
        oss << colors::BLUE << colors::BOLD << file.name << colors::RESET;
    } else {
        oss << file.name;
    }

    return oss.str();
}

std::string ListingFormatter::format_short_entry(const FileInfo& file) const {
    std::ostringstream oss;

    oss << get_file_icon(file) << " ";

    if (file.is_directory) {
        oss << colors::BLUE << colors::BOLD << file.name << colors::RESET;
    } else {
        oss << file.name;
    }

    return oss.str();
}

std::string ListingFormatter::format(const std::vector<FileInfo>& files) const {
    if (files.empty()) {
        return colors::DIM + "No files found" + colors::RESET;
    }

    std::vector<FileInfo> sorted = sort_files(files);
    std::ostringstream oss;

    if (long_format_) {
        // Find max size width for alignment
        size_t max_size_width = 0;
        for (const auto& file : sorted) {
            size_t width = format_size(file.size).length();
            if (width > max_size_width) {
                max_size_width = width;
            }
        }

        for (const auto& file : sorted) {
            oss << format_long_entry(file, max_size_width) << "\n";
        }
    } else {
        // Simple multi-column format
        for (const auto& file : sorted) {
            oss << format_short_entry(file) << "\n";
        }
    }

    return oss.str();
}

} // namespace ctyftp
