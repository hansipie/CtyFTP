#ifndef CTYFTP_FTP_CLIENT_H
#define CTYFTP_FTP_CLIENT_H

#include "common.h"
#include <curl/curl.h>
#include <memory>
#include <optional>

namespace ctyftp {

class FTPClient {
public:
    FTPClient(const std::string& host, uint16_t port, bool secure = false);
    ~FTPClient();

    // Disable copy, allow move
    FTPClient(const FTPClient&) = delete;
    FTPClient& operator=(const FTPClient&) = delete;
    FTPClient(FTPClient&&) = default;
    FTPClient& operator=(FTPClient&&) = default;

    // Connection management
    bool connect(const std::string& username, const std::string& password);
    void disconnect();
    bool is_connected() const { return connected_; }

    // Directory operations
    std::vector<FileInfo> list(const std::string& path = ".");
    bool change_directory(const std::string& path);
    std::string pwd();
    bool mkdir(const std::string& dirname);
    bool rmdir(const std::string& dirname);

    // File operations
    bool get(const std::string& remote_file, const std::string& local_file,
             ProgressCallback progress = nullptr);
    bool put(const std::string& local_file, const std::string& remote_file,
             ProgressCallback progress = nullptr);
    bool remove(const std::string& filename);
    bool rename(const std::string& from, const std::string& to);

    // File information
    std::optional<size_t> size(const std::string& filename);
    std::optional<FileInfo> stat(const std::string& filename);

    // Verbose mode
    void set_verbose(bool verbose) { verbose_ = verbose; }

private:
    std::string host_;
    uint16_t port_;
    bool secure_;
    bool connected_;
    bool verbose_;
    std::string current_dir_;

    CURL* curl_;

    // Helper methods
    std::string build_url(const std::string& path = "") const;
    bool execute_curl_operation(const std::string& url,
                                const std::function<void(CURL*)>& setup);
    std::vector<FileInfo> parse_list_response(const std::string& response);
};

// Run FTP client REPL
void run_ftp_client(const std::string& host, uint16_t port,
                   const std::string& user, const std::string& password,
                   bool secure, bool verbose);

} // namespace ctyftp

#endif // CTYFTP_FTP_CLIENT_H
