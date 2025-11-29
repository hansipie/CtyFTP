#ifndef CTYFTP_BOOKMARKS_H
#define CTYFTP_BOOKMARKS_H

#include "common.h"
#include <map>
#include <optional>

namespace ctyftp {

class BookmarkManager {
public:
    BookmarkManager();
    ~BookmarkManager() = default;

    // Load/save bookmarks
    bool load();
    bool save() const;

    // Bookmark operations
    bool add_connection(const std::string& name, const ConnectionConfig& config);
    bool remove_connection(const std::string& name);
    std::optional<ConnectionConfig> get_connection(const std::string& name) const;
    std::vector<std::string> list_names() const;

    // Get config file path
    static std::string get_config_path();

private:
    std::map<std::string, ConnectionConfig> connections_;

    // Parse/serialize config
    bool parse_config(const std::string& content);
    std::string serialize_config() const;
};

} // namespace ctyftp

#endif // CTYFTP_BOOKMARKS_H
