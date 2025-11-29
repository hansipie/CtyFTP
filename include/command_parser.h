#ifndef CTYFTP_COMMAND_PARSER_H
#define CTYFTP_COMMAND_PARSER_H

#include <string>
#include <vector>
#include <functional>
#include <map>

namespace ctyftp {

struct Command {
    std::string name;
    std::vector<std::string> args;
    bool run_in_background;
};

class CommandParser {
public:
    CommandParser();

    // Parse command line
    Command parse(const std::string& line) const;

    // Get suggestions for similar commands
    std::string suggest_command(const std::string& input) const;

    // Add command to history
    void add_to_history(const std::string& command);

    // Get command history
    const std::vector<std::string>& get_history() const { return history_; }

    // Load/save history
    bool load_history();
    bool save_history() const;

    // Get history file path
    static std::string get_history_path();

private:
    std::vector<std::string> history_;
    std::vector<std::string> known_commands_;

    // Helper methods
    double string_similarity(const std::string& s1, const std::string& s2) const;
};

// REPL helpers
std::string read_line_with_history(const std::string& prompt,
                                   const std::vector<std::string>& history);
std::string get_password(const std::string& prompt);

} // namespace ctyftp

#endif // CTYFTP_COMMAND_PARSER_H
