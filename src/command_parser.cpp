#include "command_parser.h"
#include "common.h"
#include "utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace ctyftp {

CommandParser::CommandParser() {
    // List of known commands
    known_commands_ = {
        "ls", "list", "dir",
        "cd", "pwd",
        "lcd", "lpwd", "lls",
        "get", "download",
        "put", "upload",
        "mget", "mput",
        "delete", "rm",
        "rename", "mv",
        "mkdir",
        "rmdir",
        "stat",
        "help",
        "jobs",
        "cancel",
        "verbose",
        "save-connection",
        "list-connections",
        "remove-connection",
        "delete-connection",
        "quit", "exit", "bye"
    };

    load_history();
}

Command CommandParser::parse(const std::string& line) const {
    Command cmd;
    std::string trimmed = trim(line);

    // Check for background execution
    cmd.run_in_background = false;
    if (!trimmed.empty() && trimmed.back() == '&') {
        cmd.run_in_background = true;
        trimmed = trim(trimmed.substr(0, trimmed.length() - 1));
    }

    // Split into tokens
    std::vector<std::string> tokens;
    std::string current_token;
    bool in_quotes = false;

    for (char c : trimmed) {
        if (c == '"' || c == '\'') {
            in_quotes = !in_quotes;
        } else if (std::isspace(c) && !in_quotes) {
            if (!current_token.empty()) {
                tokens.push_back(current_token);
                current_token.clear();
            }
        } else {
            current_token += c;
        }
    }

    if (!current_token.empty()) {
        tokens.push_back(current_token);
    }

    if (tokens.empty()) {
        return cmd;
    }

    cmd.name = tokens[0];
    cmd.args = std::vector<std::string>(tokens.begin() + 1, tokens.end());

    return cmd;
}

std::string CommandParser::suggest_command(const std::string& input) const {
    std::string best_match;
    double best_similarity = 0.0;

    for (const auto& cmd : known_commands_) {
        double similarity = string_similarity(input, cmd);
        if (similarity > best_similarity && similarity > 0.6) {
            best_similarity = similarity;
            best_match = cmd;
        }
    }

    return best_match;
}

void CommandParser::add_to_history(const std::string& command) {
    if (command.empty()) return;

    // Don't add if it's the same as the last command
    if (!history_.empty() && history_.back() == command) {
        return;
    }

    history_.push_back(command);

    // Limit history size
    const size_t max_history = 1000;
    if (history_.size() > max_history) {
        history_.erase(history_.begin());
    }
}

std::string CommandParser::get_history_path() {
    std::string home = get_home_directory();
    if (home.empty()) return "";

    std::string config_dir = join_path(home, ".ctyftp");
    if (!file_exists(config_dir)) {
        create_directory(config_dir);
    }

    return join_path(config_dir, "history");
}

bool CommandParser::load_history() {
    std::string path = get_history_path();
    if (path.empty() || !file_exists(path)) {
        return true;
    }

    std::ifstream file(path);
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty()) {
            history_.push_back(line);
        }
    }

    return true;
}

bool CommandParser::save_history() const {
    std::string path = get_history_path();
    if (path.empty()) {
        return false;
    }

    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    // Save last 1000 commands
    size_t start = history_.size() > 1000 ? history_.size() - 1000 : 0;
    for (size_t i = start; i < history_.size(); ++i) {
        file << history_[i] << "\n";
    }

    return true;
}

double CommandParser::string_similarity(const std::string& s1, const std::string& s2) const {
    // Jaro-Winkler distance implementation
    if (s1 == s2) return 1.0;
    if (s1.empty() || s2.empty()) return 0.0;

    size_t len1 = s1.length();
    size_t len2 = s2.length();

    size_t match_distance = std::max(len1, len2) / 2 - 1;
    std::vector<bool> s1_matches(len1, false);
    std::vector<bool> s2_matches(len2, false);

    size_t matches = 0;
    for (size_t i = 0; i < len1; ++i) {
        size_t start = i > match_distance ? i - match_distance : 0;
        size_t end = std::min(i + match_distance + 1, len2);

        for (size_t j = start; j < end; ++j) {
            if (s2_matches[j] || s1[i] != s2[j]) continue;
            s1_matches[i] = true;
            s2_matches[j] = true;
            matches++;
            break;
        }
    }

    if (matches == 0) return 0.0;

    size_t transpositions = 0;
    size_t k = 0;
    for (size_t i = 0; i < len1; ++i) {
        if (!s1_matches[i]) continue;
        while (!s2_matches[k]) k++;
        if (s1[i] != s2[k]) transpositions++;
        k++;
    }

    double jaro = (static_cast<double>(matches) / len1 +
                  static_cast<double>(matches) / len2 +
                  static_cast<double>(matches - transpositions / 2) / matches) / 3.0;

    return jaro;
}

std::string read_line_with_history(const std::string& prompt,
                                   const std::vector<std::string>& history) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return line;
}

std::string get_password(const std::string& prompt) {
    std::cout << prompt;

#ifdef _WIN32
    std::string password;
    char ch;
    while ((ch = _getch()) != '\r') {
        if (ch == '\b') {
            if (!password.empty()) {
                password.pop_back();
                std::cout << "\b \b";
            }
        } else {
            password += ch;
            std::cout << '*';
        }
    }
    std::cout << std::endl;
    return password;
#else
    struct termios old_term, new_term;
    tcgetattr(STDIN_FILENO, &old_term);
    new_term = old_term;
    new_term.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &new_term);

    std::string password;
    std::getline(std::cin, password);

    tcsetattr(STDIN_FILENO, TCSANOW, &old_term);
    std::cout << std::endl;
    return password;
#endif
}

} // namespace ctyftp
