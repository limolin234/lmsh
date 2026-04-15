#include "shell.hpp"

#include <iostream>
#include <unistd.h>
#include <readline/history.h>

int main()
{
    ShellState state;
    state.interactive = isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);

    if (state.interactive)
        install_interactive_signals(state);
    else
        install_default_signals();

    while (true) {
        auto line = read_line(state, state.interactive ? make_prompt() : "");

        if (!line) {
            if (state.interactive)
                std::cout << "exit\n";
            break;
        }

        if (state.sigint_received) {
            state.sigint_received = 0;
            continue;
        }

        if (line->empty())
            continue;

        if (state.interactive)
            add_history(line->c_str());

        auto args = split_simple(*line);
        if (args.empty())
            continue;

        if (is_builtin(args))
            state.last_status = run_builtin(state, args);
        else
            state.last_status = run_external(state, args);
    }

    return state.last_status;
}