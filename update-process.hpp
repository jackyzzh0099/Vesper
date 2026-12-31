#pragma once
#include <string>

// The helper is embedded in our binary. No downloaded text is run as script.
// Only numeric versions and hexadecimal digests can enter its argument list.
struct UpdateInfo {
    std::wstring tag,hash;
    bool parse(const std::string& line){
        if(!line.starts_with("READY v"))return false;
        auto pos=line.find(' ',7);
        if(pos==std::string::npos||line.size()!=pos+65)return false;
        int dots=0,n=0;
        for(size_t i=7;i<pos;i++){
            char c=line[i];
            if(c=='.'&&n){dots++;n=0;}
            else if(c<'0'||c>'9'||++n>5)return false;
        }
        if(!n||dots!=2)return false;
        for(size_t i=pos+1;i<line.size();i++){
            auto c=line[i];
            if(!(c>='0'&&c<='9')&&!(c>='a'&&c<='f')&&!(c>='A'&&c<='F'))return false;
        }
        tag.assign(line.begin()+6,line.begin()+pos);
        hash.assign(line.begin()+pos+1,line.end());
        return true;
    }
};

struct UpdateProcess {
    HANDLE process=nullptr,output=nullptr,input=nullptr;
    ULONGLONG deadline=0;
    std::string buffer;
    void close(){
        for(HANDLE h:{input,output,process})if(h)CloseHandle(h);
        input=output=process=nullptr;buffer.clear();
    }
    ~UpdateProcess(){close();}
    bool start(const UpdateInfo& install={},bool restart=false){
        if(process)return false;
        auto resource=FindResourceW(nullptr,MAKEINTRESOURCEW(201),MAKEINTRESOURCEW(10));
        if(!resource)return false;
        auto bytes=static_cast<const char*>(LockResource(LoadResource(nullptr,resource)));
        DWORD length=SizeofResource(nullptr,resource);
        if(!bytes||!length)return false;
        wchar_t dir[MAX_PATH]{};
        UINT size=GetSystemDirectoryW(dir,MAX_PATH);
        if(!size||size>=MAX_PATH)return false;
        std::wstring exe=std::wstring(dir)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
        std::wstring cmd=L"\""+exe+L"\" -NoLogo -NoProfile -NonInteractive -Command \"& {\n";
        cmd.append(bytes,bytes+length);
        cmd+=L"\n} -ParentId "+std::to_wstring(GetCurrentProcessId());
        if(!install.tag.empty()){
            cmd+=L" -Expected "+install.tag+L" -Digest '"+install.hash+L"'";
            if(restart)cmd+=L" -Restart";
        }
        cmd+=L"\"";
        SECURITY_ATTRIBUTES sa{sizeof sa,nullptr,TRUE};
        STARTUPINFOW si{};si.cb=sizeof si;si.dwFlags=STARTF_USESTDHANDLES;
        PROCESS_INFORMATION pi{};
        bool ready=CreatePipe(&output,&si.hStdOutput,&sa,0)&&
            SetHandleInformation(output,HANDLE_FLAG_INHERIT,0)&&
            CreatePipe(&si.hStdInput,&input,&sa,0)&&
            SetHandleInformation(input,HANDLE_FLAG_INHERIT,0);
        si.hStdError=si.hStdOutput;
        bool ok=ready&&CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,
                                      nullptr,dir,&si,&pi);
        if(si.hStdOutput)CloseHandle(si.hStdOutput);
        if(si.hStdInput)CloseHandle(si.hStdInput);
        if(!ok){close();return false;}
        CloseHandle(pi.hThread);process=pi.hProcess;
        deadline=GetTickCount64()+(install.tag.empty()?90000:15000);
        return true;
    }
    // Poll on the UI timer. Never block the window or the brightness worker.
    std::string poll(){
        if(!process)return {};
        DWORD available=0;
        if(!PeekNamedPipe(output,nullptr,0,nullptr,&available,nullptr)||available>512)return "ERROR";
        if(available){
            char data[512];DWORD n=0;
            if(!ReadFile(output,data,available,&n,nullptr)||buffer.size()+n>512)return "ERROR";
            buffer.append(data,n);
            auto end=buffer.find_first_of("\r\n");
            if(end!=std::string::npos)return end?buffer.substr(0,end):"ERROR";
        }
        if(GetTickCount64()>=deadline||WaitForSingleObject(process,0)==WAIT_OBJECT_0)return "ERROR";
        return {};
    }
    bool approve(){
        DWORD written=0;
        return WriteFile(input,"GO\r\n",4,&written,nullptr)&&written==4;
    }
};
