#include "bookmarks.h"
#include "utils.h"
#include <fstream>
#include <sstream>
#include <iostream>

namespace ctyftp {

BookmarkManager::BookmarkManager() {
    load();
}

std::string BookmarkManager::get_config_path() {
    std::string home = get_home_directory();
    if (home.empty()) return "";

    std::string config_dir = join_path(home, ".ctyftp");
    if (!file_exists(config_dir)) {
        create_directory(config_dir);
    }

    return join_path(config_dir, "connections.conf");
}

bool BookmarkManager::load() {
    std::string path = get_config_path();
    if (path.empty() || !file_exists(path)) {
        return true; // No config file yet, not an error
    }

    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parse_config(buffer.str());
}

bool BookmarkManager::save() const {
    std::string path = get_config_path();
    if (path.empty()) {
        return false;
    }

    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    file << serialize_config();
    return true;
}

bool BookmarkManager::add_connection(const std::string& name,
                                    const ConnectionConfig& config) {
    connections_[name] = config;
    return save();
}

bool BookmarkManager::remove_connection(const std::string& name) {
    auto it = connections_.find(name);
    if (it == connections_.end()) {
        return false;
    }

    connections_.erase(it);
    return save();
}

std::optional<ConnectionConfig> BookmarkManager::get_connection(const std::string& name) const {
    auto it = connections_.find(name);
    if (it == connections_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<std::string> BookmarkManager::list_names() const {
    std::vector<std::string> names;
    for (const auto& pair : connections_) {
        names.push_back(pair.first);
    }
    return names;
}

bool BookmarkManager::parse_config(const std::string& content) {
    connections_.clear();

    std::istringstream iss(content);
    std::string line;
    std::string current_name;
    ConnectionConfig current_config;

    while (std::getline(iss, line)) {
        line = trim(line);

        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // Section header [name]
        if (line[0] == '[' && line.back() == ']') {
            // Save previous connection if exists
            if (!current_name.empty()) {
                connections_[current_name] = current_config;
            }

            current_name = line.substr(1, line.length() - 2);
            current_config = ConnectionConfig{};
            continue;
        }

        // Key = value
        size_t eq_pos = line.find('=');
        if (eq_pos == std::string::npos) {
            continue;
        }

        std::string key = trim(line.substr(0, eq_pos));
        std::string value = trim(line.substr(eq_pos + 1));

        if (key == "protocol") {
            current_config.protocol = string_to_protocol(value);
        } else if (key == "host") {
            current_config.host = value;
        } else if (key == "port") {
            current_config.port = std::stoi(value);
        } else if (key == "user") {
            current_config.user = value;
        } else if (key == "description") {
            current_config.description = value;
        }
    }

    // Save last connection
    if (!current_name.empty()) {
        connections_[current_name] = current_config;
    }

    return true;
}

std::string BookmarkManager::serialize_config() const {
    std::ostringstream oss;

    oss << "# CtyFTP Saved Connections\n";
    oss << "# Generated automatically - do not edit manually\n\n";

    for (const auto& pair : connections_) {
        const std::string& name = pair.first;
        const ConnectionConfig& config = pair.second;

        oss << "[" << name << "]\n";
        oss << "protocol = " << protocol_to_string(config.protocol) << "\n";
        oss << "host = " << config.host << "\n";
        oss << "port = " << config.port << "\n";
        oss << "user = " << config.user << "\n";

        if (!config.description.empty()) {
            oss << "description = " << config.description << "\n";
        }

        oss << "\n";
    }

    return oss.str();
}

} // namespace ctyftp
