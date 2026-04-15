#ifndef SHELL_HPP
#define SHELL_HPP

#include <string>
#include <vector>
#include <optional>
#include <csignal>

struct ShellState {
    bool interactive = false;
    volatile sig_atomic_t sigint_received = 0;
    int last_status = 0;
};

void install_interactive_signals(ShellState& state);
void install_default_signals();
void install_child_signals();

std::optional<std::string> read_line(ShellState& state, const std::string& prompt);

std::vector<std::string> split_simple(const std::string& line);
int run_external(ShellState& state, const std::vector<std::string>& args);

bool is_builtin(const std::vector<std::string>& args);
int run_builtin(ShellState& state, const std::vector<std::string>& args);
std::string make_prompt();

#endif