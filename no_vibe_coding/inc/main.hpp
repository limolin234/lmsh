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

#include "buildin_commands.hpp"

namespace lml{
    using std::string;using std::stringstream;using std::vector;
    using std::regex;using std::endl;

    struct mission{
        vector<string> argv;
        int fd_in;
        int fd_out;
    };

    string build_prompt();
    vector<string> divide_by_blank(string);
    bool check_exit(string str);
    int exec_with_vec(vector<string>);
    vector<mission> divide_by_pipe(string);
    int exec_with_missons(vector<mission>);

    bool _is_buildin_commands(string);
    int _exec_buildin_commands(vector<string>);
    vector<string> _analyze_mission(mission& m);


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

    int exec_with_vec(vector<string> in_vec){
        if(in_vec.empty()){std::cerr<<"empty exec"<<endl;return 1;}
        pid_t pid = fork();if(pid < 0){perror("fork");return 1;}
        if(pid == 0){//child
            signal(SIGINT, SIG_DFL);
            vector<char*> c_str_vec;
            for(auto& s:in_vec)
                c_str_vec.push_back(s.data());
            c_str_vec.push_back(nullptr);
            execvp(in_vec[0].c_str(),c_str_vec.data());
            perror("execvp");_exit(127);//未找到指令的退出码
        }else{ //pid>0 father
            int status;
            if(waitpid(pid,&status,0)<0){perror("waitpid");return 1;}
            if(WIFEXITED(status)) return WEXITSTATUS(status);
            else{std::cerr<<"error child status = "<<status<<endl;_exit(1);}
        }
    }

    vector<mission> divide_by_pipe(string in_str){
        vector<string> str_vec;string now_str;vector<mission> out_vec;
        for(char ch:in_str){
            if(ch == '|'){str_vec.push_back(now_str);now_str.clear();}
            else now_str.push_back(ch);
        }
        str_vec.push_back(now_str);
        if(str_vec.empty()){std::cerr<<"empty pipe line"<<endl;return {};}
        int last_read = STDIN_FILENO;
        for(auto i=0;i<str_vec.size();i++){
            mission m;
            m.argv = divide_by_blank(str_vec[i]);
            if(m.argv.empty()){std::cerr<<"syntax error near |"<<endl;if(last_read != STDIN_FILENO) close(last_read);return {};}
            m.fd_in = last_read;m.fd_out = STDOUT_FILENO;
            if(i != str_vec.size()-1){
                int pipefd[2];
                if(pipe(pipefd) < 0){perror("pipe");if(last_read != STDIN_FILENO) close(last_read);return {};}//!!!创建了pipe没有关闭 必须手动关
                m.fd_out = pipefd[1];last_read = pipefd[0];
            }
            out_vec.push_back(m);
        }
        return out_vec;
    }

    vector<string> _analyze_mission(mission& m){ //！！！这里的打开文件后不会关闭
        vector<string> out_vec;
        for(auto i=0;i<m.argv.size();i++){
            if(m.argv[i] == "<"){
                if(i+1 >= m.argv.size()){std::cerr<<"syntax error: missing file after <"<<endl;return {};}
                if(m.fd_in != STDIN_FILENO && m.fd_in >= 0) close(m.fd_in);
                m.fd_in = open(m.argv[i+1].c_str(),O_RDONLY);
                if(m.fd_in < 0){perror(("open < "+m.argv[i+1]).c_str());return {};}
                i++;
            }else if(m.argv[i] == ">"){
                if(i+1 >= m.argv.size()){std::cerr<<"syntax error: missing file after >"<<endl;return {};}
                if(m.fd_out != STDOUT_FILENO && m.fd_out >= 0) close(m.fd_out);
                m.fd_out = open(m.argv[i+1].c_str(),O_WRONLY|O_CREAT|O_TRUNC,0644);
                if(m.fd_out < 0){perror(("open > "+m.argv[i+1]).c_str());return {};}
                i++;
            }else{
                out_vec.push_back(m.argv[i]);
            }
        }
        return out_vec;
    }

    int exec_with_missons(vector<mission> missions){ //pipe在father中手动释放 普通文件在子进程结束后自动释放
        vector<pid_t> pids;
        for(auto& task:missions){
            if(_is_buildin_commands(task.argv[0])) {_exec_buildin_commands(task.argv);continue;}
            pid_t pid = fork();if(pid < 0){perror("fork");return 1;}
            if(pid == 0){//child
                vector<string> in_vec = _analyze_mission(task);
                if(in_vec.empty()){std::cerr<<"empty exec"<<endl;_exit(1);}
                if(task.fd_in != STDIN_FILENO){
                    if(dup2(task.fd_in, STDIN_FILENO) < 0){
                        perror("dup2 fd_in");
                        _exit(1);
                    }
                    close(task.fd_in);
                    task.fd_in = STDIN_FILENO;
                }

                if(task.fd_out != STDOUT_FILENO){
                    if(dup2(task.fd_out, STDOUT_FILENO) < 0){
                        perror("dup2 fd_out");
                        _exit(1);
                    }
                    close(task.fd_out);
                    task.fd_out = STDOUT_FILENO;
                }
                vector<char*> c_str_vec;
                for(auto& s:in_vec)
                    c_str_vec.push_back(s.data());
                c_str_vec.push_back(nullptr);
                execvp(in_vec[0].c_str(),c_str_vec.data());
                perror("execvp");_exit(127);//未找到指令的退出码
            }else pids.push_back(pid);
        }
        for(auto& task:missions){
            if(task.fd_in != STDIN_FILENO) close(task.fd_in);
            if(task.fd_out != STDOUT_FILENO) close(task.fd_out);
        }
        int out_status = 0;
        for(auto pid:pids){
            int status;
            if(waitpid(pid,&status,0) < 0){perror("waitpid");out_status = 1;continue;}
            if(WIFEXITED(status)) out_status = out_status || WEXITSTATUS(status);
            else if(WIFSIGNALED(status)){std::cerr<<"child "<<pid<<" killed by signal "<<WTERMSIG(status)<<endl;out_status = 1;}
            else{std::cerr<<"error child status = "<<status<<endl;out_status = 1;}
        }
        return out_status;
    }

    bool _is_buildin_commands(string str){
        std::unordered_set<string> buildin_commands = {"cd"};
        return (buildin_commands.find(str) != buildin_commands.end());
    }

    int _exec_buildin_commands(vector<string> in_vec){ //手动保证与_is_buildin_commands完全一致
        std::unordered_map<string,std::function<int(vector<string>)>> func_map
            = {{"cd",_build_in_cd}};
        return func_map[in_vec[0]](in_vec);
    }
}