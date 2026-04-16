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
#include <cstdlib>
#include <regex>
#include <unordered_set>

namespace lml{
    using std::string;using std::stringstream;using std::vector;
    using std::regex;using std::endl;
    
    int _build_in_cd(vector<string>);

    int _build_in_cd(vector<string> argv){   
        if(argv.size() > 2){std::cerr<<"cd: too many arguments"<<endl;return 1;}
        string path;
        if(argv.size() == 1 || argv[1] == "~"){
            const char* home = getenv("HOME");
            if(home == nullptr){std::cerr<<"cd: HOME not set"<<endl;return 1;}
            path = home;
        }else path = argv[1];
        if(chdir(path.c_str()) < 0){perror("cd");return 1;}
        return 0;
    }
}