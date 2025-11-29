#ifndef CTYFTP_LISTING_H
#define CTYFTP_LISTING_H

#include "common.h"

namespace ctyftp {

enum class SortMode {
    NAME,
    SIZE,
    TIME
};

class ListingFormatter {
public:
    ListingFormatter() : long_format_(false), sort_mode_(SortMode::NAME) {}

    // Configuration
    void set_long_format(bool enable) { long_format_ = enable; }
    void set_sort_mode(SortMode mode) { sort_mode_ = mode; }

    // Format file listing
    std::string format(const std::vector<FileInfo>& files) const;

private:
    bool long_format_;
    SortMode sort_mode_;

    // Helper methods
    std::string get_file_icon(const FileInfo& file) const;
    std::string format_long_entry(const FileInfo& file, size_t max_size_width) const;
    std::string format_short_entry(const FileInfo& file) const;
    std::vector<FileInfo> sort_files(std::vector<FileInfo> files) const;
};

} // namespace ctyftp

#endif // CTYFTP_LISTING_H
