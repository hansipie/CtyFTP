#include "ftp_client.h"
#include "utils.h"
#include "listing.h"
#include "progress.h"
#include "command_parser.h"
#include "bookmarks.h"
#include "transfer_manager.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstring>

namespace ctyftp {

// Callback for writing data
static size_t write_callback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total_size = size * nmemb;
    std::string* str = static_cast<std::string*>(userp);
    str->append(static_cast<char*>(contents), total_size);
    return total_size;
}

// Callback for writing to file
static size_t write_file_callback(void* ptr, size_t size, size_t nmemb, void* stream) {
    size_t written = fwrite(ptr, size, nmemb, static_cast<FILE*>(stream));
    return written;
}

// Callback for reading from file
static size_t read_file_callback(void* ptr, size_t size, size_t nmemb, void* stream) {
    size_t nread = fread(ptr, size, nmemb, static_cast<FILE*>(stream));
    return nread;
}

FTPClient::FTPClient(const std::string& host, uint16_t port, bool secure)
    : host_(host),
      port_(port),
      secure_(secure),
      connected_(false),
      verbose_(false),
      current_dir_("/"),
      curl_(nullptr) {

    curl_global_init(CURL_GLOBAL_DEFAULT);
    curl_ = curl_easy_init();
}

FTPClient::~FTPClient() {
    disconnect();
    if (curl_) {
        curl_easy_cleanup(curl_);
    }
    curl_global_cleanup();
}

bool FTPClient::connect(const std::string& username, const std::string& password) {
    if (!curl_) return false;

    curl_easy_setopt(curl_, CURLOPT_USERNAME, username.c_str());
    curl_easy_setopt(curl_, CURLOPT_PASSWORD, password.c_str());

    if (secure_) {
        curl_easy_setopt(curl_, CURLOPT_USE_SSL, CURLUSESSL_ALL);
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl_, CURLOPT_SSL_VERIFYHOST, 2L);
    }

    if (verbose_) {
        curl_easy_setopt(curl_, CURLOPT_VERBOSE, 1L);
    }

    // Test connection by getting PWD
    std::string test_url = build_url();
    curl_easy_setopt(curl_, CURLOPT_URL, test_url.c_str());
    curl_easy_setopt(curl_, CURLOPT_NOBODY, 1L);

    CURLcode res = curl_easy_perform(curl_);
    curl_easy_setopt(curl_, CURLOPT_NOBODY, 0L);

    if (res != CURLE_OK) {
        std::cerr << colors::RED << "Connection failed: "
                  << curl_easy_strerror(res) << colors::RESET << std::endl;
        return false;
    }

    connected_ = true;
    return true;
}

void FTPClient::disconnect() {
    connected_ = false;
}

std::string FTPClient::build_url(const std::string& path) const {
    std::ostringstream oss;

    if (secure_) {
        oss << "ftps://";
    } else {
        oss << "ftp://";
    }

    oss << host_ << ":" << port_;

    if (!path.empty()) {
        if (path[0] != '/') {
            oss << current_dir_;
            if (current_dir_.back() != '/') {
                oss << "/";
            }
        }
        oss << path;
    } else {
        oss << current_dir_;
    }

    return oss.str();
}

bool FTPClient::execute_curl_operation(const std::string& url,
                                       const std::function<void(CURL*)>& setup) {
    if (!curl_) return false;

    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    setup(curl_);

    CURLcode res = curl_easy_perform(curl_);

    if (res != CURLE_OK) {
        std::cerr << colors::RED << "Error: "
                  << curl_easy_strerror(res) << colors::RESET << std::endl;
        return false;
    }

    return true;
}

std::vector<FileInfo> FTPClient::list(const std::string& path) {
    std::string response;
    std::string url = build_url(path);

    auto setup = [&response](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_DIRLISTONLY, 0L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    };

    if (!execute_curl_operation(url, setup)) {
        return {};
    }

    return parse_list_response(response);
}

