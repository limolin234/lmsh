#include "main.hpp"
#include <iostream>
#include <vector>
#include <string>
#include <csignal>
#include <cstdlib>
#include <unistd.h>
#include <regex>
#include <readline/readline.h>
#include <readline/history.h>

volatile sig_atomic_t g_sigint = 0;

void sigint_handler(int signo)
{
    (void)signo;
    g_sigint = 1;
    write(STDOUT_FILENO, "\n", 1);
    rl_replace_line("", 0);   // 清空当前输入
    rl_on_new_line();         // 告诉 readline 换到新行
    rl_redisplay();           // 重新显示 prompt
}

int main(){
    using std::string;using std::cout;using std::endl;using std::vector;
    bool is_interactive = isatty(STDIN_FILENO);
    if(is_interactive) signal(SIGINT, sigint_handler);
    while(1){
        char* c_line = readline(is_interactive?lml::build_prompt().c_str():"");
        if(c_line == 0) break;
        std::string line(c_line);free(c_line);c_line = nullptr;
        if(line.empty()) continue;
        if(is_interactive) add_history(line.c_str());
        //基本处理和解析 处理EOF退出 获取(c_str)line

        if(lml::check_exit(line)) break;
        //lml::exec_with_vec(lml::divide_by_blank(line));
        vector<lml::mission> missions = lml::divide_by_pipe(line);
        lml::exec_with_missons(missions);
    }
}