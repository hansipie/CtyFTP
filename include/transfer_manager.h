#ifndef CTYFTP_TRANSFER_MANAGER_H
#define CTYFTP_TRANSFER_MANAGER_H

#include "common.h"
#include <thread>
#include <mutex>
#include <atomic>
#include <map>

namespace ctyftp {

enum class TransferType {
    UPLOAD,
    DOWNLOAD
};

enum class TransferStatus {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED
};

struct TransferJob {
    size_t id;
    TransferType type;
    std::string local_file;
    std::string remote_file;
    size_t total_bytes;
    size_t current_bytes;
    TransferStatus status;
    std::string error_message;
    std::chrono::steady_clock::time_point start_time;
};

class TransferManager {
public:
    TransferManager();
    ~TransferManager();

    // Disable copy and move
    TransferManager(const TransferManager&) = delete;
    TransferManager& operator=(const TransferManager&) = delete;

    // Start a transfer in background
    size_t start_transfer(TransferType type,
                         const std::string& local_file,
                         const std::string& remote_file,
                         std::function<bool(ProgressCallback)> transfer_func);

    // Job management
    std::vector<TransferJob> list_jobs() const;
    bool cancel_job(size_t job_id);
    void wait_for_job(size_t job_id);
    void wait_for_all();

private:
    std::map<size_t, TransferJob> jobs_;
    std::map<size_t, std::thread> threads_;
    mutable std::mutex mutex_;
    std::atomic<size_t> next_job_id_;

    // Worker function
    void run_transfer(size_t job_id,
                     std::function<bool(ProgressCallback)> transfer_func);
};

} // namespace ctyftp

#endif // CTYFTP_TRANSFER_MANAGER_H
