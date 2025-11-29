#ifndef CTYFTP_SFTP_CLIENT_H
#define CTYFTP_SFTP_CLIENT_H

#include "common.h"

#ifdef HAVE_LIBSSH

#include <libssh/libssh.h>
#include <libssh/sftp.h>
#include <optional>

namespace ctyftp {

class SFTPClient {
public:
    SFTPClient(const std::string& host, uint16_t port);
    ~SFTPClient();

    // Disable copy, allow move
    SFTPClient(const SFTPClient&) = delete;
    SFTPClient& operator=(const SFTPClient&) = delete;
    SFTPClient(SFTPClient&&) = default;
    SFTPClient& operator=(SFTPClient&&) = default;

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
    std::optional<FileInfo> stat(const std::string& filename);

    // Verbose mode
    void set_verbose(bool verbose) { verbose_ = verbose; }

private:
    std::string host_;
    uint16_t port_;
    bool connected_;
    bool verbose_;
    std::string current_dir_;

    ssh_session session_;
    sftp_session sftp_;

    // Helper methods
    std::string resolve_path(const std::string& path) const;
};

// Run SFTP client REPL
void run_sftp_client(const std::string& host, uint16_t port,
                    const std::string& user, const std::string& password,
                    bool verbose);

} // namespace ctyftp

#endif // HAVE_LIBSSH

#endif // CTYFTP_SFTP_CLIENT_H
