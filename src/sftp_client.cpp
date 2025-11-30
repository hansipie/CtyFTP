#include "sftp_client.h"

#ifdef HAVE_LIBSSH

#include "utils.h"
#include "listing.h"
#include "command_parser.h"
#include "bookmarks.h"
#include <iostream>
#include <fstream>
#include <cstring>
#include <sys/stat.h>
#include <fcntl.h>

// Windows compatibility for POSIX constants
#ifdef _WIN32
#ifndef S_IRUSR
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRGRP 0040
#define S_IWGRP 0020
#define S_IXGRP 0010
#define S_IROTH 0004
#define S_IWOTH 0002
#define S_IXOTH 0001
#endif
#ifndef O_RDONLY
#define O_RDONLY _O_RDONLY
#define O_WRONLY _O_WRONLY
#define O_CREAT _O_CREAT
#define O_TRUNC _O_TRUNC
#endif
#include <io.h>
#endif

namespace ctyftp {

SFTPClient::SFTPClient(const std::string& host, uint16_t port)
    : host_(host),
      port_(port),
      connected_(false),
      verbose_(false),
      current_dir_("/"),
      session_(nullptr),
      sftp_(nullptr) {
}

SFTPClient::~SFTPClient() {
    disconnect();
}

bool SFTPClient::connect(const std::string& username, const std::string& password) {
    // Create SSH session
    session_ = ssh_new();
    if (!session_) {
        std::cerr << colors::RED << "Failed to create SSH session"
                  << colors::RESET << std::endl;
        return false;
    }

    // Set connection options
    ssh_options_set(session_, SSH_OPTIONS_HOST, host_.c_str());
    ssh_options_set(session_, SSH_OPTIONS_PORT, &port_);
    ssh_options_set(session_, SSH_OPTIONS_USER, username.c_str());

    if (verbose_) {
        int verbosity = SSH_LOG_PROTOCOL;
        ssh_options_set(session_, SSH_OPTIONS_LOG_VERBOSITY, &verbosity);
    }

    // Connect to server
    if (ssh_connect(session_) != SSH_OK) {
        std::cerr << colors::RED << "Connection failed: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        ssh_free(session_);
        session_ = nullptr;
        return false;
    }

    // Authenticate with password
    if (ssh_userauth_password(session_, nullptr, password.c_str()) != SSH_AUTH_SUCCESS) {
        std::cerr << colors::RED << "Authentication failed: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        ssh_disconnect(session_);
        ssh_free(session_);
        session_ = nullptr;
        return false;
    }

    // Initialize SFTP session
    sftp_ = sftp_new(session_);
    if (!sftp_) {
        std::cerr << colors::RED << "Failed to create SFTP session: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        ssh_disconnect(session_);
        ssh_free(session_);
        session_ = nullptr;
        return false;
    }

    if (sftp_init(sftp_) != SSH_OK) {
        std::cerr << colors::RED << "Failed to initialize SFTP: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        sftp_free(sftp_);
        sftp_ = nullptr;
        ssh_disconnect(session_);
        ssh_free(session_);
        session_ = nullptr;
        return false;
    }

    connected_ = true;

    // Get current directory
    char* cwd = sftp_canonicalize_path(sftp_, ".");
    if (cwd) {
        current_dir_ = cwd;
        ssh_string_free_char(cwd);
    }

    return true;
}

void SFTPClient::disconnect() {
    if (sftp_) {
        sftp_free(sftp_);
        sftp_ = nullptr;
    }

    if (session_) {
        ssh_disconnect(session_);
        ssh_free(session_);
        session_ = nullptr;
    }

    connected_ = false;
}

std::string SFTPClient::resolve_path(const std::string& path) const {
    if (path.empty() || path == ".") {
        return current_dir_;
    }

    if (path[0] == '/') {
        return path;
    }

    return join_path(current_dir_, path);
}

std::vector<FileInfo> SFTPClient::list(const std::string& path) {
    std::vector<FileInfo> files;
    std::string full_path = resolve_path(path);

    sftp_dir dir = sftp_opendir(sftp_, full_path.c_str());
    if (!dir) {
        std::cerr << colors::RED << "Cannot open directory: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return files;
    }

    sftp_attributes attr;
    while ((attr = sftp_readdir(sftp_, dir)) != nullptr) {
        std::string name = attr->name;

        if (name != "." && name != "..") {
            FileInfo info;
            info.name = name;
            info.is_directory = (attr->type == SSH_FILEXFER_TYPE_DIRECTORY);
            info.size = attr->size;
            info.modified_time = attr->mtime;

            // Format permissions
            if (attr->permissions) {
                char perms[11];
                snprintf(perms, sizeof(perms), "%c%c%c%c%c%c%c%c%c%c",
                        info.is_directory ? 'd' : '-',
                        (attr->permissions & S_IRUSR) ? 'r' : '-',
                        (attr->permissions & S_IWUSR) ? 'w' : '-',
                        (attr->permissions & S_IXUSR) ? 'x' : '-',
                        (attr->permissions & S_IRGRP) ? 'r' : '-',
                        (attr->permissions & S_IWGRP) ? 'w' : '-',
                        (attr->permissions & S_IXGRP) ? 'x' : '-',
                        (attr->permissions & S_IROTH) ? 'r' : '-',
                        (attr->permissions & S_IWOTH) ? 'w' : '-',
                        (attr->permissions & S_IXOTH) ? 'x' : '-');
                info.permissions = perms;
            }

            files.push_back(info);
        }

        sftp_attributes_free(attr);
    }

    if (!sftp_dir_eof(dir)) {
        std::cerr << colors::RED << "Error reading directory: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
    }

    sftp_closedir(dir);
    return files;
}

bool SFTPClient::change_directory(const std::string& path) {
    std::string new_dir;

    if (path == "..") {
        new_dir = dirname(current_dir_);
    } else {
        new_dir = resolve_path(path);
    }

    // Canonicalize the path
    char* canonical = sftp_canonicalize_path(sftp_, new_dir.c_str());
    if (!canonical) {
        std::cerr << colors::RED << "Invalid path: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    // Check if it's a directory
    sftp_attributes attr = sftp_stat(sftp_, canonical);
    if (!attr) {
        std::cerr << colors::RED << "Cannot access path: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        ssh_string_free_char(canonical);
        return false;
    }

    bool is_dir = (attr->type == SSH_FILEXFER_TYPE_DIRECTORY);
    sftp_attributes_free(attr);

    if (!is_dir) {
        std::cerr << colors::RED << "Not a directory" << colors::RESET << std::endl;
        ssh_string_free_char(canonical);
        return false;
    }

    current_dir_ = canonical;
    ssh_string_free_char(canonical);
    return true;
}

std::string SFTPClient::pwd() {
    return current_dir_;
}

bool SFTPClient::mkdir(const std::string& dirname) {
    std::string full_path = resolve_path(dirname);

    if (sftp_mkdir(sftp_, full_path.c_str(), 0755) != SSH_OK) {
        std::cerr << colors::RED << "Cannot create directory: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    return true;
}

bool SFTPClient::rmdir(const std::string& dirname) {
    std::string full_path = resolve_path(dirname);

    if (sftp_rmdir(sftp_, full_path.c_str()) != SSH_OK) {
        std::cerr << colors::RED << "Cannot remove directory: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    return true;
}

bool SFTPClient::get(const std::string& remote_file, const std::string& local_file,
                    ProgressCallback progress) {
    std::string full_path = resolve_path(remote_file);

    sftp_file file = sftp_open(sftp_, full_path.c_str(), O_RDONLY, 0);
    if (!file) {
        std::cerr << colors::RED << "Cannot open remote file: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    std::ofstream out(local_file, std::ios::binary);
    if (!out) {
        std::cerr << colors::RED << "Cannot open local file for writing"
                  << colors::RESET << std::endl;
        sftp_close(file);
        return false;
    }

    // Get file size for progress tracking
    sftp_attributes attr = sftp_fstat(file);
    size_t total_size = attr ? attr->size : 0;
    size_t downloaded = 0;
    if (attr) sftp_attributes_free(attr);

    const size_t buffer_size = 16384;
    char buffer[buffer_size];
    ssize_t nbytes;

    while ((nbytes = sftp_read(file, buffer, buffer_size)) > 0) {
        out.write(buffer, nbytes);
        downloaded += nbytes;

        if (progress && total_size > 0) {
            progress(downloaded, total_size);
        }
    }

    if (nbytes < 0) {
        std::cerr << colors::RED << "Error reading file: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        out.close();
        sftp_close(file);
        return false;
    }

    out.close();
    sftp_close(file);
    return true;
}

bool SFTPClient::put(const std::string& local_file, const std::string& remote_file,
                    ProgressCallback progress) {
    std::ifstream in(local_file, std::ios::binary);
    if (!in) {
        std::cerr << colors::RED << "Cannot open local file for reading"
                  << colors::RESET << std::endl;
        return false;
    }

    // Get file size
    in.seekg(0, std::ios::end);
    size_t total_size = in.tellg();
    in.seekg(0, std::ios::beg);

    std::string full_path = resolve_path(remote_file);

    sftp_file file = sftp_open(sftp_, full_path.c_str(),
                              O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (!file) {
        std::cerr << colors::RED << "Cannot open remote file: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    const size_t buffer_size = 16384;
    char buffer[buffer_size];
    size_t uploaded = 0;

    while (in.read(buffer, buffer_size) || in.gcount() > 0) {
        ssize_t nbytes = sftp_write(file, buffer, in.gcount());

        if (nbytes != static_cast<ssize_t>(in.gcount())) {
            std::cerr << colors::RED << "Error writing file: "
                      << ssh_get_error(session_) << colors::RESET << std::endl;
            in.close();
            sftp_close(file);
            return false;
        }

        uploaded += nbytes;

        if (progress && total_size > 0) {
            progress(uploaded, total_size);
        }
    }

    in.close();
    sftp_close(file);
    return true;
}

bool SFTPClient::remove(const std::string& filename) {
    std::string full_path = resolve_path(filename);

    if (sftp_unlink(sftp_, full_path.c_str()) != SSH_OK) {
        std::cerr << colors::RED << "Cannot delete file: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    return true;
}

bool SFTPClient::rename(const std::string& from, const std::string& to) {
    std::string from_path = resolve_path(from);
    std::string to_path = resolve_path(to);

    if (sftp_rename(sftp_, from_path.c_str(), to_path.c_str()) != SSH_OK) {
        std::cerr << colors::RED << "Cannot rename file: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return false;
    }

    return true;
}

std::optional<FileInfo> SFTPClient::stat(const std::string& filename) {
    std::string full_path = resolve_path(filename);

    sftp_attributes attr = sftp_stat(sftp_, full_path.c_str());
    if (!attr) {
        std::cerr << colors::RED << "Cannot stat file: "
                  << ssh_get_error(session_) << colors::RESET << std::endl;
        return std::nullopt;
    }

    FileInfo info;
    info.name = basename(filename);
    info.is_directory = (attr->type == SSH_FILEXFER_TYPE_DIRECTORY);
    info.size = attr->size;
    info.modified_time = attr->mtime;

    if (attr->permissions) {
        char perms[11];
        snprintf(perms, sizeof(perms), "%c%c%c%c%c%c%c%c%c%c",
                info.is_directory ? 'd' : '-',
                (attr->permissions & S_IRUSR) ? 'r' : '-',
                (attr->permissions & S_IWUSR) ? 'w' : '-',
                (attr->permissions & S_IXUSR) ? 'x' : '-',
                (attr->permissions & S_IRGRP) ? 'r' : '-',
                (attr->permissions & S_IWGRP) ? 'w' : '-',
                (attr->permissions & S_IXGRP) ? 'x' : '-',
                (attr->permissions & S_IROTH) ? 'r' : '-',
                (attr->permissions & S_IWOTH) ? 'w' : '-',
                (attr->permissions & S_IXOTH) ? 'x' : '-');
        info.permissions = perms;
    }

    sftp_attributes_free(attr);
    return info;
}

void run_sftp_client(const std::string& host, uint16_t port,
                    const std::string& user, const std::string& password,
                    bool verbose) {

    SFTPClient client(host, port);
    client.set_verbose(verbose);

    std::cout << colors::CYAN << "Connecting to " << host << ":" << port << "..."
              << colors::RESET << std::endl;

    if (!client.connect(user, password)) {
        std::cerr << colors::RED << "Failed to connect" << colors::RESET << std::endl;
        return;
    }

    std::cout << colors::GREEN << "Connected successfully" << colors::RESET << std::endl;

    CommandParser parser;
    ListingFormatter formatter;
    std::string local_dir = get_current_directory();

    while (true) {
        std::string prompt = colors::BOLD + colors::CYAN + "sftp:" +
                           client.pwd() + "> " + colors::RESET;

        std::string line = read_line_with_history(prompt, parser.get_history());

        if (line.empty()) continue;

        parser.add_to_history(line);
        Command cmd = parser.parse(line);

        if (cmd.name.empty()) continue;

        // Handle commands (similar to FTP client)
        if (cmd.name == "quit" || cmd.name == "exit" || cmd.name == "bye") {
            break;
        }
        else if (cmd.name == "help") {
            std::cout << "Available commands:\n";
            std::cout << "  ls, list, dir [-l] [-S] [-t] [path]  - List files\n";
            std::cout << "  cd <path>                             - Change remote directory\n";
            std::cout << "  pwd                                   - Print remote working directory\n";
            std::cout << "  lcd <path>                            - Change local directory\n";
            std::cout << "  lpwd                                  - Print local working directory\n";
            std::cout << "  get <remote> [local]                  - Download file\n";
            std::cout << "  put <local> [remote]                  - Upload file\n";
            std::cout << "  delete, rm <file>                     - Delete file\n";
            std::cout << "  mkdir <dir>                           - Create directory\n";
            std::cout << "  rmdir <dir>                           - Remove directory\n";
            std::cout << "  rename, mv <from> <to>                - Rename file\n";
            std::cout << "  stat <file>                           - Show file information\n";
            std::cout << "  save-connection <name> [description]  - Save current connection\n";
            std::cout << "  list-connections                      - List saved connections\n";
            std::cout << "  remove-connection <name>              - Remove saved connection\n";
            std::cout << "  quit, exit, bye                       - Exit\n";
        }
        else if (cmd.name == "ls" || cmd.name == "list" || cmd.name == "dir") {
            bool long_format = false;
            SortMode sort = SortMode::NAME;
            std::string path = ".";

            for (const auto& arg : cmd.args) {
                if (arg == "-l") long_format = true;
                else if (arg == "-S") sort = SortMode::SIZE;
                else if (arg == "-t") sort = SortMode::TIME;
                else path = arg;
            }

            formatter.set_long_format(long_format);
            formatter.set_sort_mode(sort);

            auto files = client.list(path);
            std::cout << formatter.format(files);
        }
        else if (cmd.name == "cd") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: cd <path>" << colors::RESET << std::endl;
            } else {
                if (client.change_directory(cmd.args[0])) {
                    std::cout << colors::GREEN << "Changed to " << client.pwd()
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "pwd") {
            std::cout << client.pwd() << std::endl;
        }
        else if (cmd.name == "lcd") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: lcd <path>" << colors::RESET << std::endl;
            } else {
                if (change_current_directory(cmd.args[0])) {
                    local_dir = get_current_directory();
                    std::cout << colors::GREEN << "Changed to " << local_dir
                              << colors::RESET << std::endl;
                } else {
                    std::cerr << colors::RED << "Failed to change directory"
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "lpwd") {
            std::cout << get_current_directory() << std::endl;
        }
        else if (cmd.name == "get" || cmd.name == "download") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: get <remote_file> [local_file]"
                          << colors::RESET << std::endl;
            } else {
                std::string remote = cmd.args[0];
                std::string local = cmd.args.size() > 1 ? cmd.args[1] : basename(remote);

                if (client.get(remote, local)) {
                    std::cout << colors::GREEN << "Downloaded " << remote << " to " << local
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "put" || cmd.name == "upload") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: put <local_file> [remote_file]"
                          << colors::RESET << std::endl;
            } else {
                std::string local = cmd.args[0];
                std::string remote = cmd.args.size() > 1 ? cmd.args[1] : basename(local);

                if (client.put(local, remote)) {
                    std::cout << colors::GREEN << "Uploaded " << local << " to " << remote
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "delete" || cmd.name == "rm") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: delete <file>" << colors::RESET << std::endl;
            } else {
                if (client.remove(cmd.args[0])) {
                    std::cout << colors::GREEN << "Deleted " << cmd.args[0]
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "mkdir") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: mkdir <dirname>" << colors::RESET << std::endl;
            } else {
                if (client.mkdir(cmd.args[0])) {
                    std::cout << colors::GREEN << "Created directory " << cmd.args[0]
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "rmdir") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: rmdir <dirname>" << colors::RESET << std::endl;
            } else {
                if (client.rmdir(cmd.args[0])) {
                    std::cout << colors::GREEN << "Removed directory " << cmd.args[0]
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "rename" || cmd.name == "mv") {
            if (cmd.args.size() < 2) {
                std::cout << colors::RED << "Usage: rename <from> <to>" << colors::RESET << std::endl;
            } else {
                if (client.rename(cmd.args[0], cmd.args[1])) {
                    std::cout << colors::GREEN << "Renamed " << cmd.args[0] << " to " << cmd.args[1]
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "stat") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: stat <file>" << colors::RESET << std::endl;
            } else {
                auto info = client.stat(cmd.args[0]);
                if (info) {
                    std::cout << "  File: " << info->name << "\n";
                    std::cout << "  Type: " << (info->is_directory ? "directory" : "file") << "\n";
                    std::cout << "  Size: " << format_size(info->size) << " (" << info->size << " bytes)\n";
                    std::cout << "  Permissions: " << info->permissions << "\n";
                    std::cout << "  Modified: " << format_time(info->modified_time) << "\n";
                }
            }
        }
        else if (cmd.name == "save-connection") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: save-connection <name> [description]"
                          << colors::RESET << std::endl;
            } else {
                BookmarkManager bookmarks;
                ConnectionConfig config;
                config.protocol = Protocol::SFTP;
                config.host = host;
                config.port = port;
                config.user = user;

                if (cmd.args.size() > 1) {
                    // Join remaining args as description
                    config.description = cmd.args[1];
                    for (size_t i = 2; i < cmd.args.size(); ++i) {
                        config.description += " " + cmd.args[i];
                    }
                }

                if (bookmarks.add_connection(cmd.args[0], config)) {
                    std::cout << colors::GREEN << "Connection '" << cmd.args[0]
                              << "' saved successfully" << colors::RESET << std::endl;
                    std::cout << colors::DIM << "Use 'ctyftp connect " << cmd.args[0]
                              << "' to connect next time" << colors::RESET << std::endl;
                } else {
                    std::cerr << colors::RED << "Failed to save connection"
                              << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "remove-connection" || cmd.name == "delete-connection") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: remove-connection <name>"
                          << colors::RESET << std::endl;
            } else {
                BookmarkManager bookmarks;
                if (bookmarks.remove_connection(cmd.args[0])) {
                    std::cout << colors::GREEN << "Connection '" << cmd.args[0]
                              << "' removed successfully" << colors::RESET << std::endl;
                } else {
                    std::cerr << colors::RED << "Connection '" << cmd.args[0]
                              << "' not found" << colors::RESET << std::endl;
                }
            }
        }
        else if (cmd.name == "list-connections") {
            BookmarkManager bookmarks;
            auto names = bookmarks.list_names();

            if (names.empty()) {
                std::cout << colors::YELLOW << "No saved connections found."
                          << colors::RESET << std::endl;
            } else {
                std::cout << colors::BOLD << "Saved connections:" << colors::RESET << "\n";
                for (const auto& name : names) {
                    auto conn = bookmarks.get_connection(name);
                    if (conn) {
                        std::cout << "  " << colors::CYAN << colors::BOLD << name
                                  << colors::RESET << " - " << colors::DIM
                                  << protocol_to_string(conn->protocol) << "://"
                                  << conn->user << "@" << conn->host << ":" << conn->port
                                  << colors::RESET;
                        if (!conn->description.empty()) {
                            std::cout << " (" << conn->description << ")";
                        }
                        std::cout << "\n";
                    }
                }
            }
        }
        else {
            std::string suggestion = parser.suggest_command(cmd.name);
            std::cerr << colors::RED << "Unknown command: " << cmd.name << colors::RESET << std::endl;
            if (!suggestion.empty()) {
                std::cout << colors::YELLOW << "Did you mean '" << suggestion << "'?"
                          << colors::RESET << std::endl;
            }
        }
    }

    parser.save_history();
    std::cout << colors::YELLOW << "Goodbye!" << colors::RESET << std::endl;
}

} // namespace ctyftp

#endif // HAVE_LIBSSH