std::vector<FileInfo> FTPClient::parse_list_response(const std::string& response) {
    std::vector<FileInfo> files;
    std::istringstream iss(response);
    std::string line;

    while (std::getline(iss, line)) {
        if (line.empty()) continue;

        FileInfo info;

        // Parse Unix-style listing (drwxr-xr-x ...)
        if (line[0] == 'd' || line[0] == '-') {
            info.is_directory = (line[0] == 'd');
            info.permissions = line.substr(0, 10);

            // Find the filename (last field after multiple spaces)
            size_t pos = line.find_last_of(' ');
            if (pos != std::string::npos) {
                info.name = line.substr(pos + 1);
            }

            // Try to parse size (5th field typically)
            std::istringstream line_stream(line);
            std::string token;
            for (int i = 0; i < 5 && line_stream >> token; ++i) {
                if (i == 4) {
                    try {
                        info.size = std::stoull(token);
                    } catch (...) {
                        info.size = 0;
                    }
                }
            }

            info.modified_time = std::time(nullptr); // Default to now

            files.push_back(info);
        }
    }

    return files;
}

bool FTPClient::change_directory(const std::string& path) {
    std::string new_dir = path;

    if (path == "..") {
        // Go up one directory
        size_t pos = current_dir_.find_last_of('/', current_dir_.length() - 2);
        if (pos != std::string::npos) {
            new_dir = current_dir_.substr(0, pos + 1);
        } else {
            new_dir = "/";
        }
    } else if (path[0] != '/') {
        // Relative path
        new_dir = join_path(current_dir_, path);
    }

    // Normalize path
    new_dir = normalize_path(new_dir);
    if (!new_dir.empty() && new_dir.back() != '/') {
        new_dir += "/";
    }

    // Test if directory exists by listing it
    std::string url = build_url(new_dir);
    std::string response;

    auto setup = [&response](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_DIRLISTONLY, 1L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    };

    if (execute_curl_operation(url, setup)) {
        current_dir_ = new_dir;
        return true;
    }

    return false;
}

std::string FTPClient::pwd() {
    return current_dir_;
}

bool FTPClient::mkdir(const std::string& dirname) {
    std::string url = build_url(dirname);
    std::string cmd = "MKD " + dirname;

    struct curl_slist* headerlist = nullptr;
    headerlist = curl_slist_append(headerlist, cmd.c_str());

    auto setup = [headerlist](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_QUOTE, headerlist);
    };

    bool result = execute_curl_operation(url, setup);

    curl_slist_free_all(headerlist);
    return result;
}

bool FTPClient::rmdir(const std::string& dirname) {
    std::string url = build_url(dirname);
    std::string cmd = "RMD " + dirname;

    struct curl_slist* headerlist = nullptr;
    headerlist = curl_slist_append(headerlist, cmd.c_str());

    auto setup = [headerlist](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_QUOTE, headerlist);
    };

    bool result = execute_curl_operation(url, setup);

    curl_slist_free_all(headerlist);
    return result;
}

bool FTPClient::get(const std::string& remote_file, const std::string& local_file,
                   ProgressCallback progress) {
    std::string url = build_url(remote_file);
    FILE* fp = fopen(local_file.c_str(), "wb");
    if (!fp) {
        std::cerr << colors::RED << "Cannot open local file for writing"
                  << colors::RESET << std::endl;
        return false;
    }

    auto setup = [fp, progress](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_file_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);

        if (progress) {
            // Progress tracking would need additional callbacks
        }
    };

    bool result = execute_curl_operation(url, setup);
    fclose(fp);

    return result;
}

bool FTPClient::put(const std::string& local_file, const std::string& remote_file,
                   ProgressCallback progress) {
    std::string url = build_url(remote_file);
    FILE* fp = fopen(local_file.c_str(), "rb");
    if (!fp) {
        std::cerr << colors::RED << "Cannot open local file for reading"
                  << colors::RESET << std::endl;
        return false;
    }

    // Get file size
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    auto setup = [fp, file_size](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
        curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_file_callback);
        curl_easy_setopt(curl, CURLOPT_READDATA, fp);
        curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE,
                        static_cast<curl_off_t>(file_size));
    };

    bool result = execute_curl_operation(url, setup);

    curl_easy_setopt(curl_, CURLOPT_UPLOAD, 0L);
    fclose(fp);

    return result;
}

