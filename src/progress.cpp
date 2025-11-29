#include "progress.h"
#include "common.h"
#include "utils.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <cmath>

#ifdef _WIN32
#include <conio.h>
#else
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace ctyftp {

ProgressBar::ProgressBar(const std::string& filename, size_t total_bytes)
    : filename_(filename),
      total_bytes_(total_bytes),
      current_bytes_(0),
      start_time_(std::chrono::steady_clock::now()),
      cancel_requested_(false),
      background_requested_(false),
      finished_(false) {
}

ProgressBar::~ProgressBar() {
    if (!finished_) {
        finish();
    }
}

void ProgressBar::update(size_t current_bytes) {
    current_bytes_ = current_bytes;
    check_keyboard_input();
    draw();
}

void ProgressBar::finish() {
    if (finished_) return;

    finished_ = true;
    current_bytes_ = total_bytes_;
    draw();
    std::cout << std::endl;
}

std::string ProgressBar::format_speed(double bytes_per_sec) const {
    if (bytes_per_sec < 1024) {
        return std::to_string(static_cast<int>(bytes_per_sec)) + " B/s";
    } else if (bytes_per_sec < 1024 * 1024) {
        return std::to_string(static_cast<int>(bytes_per_sec / 1024)) + " KB/s";
    } else {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2)
            << (bytes_per_sec / (1024 * 1024)) << " MB/s";
        return oss.str();
    }
}

std::string ProgressBar::format_eta(double seconds_remaining) const {
    if (std::isinf(seconds_remaining) || std::isnan(seconds_remaining)) {
        return "--:--";
    }

    int hours = static_cast<int>(seconds_remaining) / 3600;
    int minutes = (static_cast<int>(seconds_remaining) % 3600) / 60;
    int seconds = static_cast<int>(seconds_remaining) % 60;

    std::ostringstream oss;
    if (hours > 0) {
        oss << hours << "h " << minutes << "m";
    } else if (minutes > 0) {
        oss << minutes << "m " << seconds << "s";
    } else {
        oss << seconds << "s";
    }
    return oss.str();
}

void ProgressBar::draw() {
    clear_line();

    // Calculate progress percentage
    double progress = total_bytes_ > 0
        ? static_cast<double>(current_bytes_) / total_bytes_
        : 0.0;
    int percent = static_cast<int>(progress * 100);

    // Calculate speed and ETA
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start_time_).count();
    double speed = elapsed > 0 ? static_cast<double>(current_bytes_) / elapsed : 0.0;
    double remaining_bytes = total_bytes_ - current_bytes_;
    double eta = speed > 0 ? remaining_bytes / speed : 0.0;

    // Build progress bar
    const int bar_width = 30;
    int filled = static_cast<int>(progress * bar_width);

    std::cout << "\r" << colors::CYAN << filename_ << colors::RESET << " [";

    // Draw progress bar
    std::cout << colors::GREEN;
    for (int i = 0; i < filled; ++i) {
        std::cout << "=";
    }
    if (filled < bar_width) {
        std::cout << ">";
        for (int i = filled + 1; i < bar_width; ++i) {
            std::cout << " ";
        }
    }
    std::cout << colors::RESET << "] ";

    // Show percentage, speed, and ETA
    std::cout << std::setw(3) << percent << "% "
              << colors::DIM << format_size(current_bytes_)
              << "/" << format_size(total_bytes_) << colors::RESET
              << " @ " << colors::YELLOW << format_speed(speed) << colors::RESET
              << " ETA: " << colors::MAGENTA << format_eta(eta) << colors::RESET;

    std::cout << std::flush;
}

void ProgressBar::check_keyboard_input() {
#ifdef _WIN32
    if (_kbhit()) {
        int ch = _getch();
        if (ch == 27) { // ESC
            cancel_requested_ = true;
        } else if (ch == 2) { // Ctrl+B
            background_requested_ = true;
        }
    }
#else
    fd_set fds;
    struct timeval tv;

    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);

    tv.tv_sec = 0;
    tv.tv_usec = 0;

    if (select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0) {
        char ch;
        if (read(STDIN_FILENO, &ch, 1) == 1) {
            if (ch == 27) { // ESC
                cancel_requested_ = true;
            } else if (ch == 2) { // Ctrl+B
                background_requested_ = true;
            }
        }
    }
#endif
}

} // namespace ctyftp
