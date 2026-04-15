#include "shell.hpp"

#include <iostream>
#include <cstdlib>
#include <cstdio>
#include <climits>

#include <unistd.h>

static std::string get_cwd_string()
{
    char buf[PATH_MAX];
    if (::getcwd(buf, sizeof(buf)) != nullptr)
        return std::string(buf);
    return "?";
}

static std::string display_path_with_tilde(const std::string& path)
{
    const char* home_env = std::getenv("HOME");
    if (!home_env || *home_env == '\0')
        return path;

    std::string home(home_env);

    if (path == home)
        return "~";

    if (path.size() > home.size()
        && path.compare(0, home.size(), home) == 0
        && path[home.size()] == '/')
    {
        return "~" + path.substr(home.size());
    }

    return path;
}

static std::string expand_cd_path(const std::string& arg)
{
    const char* home_env = std::getenv("HOME");
    if (!home_env || *home_env == '\0')
        return arg;

    std::string home(home_env);

    if (arg == "~")
        return home;

    if (arg.size() >= 2 && arg[0] == '~' && arg[1] == '/')
        return home + arg.substr(1);

    return arg;
}

static void update_pwd_vars(const std::string& oldpwd, const std::string& newpwd)
{
    setenv("OLDPWD", oldpwd.c_str(), 1);
    setenv("PWD", newpwd.c_str(), 1);
}

static int builtin_pwd()
{
    std::cout << get_cwd_string() << "\n";
    return 0;
}

static int builtin_cd(const std::vector<std::string>& args)
{
    std::string oldpwd = get_cwd_string();
    std::string target;

    if (args.size() < 2) {
        const char* home = std::getenv("HOME");
        if (!home) {
            std::cerr << "cd: HOME not set\n";
            return 1;
        }
        target = home;
    } else if (args[1] == "-") {
        const char* old = std::getenv("OLDPWD");
        if (!old) {
            std::cerr << "cd: OLDPWD not set\n";
            return 1;
        }
        target = old;
        std::cout << target << "\n";
    } else {
        target = expand_cd_path(args[1]);
    }

    if (::chdir(target.c_str()) != 0) {
        std::perror("cd");
        return 1;
    }

    std::string newpwd = get_cwd_string();
    update_pwd_vars(oldpwd, newpwd);
    return 0;
}

static int builtin_exit(const std::vector<std::string>& args)
{
    int code = 0;

    if (args.size() >= 2) {
        try {
            code = std::stoi(args[1]);
        } catch (...) {
            std::cerr << "exit: numeric argument required\n";
            std::exit(2);
        }
    }

    std::exit(code);
}

bool is_builtin(const std::vector<std::string>& args)
{
    if (args.empty())
        return false;

    return args[0] == "cd"
        || args[0] == "pwd"
        || args[0] == "exit";
}

int run_builtin(ShellState&, const std::vector<std::string>& args)
{
    if (args.empty())
        return 0;

    if (args[0] == "cd")
        return builtin_cd(args);
    if (args[0] == "pwd")
        return builtin_pwd();
    if (args[0] == "exit")
        return builtin_exit(args);

    return 1;
}

std::string make_prompt()
{
    return display_path_with_tilde(get_cwd_string()) + " $ ";
}