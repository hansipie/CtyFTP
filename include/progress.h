#ifndef CTYFTP_PROGRESS_H
#define CTYFTP_PROGRESS_H

#include <string>
#include <chrono>
#include <atomic>

namespace ctyftp {

class ProgressBar {
public:
    ProgressBar(const std::string& filename, size_t total_bytes);
    ~ProgressBar();

    // Update progress
    void update(size_t current_bytes);
    void finish();

    // Check if user wants to cancel (Escape key)
    bool should_cancel() const { return cancel_requested_.load(); }

    // Check if user wants to background (Ctrl+B)
    bool should_background() const { return background_requested_.load(); }

private:
    std::string filename_;
    size_t total_bytes_;
    size_t current_bytes_;
    std::chrono::steady_clock::time_point start_time_;
    std::atomic<bool> cancel_requested_;
    std::atomic<bool> background_requested_;
    bool finished_;

    // Helper methods
    void draw();
    std::string format_speed(double bytes_per_sec) const;
    std::string format_eta(double seconds_remaining) const;
    void check_keyboard_input();
};

} // namespace ctyftp

#endif // CTYFTP_PROGRESS_H
