#include <windows.h>
#include <cassert>
#include <cstdio>
#include "update-process.hpp"

std::string result(UpdateProcess& p){
    for(;;){
        auto line=p.poll();
        if(!line.empty())return line;
        Sleep(30);
    }
}
int main(int argc,char** argv){
    std::string cmd=argc>1?argv[1]:"test";
    if(cmd=="--tray"){
        if(GetFileAttributesW(L"fail-start")!=INVALID_FILE_ATTRIBUTES){
            auto marker=fopen("attempted","w");assert(marker);fclose(marker);return 2;
        }
        auto marker=fopen("started","w");assert(marker);fclose(marker);Sleep(4000);return 0;
    }
    UpdateInfo info;
    const std::string hash(64,'c');
    assert(!info.parse("READY v1.2 "+hash)&&!info.parse("READY v2.2.2 10"));
    assert(!info.parse("READY v1.2.3; "+hash)&&!info.parse("READY v1.2.3 "+hash+"!"));
    assert(!info.parse("READY v1.2.3 "+std::string(64,';')));
    assert(info.parse("READY v2.10.0 "+hash)&&info.tag==L"v2.10.0");
    if(cmd=="test")return 0;
    UpdateProcess proc;
    if(!proc.start())return 3;
    auto line=result(proc);printf("%s\n",line.c_str());fflush(stdout);proc.close();
    if(cmd=="live")return line=="CURRENT"||info.parse(line)?0:4;
    if(!info.parse(line))return 5;
    if(cmd=="corrupt"){
        // Only the isolated fixture points to this private test directory.
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr,path,MAX_PATH);
        std::wstring base=path;
        auto cache=base.substr(0,base.rfind(L'\\'))+L"\\Vesper\\Updates\\"+info.hash+L".zip";
        auto file=_wfopen(cache.c_str(),L"rb+");assert(file);
        int first=fgetc(file);rewind(file);fputc(first^1,file);fclose(file);
    }
    if(!proc.start(info,cmd=="restart"))return 6;
    line=result(proc);printf("%s\n",line.c_str());fflush(stdout);
    if(cmd=="corrupt")return line=="ERROR"?0:7;
    if(line!="STAGED"||!proc.approve())return 8;
    return 0;
}
