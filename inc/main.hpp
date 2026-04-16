#pragma once

#include <iostream>
#include <regex>
#include <string>
#include <sstream>
#include <vector>
#include <sys/types.h>
#include <sys/wait.h>
#include <filesystem>
#include <fcntl.h>
#include <unistd.h>
#include <regex>
#include <unordered_set>
#include <unordered_map>
#include <functional>
#include <signal.h>

#include "buildin_commands.hpp"

namespace lml{
    using std::string;using std::stringstream;using std::vector;
    using std::regex;using std::endl;

    string build_prompt();
    vector<string> divide_by_blank(string);
    bool check_exit(string str);
    int exec_with_vec(vector<string>);

    bool _is_buildin_commands(string);
    int _exec_buildin_commands(vector<string>);
    vector<string> _analyze_redirection(vector<string>& argv,int& fd_in,int& fd_out);

    string build_prompt(){
        string cwd = std::filesystem::current_path().string();
        regex re(R"(^/home/[^/]+)");
        return (std::regex_replace(cwd,re,"~")+"$");
    }

    vector<string> divide_by_blank(string in_str){
        stringstream ss(in_str);
        string word;
        vector<string> out_vec;
        while(ss >> word)
            out_vec.push_back(word);
        return out_vec;
    }

    bool check_exit(string str){
        regex pattern(R"(^\s*exit\s*$)");
        return std::regex_match(str,pattern);
    }

    vector<string> _analyze_redirection(vector<string>& argv,int& fd_in,int& fd_out){
        vector<string> out_vec;
        for(auto i=0;i<argv.size();i++){
            if(argv[i] == "<"){
                if(i+1 >= argv.size()){
                    std::cerr<<"syntax error: missing file after <"<<endl;
                    return {};
                }
                if(fd_in != STDIN_FILENO && fd_in >= 0) close(fd_in);
                fd_in = open(argv[i+1].c_str(),O_RDONLY);
                if(fd_in < 0){
                    perror(("open < "+argv[i+1]).c_str());
                    return {};
                }
                i++;
            }else if(argv[i] == ">"){
                if(i+1 >= argv.size()){
                    std::cerr<<"syntax error: missing file after >"<<endl;
                    return {};
                }
                if(fd_out != STDOUT_FILENO && fd_out >= 0) close(fd_out);
                fd_out = open(argv[i+1].c_str(),O_WRONLY|O_CREAT|O_TRUNC,0644);
                if(fd_out < 0){
                    perror(("open > "+argv[i+1]).c_str());
                    return {};
                }
                i++;
            }else{
                out_vec.push_back(argv[i]);
            }
        }
        return out_vec;
    }

    int exec_with_vec(vector<string> in_vec){
        if(in_vec.empty()){
            std::cerr<<"empty exec"<<endl;
            return 1;
        }

        vector<vector<string>> missions;
        vector<string> now;

        for(auto& s:in_vec){
            if(s == "|"){
                if(now.empty()){
                    std::cerr<<"syntax error near |"<<endl;
                    return 1;
                }
                missions.push_back(now);
                now.clear();
            }else{
                now.push_back(s);
            }
        }
        if(now.empty()){
            std::cerr<<"syntax error near |"<<endl;
            return 1;
        }
        missions.push_back(now);

        if(missions.size() == 1 && !missions[0].empty() && _is_buildin_commands(missions[0][0])){
            return _exec_buildin_commands(missions[0]);
        }

        vector<int> pipefds;
        vector<pid_t> pids;

        for(auto i=0;i+1<missions.size();i++){
            int pipefd[2];
            if(pipe(pipefd) < 0){
                perror("pipe");
                for(auto fd:pipefds) close(fd);
                return 1;
            }
            pipefds.push_back(pipefd[0]);
            pipefds.push_back(pipefd[1]);
        }

        for(auto i=0;i<missions.size();i++){
            pid_t pid = fork();
            if(pid < 0){
                perror("fork");
                for(auto fd:pipefds) close(fd);
                return 1;
            }

            if(pid == 0){//child
                signal(SIGINT, SIG_DFL);

                int fd_in = STDIN_FILENO;
                int fd_out = STDOUT_FILENO;

                if(i > 0) fd_in = pipefds[(i-1)*2];
                if(i < missions.size()-1) fd_out = pipefds[i*2+1];

                vector<string> argv = _analyze_redirection(missions[i],fd_in,fd_out);
                if(argv.empty()){
                    for(auto fd:pipefds) close(fd);
                    if(fd_in != STDIN_FILENO && fd_in >= 0) close(fd_in);
                    if(fd_out != STDOUT_FILENO && fd_out >= 0 && fd_out != fd_in) close(fd_out);
                    _exit(1);
                }

                if(_is_buildin_commands(argv[0])){
                    for(auto fd:pipefds) close(fd);
                    if(fd_in != STDIN_FILENO){
                        if(dup2(fd_in,STDIN_FILENO) < 0){
                            perror("dup2 fd_in");
                            _exit(1);
                        }
                    }
                    if(fd_out != STDOUT_FILENO){
                        if(dup2(fd_out,STDOUT_FILENO) < 0){
                            perror("dup2 fd_out");
                            _exit(1);
                        }
                    }
                    if(fd_in != STDIN_FILENO && fd_in >= 0) close(fd_in);
                    if(fd_out != STDOUT_FILENO && fd_out >= 0 && fd_out != fd_in) close(fd_out);
                    _exit(_exec_buildin_commands(argv));
                }

                if(fd_in != STDIN_FILENO){
                    if(dup2(fd_in,STDIN_FILENO) < 0){
                        perror("dup2 fd_in");
                        _exit(1);
                    }
                }
                if(fd_out != STDOUT_FILENO){
                    if(dup2(fd_out,STDOUT_FILENO) < 0){
                        perror("dup2 fd_out");
                        _exit(1);
                    }
                }

                for(auto fd:pipefds) close(fd);
                if(fd_in != STDIN_FILENO && fd_in >= 0) close(fd_in);
                if(fd_out != STDOUT_FILENO && fd_out >= 0 && fd_out != fd_in) close(fd_out);

                vector<char*> c_str_vec;
                for(auto& s:argv)
                    c_str_vec.push_back(s.data());
                c_str_vec.push_back(nullptr);

                execvp(argv[0].c_str(),c_str_vec.data());
                perror("execvp");
                _exit(127);
            }else{
                pids.push_back(pid);
            }
        }

        for(auto fd:pipefds) close(fd);

        int out_status = 0;
        for(auto pid:pids){
            int status;
            if(waitpid(pid,&status,0) < 0){
                perror("waitpid");
                out_status = 1;
                continue;
            }
            if(WIFEXITED(status)) out_status = out_status || WEXITSTATUS(status);
            else if(WIFSIGNALED(status)){
                std::cerr<<"child "<<pid<<" killed by signal "<<WTERMSIG(status)<<endl;
                out_status = 1;
            }else{
                std::cerr<<"error child status = "<<status<<endl;
                out_status = 1;
            }
        }
        return out_status;
    }

    bool _is_buildin_commands(string str){
        std::unordered_set<string> buildin_commands = {"cd"};
        return (buildin_commands.find(str) != buildin_commands.end());
    }

    int _exec_buildin_commands(vector<string> in_vec){
        std::unordered_map<string,std::function<int(vector<string>)>> func_map
            = {{"cd",_build_in_cd}};
        return func_map[in_vec[0]](in_vec);
    }
}