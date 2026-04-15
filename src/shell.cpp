#include "shell.hpp"

#include <iostream>
#include <sstream>
#include <cstdlib>
#include <cerrno>
#include <cstdio>

#include <unistd.h>
#include <sys/wait.h>
#include <readline/readline.h>
#include <readline/history.h>

static ShellState* g_state = nullptr;

static void handle_sigint_interactive(int)
{
    if (g_state)
        g_state->sigint_received = 1;

    write(STDOUT_FILENO, "\n", 1);
    rl_replace_line("", 0);
    rl_on_new_line();
    rl_redisplay();
}

void install_interactive_signals(ShellState& state)
{
    g_state = &state;
    rl_catch_signals = 0;

    struct sigaction sa {};
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = handle_sigint_interactive;
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, nullptr);
    signal(SIGQUIT, SIG_IGN);
}

void install_default_signals()
{
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
}

void install_child_signals()
{
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
}

std::optional<std::string> read_line(ShellState& state, const std::string& prompt)
{
    if (state.interactive) {
        char* buf = readline(prompt.c_str());
        if (!buf)
            return std::nullopt;

        std::string line(buf);
        free(buf);
        return line;
    } else {
        std::string line;
        if (!std::getline(std::cin, line))
            return std::nullopt;
        return line;
    }
}

std::vector<std::string> split_simple(const std::string& line)
{
    std::istringstream iss(line);
    std::vector<std::string> out;
    std::string word;

    while (iss >> word)
        out.push_back(word);

    return out;
}

int run_external(ShellState&, const std::vector<std::string>& args)
{
    if (args.empty())
        return 0;

    std::vector<char*> argv;
    argv.reserve(args.size() + 1);

    for (const auto& s : args)
        argv.push_back(const_cast<char*>(s.c_str()));
    argv.push_back(nullptr);

    pid_t pid = fork();
    if (pid < 0) {
        std::perror("fork");
        return 1;
    }

    if (pid == 0) {
        install_child_signals();
        execvp(argv[0], argv.data());
        std::perror("execvp");
        _exit(127);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR)
            continue;
        std::perror("waitpid");
        return 1;
    }

    if (WIFEXITED(status))
        return WEXITSTATUS(status);

    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);

    return 1;
}