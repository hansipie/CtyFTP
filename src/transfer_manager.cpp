#include "transfer_manager.h"
#include <iostream>

namespace ctyftp {

TransferManager::TransferManager() : next_job_id_(1) {}

TransferManager::~TransferManager() {
    wait_for_all();
}

size_t TransferManager::start_transfer(
    TransferType type,
    const std::string& local_file,
    const std::string& remote_file,
    std::function<bool(ProgressCallback)> transfer_func) {

    std::lock_guard<std::mutex> lock(mutex_);

    size_t job_id = next_job_id_++;

    TransferJob job;
    job.id = job_id;
    job.type = type;
    job.local_file = local_file;
    job.remote_file = remote_file;
    job.total_bytes = 0;
    job.current_bytes = 0;
    job.status = TransferStatus::PENDING;
    job.start_time = std::chrono::steady_clock::now();

    jobs_[job_id] = job;

    // Start transfer thread
    threads_[job_id] = std::thread([this, job_id, transfer_func]() {
        run_transfer(job_id, transfer_func);
    });

    return job_id;
}

std::vector<TransferJob> TransferManager::list_jobs() const {
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<TransferJob> result;
    for (const auto& pair : jobs_) {
        result.push_back(pair.second);
    }

    return result;
}

bool TransferManager::cancel_job(size_t job_id) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = jobs_.find(job_id);
    if (it == jobs_.end()) {
        return false;
    }

    it->second.status = TransferStatus::CANCELLED;
    return true;
}

void TransferManager::wait_for_job(size_t job_id) {
    std::thread thread;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = threads_.find(job_id);
        if (it == threads_.end()) {
            return;
        }
        thread = std::move(it->second);
        threads_.erase(it);
    }

    if (thread.joinable()) {
        thread.join();
    }
}

void TransferManager::wait_for_all() {
    std::map<size_t, std::thread> threads;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        threads = std::move(threads_);
        threads_.clear();
    }

    for (auto& pair : threads) {
        if (pair.second.joinable()) {
            pair.second.join();
        }
    }
}

void TransferManager::run_transfer(
    size_t job_id,
    std::function<bool(ProgressCallback)> transfer_func) {

    // Update status to running
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(job_id);
        if (it != jobs_.end()) {
            it->second.status = TransferStatus::RUNNING;
        }
    }

    // Progress callback
    auto progress_callback = [this, job_id](size_t current, size_t total) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(job_id);
        if (it != jobs_.end()) {
            it->second.current_bytes = current;
            it->second.total_bytes = total;
        }
    };

    // Run the transfer
    bool success = false;
    try {
        success = transfer_func(progress_callback);
    } catch (const std::exception& e) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(job_id);
        if (it != jobs_.end()) {
            it->second.error_message = e.what();
        }
    }

    // Update final status
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = jobs_.find(job_id);
        if (it != jobs_.end()) {
            if (it->second.status == TransferStatus::CANCELLED) {
                // Keep cancelled status
            } else if (success) {
                it->second.status = TransferStatus::COMPLETED;
            } else {
                it->second.status = TransferStatus::FAILED;
            }
        }
    }
}

} // namespace ctyftp