bool FTPClient::remove(const std::string& filename) {
    std::string url = build_url(filename);
    std::string cmd = "DELE " + filename;

    struct curl_slist* headerlist = nullptr;
    headerlist = curl_slist_append(headerlist, cmd.c_str());

    auto setup = [headerlist](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_QUOTE, headerlist);
    };

    bool result = execute_curl_operation(url, setup);

    curl_slist_free_all(headerlist);
    return result;
}

bool FTPClient::rename(const std::string& from, const std::string& to) {
    std::string url = build_url();
    std::string cmd1 = "RNFR " + from;
    std::string cmd2 = "RNTO " + to;

    struct curl_slist* headerlist = nullptr;
    headerlist = curl_slist_append(headerlist, cmd1.c_str());
    headerlist = curl_slist_append(headerlist, cmd2.c_str());

    auto setup = [headerlist](CURL* curl) {
        curl_easy_setopt(curl, CURLOPT_QUOTE, headerlist);
    };

    bool result = execute_curl_operation(url, setup);

    curl_slist_free_all(headerlist);
    return result;
}

std::optional<size_t> FTPClient::size(const std::string& filename) {
    std::string url = build_url(filename);

    curl_easy_setopt(curl_, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl_, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(curl_, CURLOPT_HEADER, 1L);

    CURLcode res = curl_easy_perform(curl_);

    curl_easy_setopt(curl_, CURLOPT_NOBODY, 0L);
    curl_easy_setopt(curl_, CURLOPT_HEADER, 0L);

    if (res != CURLE_OK) {
        return std::nullopt;
    }

    curl_off_t file_size;
    res = curl_easy_getinfo(curl_, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &file_size);

    if (res != CURLE_OK || file_size < 0) {
        return std::nullopt;
    }

    return static_cast<size_t>(file_size);
}

std::optional<FileInfo> FTPClient::stat(const std::string& filename) {
    auto files = list(dirname(filename));
    std::string name = basename(filename);

    for (const auto& file : files) {
        if (file.name == name) {
            return file;
        }
    }

    return std::nullopt;
}

void run_ftp_client(const std::string& host, uint16_t port,
                   const std::string& user, const std::string& password,
                   bool secure, bool verbose) {

    FTPClient client(host, port, secure);
    client.set_verbose(verbose);

    std::cout << colors::CYAN << "Connecting to " << host << ":" << port
              << (secure ? " (secure)" : "") << "..." << colors::RESET << std::endl;

    if (!client.connect(user, password)) {
        std::cerr << colors::RED << "Failed to connect" << colors::RESET << std::endl;
        return;
    }

    std::cout << colors::GREEN << "Connected successfully" << colors::RESET << std::endl;

    CommandParser parser;
    ListingFormatter formatter;
    std::string local_dir = get_current_directory();

    while (true) {
        std::string prompt = colors::BOLD + colors::CYAN +
                           (secure ? "ftps" : "ftp") + ":" +
                           client.pwd() + "> " + colors::RESET;

        std::string line = read_line_with_history(prompt, parser.get_history());

        if (line.empty()) continue;

        parser.add_to_history(line);
        Command cmd = parser.parse(line);

        if (cmd.name.empty()) continue;

        // Handle commands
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
        else if (cmd.name == "save-connection") {
            if (cmd.args.empty()) {
                std::cout << colors::RED << "Usage: save-connection <name> [description]"
                          << colors::RESET << std::endl;
            } else {
                BookmarkManager bookmarks;
                ConnectionConfig config;
                config.protocol = secure ? Protocol::FTPS : Protocol::FTP;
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
