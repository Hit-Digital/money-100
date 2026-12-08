#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include "error_text.h"
#include "file_hash.h"
namespace fs=std::filesystem;
static bool moneyRunning(){
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE)return true;
    PROCESSENTRY32W item={};item.dwSize=sizeof(item);bool found=false;
    if(Process32FirstW(snap,&item))do{if(!_wcsicmp(item.szExeFile,L"MSMONEY.EXE") || !_wcsicmp(item.szExeFile,L"MoneyPOC.exe")){found=true;break;}}while(Process32NextW(snap,&item));
    CloseHandle(snap);return found;
}
struct Target{DWORD pid;HWND window;};
static BOOL CALLBACK findTarget(HWND w,LPARAM value){
    auto target=(Target*)value;DWORD pid=0;GetWindowThreadProcessId(w,&pid);wchar_t title[256]={};GetWindowTextW(w,title,256);
    if(pid==target->pid && IsWindowVisible(w) && !GetWindow(w,GW_OWNER) && GetMenu(w) && wcsstr(title,L"Microsoft Money")){target->window=w;return FALSE;}return TRUE;
}
static std::wstring choose(const wchar_t* title,const wchar_t* filter){
    wchar_t path[MAX_PATH]={};OPENFILENAMEW dialog={};dialog.lStructSize=sizeof(dialog);dialog.lpstrTitle=title;dialog.lpstrFilter=filter;
    dialog.lpstrFile=path;dialog.nMaxFile=MAX_PATH;dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    return GetOpenFileNameW(&dialog)?path:L"";
}
static fs::path verifyMoney(const fs::path& exe){
    // Full-file SHA-256 references for Money 99 7.00.0723 (Portuguese).
    const auto digest=file_hash::sha256(exe);
    if(digest.empty())throw std::runtime_error("Não foi possível ler o programa selecionado. Selecione o MSMONEY.EXE da instalação do Money 99.");
    if(digest!=L"a808c184c9397ba49ef46b19c80fbe8b403a2471619fffe89c1840517c3d5650" &&  // original media
       digest!=L"f858434b47567be85bf998c7fcdabc35e655516474f4fc74f88c9ff0ffc9455d" &&  // tested installation
       digest!=L"0f27dfc861ce3b92bc6084d8a4a1aac87e20011f77885ca1af419b65aa09d477"){  // verified client installation
        std::string hex;
        for(wchar_t ch:digest)hex.push_back(static_cast<char>(ch));
        throw std::runtime_error("Esta cópia do MSMONEY.EXE ainda não foi validada. Nenhum arquivo financeiro foi aberto. Envie ao suporte a identificação SHA-256 abaixo.\n\n"+hex);
    }
    const struct {const char* name;const wchar_t* digest;} required[]={
        {"mnyob99.dll",L"09554dbda4b48d01370e247ba7a5881b07ac183aad7b21782903e28df36614df"},
        {"mscofd.dll",L"86e8ebae269530e71a9a14ba28d7207468fc957beebf4bf7c7fe3330a2090aa3"},
        {"msofd.dll",L"bf01549588b34019171b88eb1396e801744415c8995e3115cc62df688c7a517e"},
        {"mnyutil.dll",L"23555ab269fda97492b6e89b16049498a27af6a4a26da3d9d3d48a9132cf0985"}};
    const fs::path folders[]={exe.parent_path(),exe.parent_path()/L"System"};
    bool complete[]={true,true};
    for(const auto& file:required){
        bool found=false;
        for(size_t i=0;i<2;++i){
            const auto path=folders[i]/file.name;
            if(!fs::exists(path)){complete[i]=false;continue;}
            found=true;
            // A matching copy must never mask an unexpected copy in the other directory.
            if(file_hash::sha256(path)!=file.digest)
                throw std::runtime_error(std::string("O arquivo ")+file.name+" não pôde ser validado. Nenhum arquivo financeiro foi aberto.");
        }
        if(!found)throw std::runtime_error(std::string("Não foi encontrado o arquivo ")+file.name+" na instalação do Money 99. Nenhum arquivo financeiro foi aberto.");
    }
    if(!complete[0] && !complete[1])
        throw std::runtime_error("Os componentes do Money 99 precisam estar juntos na pasta do programa ou na subpasta System. Nenhum arquivo financeiro foi aberto.");
    return fs::absolute(folders[complete[0]?0:1]);
}
static std::vector<wchar_t> moneyEnvironment(const fs::path& exe,const fs::path& components){
    auto raw=GetEnvironmentStringsW();
    if(!raw)throw std::runtime_error("Não foi possível preparar o ambiente de abertura do Money.");
    struct Environment {LPWCH value;~Environment(){FreeEnvironmentStringsW(value);}} inherited{raw};
    std::vector<std::wstring> entries;
    std::wstring previousPath;
    for(auto item=raw;*item;item+=wcslen(item)+1){
        if(!_wcsnicmp(item,L"PATH=",5))previousPath=item+5;
        else entries.emplace_back(item);
    }
    auto path=components.wstring();
    const auto system=fs::absolute(exe.parent_path()/L"System");
    if(system!=components && fs::is_directory(system))path+=L";"+system.wstring();
    if(!previousPath.empty())path+=L";"+previousPath;
    entries.push_back(L"Path="+path);
    std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return _wcsicmp(a.c_str(),b.c_str())<0;});
    std::vector<wchar_t> block;
    for(const auto& entry:entries){block.insert(block.end(),entry.begin(),entry.end());block.push_back(0);}
    block.push_back(0);
    return block;
}
static std::wstring readSetting(const fs::path& ini,const wchar_t* key){wchar_t value[MAX_PATH]={};GetPrivateProfileStringW(L"Money",key,L"",value,MAX_PATH,ini.c_str());return value;}
struct FileHandle {
    HANDLE value;
    explicit FileHandle(HANDLE handle) : value(handle) {}
    ~FileHandle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    FileHandle(const FileHandle&)=delete;
    FileHandle& operator=(const FileHandle&)=delete;
};
struct TemporaryFile {
    fs::path path;
    explicit TemporaryFile(const fs::path& folder){
        wchar_t temporary[MAX_PATH]={};
        if(!GetTempFileNameW(folder.c_str(),L"m99",0,temporary))throw std::runtime_error("Não foi possível criar o arquivo temporário.");
        path=temporary;
    }
    ~TemporaryFile(){ DeleteFileW(path.c_str()); }
    void publish(const fs::path& target,bool replace=false){
        DWORD flags=MOVEFILE_WRITE_THROUGH | (replace?MOVEFILE_REPLACE_EXISTING:0);
        if(!MoveFileExW(path.c_str(),target.c_str(),flags))throw std::runtime_error("Não foi possível concluir a gravação do arquivo.");
    }
};
static void writeAll(const fs::path& path,const void* data,DWORD size){
    FileHandle file(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    DWORD written=0;
    if(file.value==INVALID_HANDLE_VALUE || !WriteFile(file.value,data,size,&written,nullptr) || written!=size || !FlushFileBuffers(file.value))
        throw std::runtime_error("Não foi possível gravar o arquivo.");
}
static void saveSettings(const fs::path& ini,const std::wstring& exe,const std::wstring& base){
    TemporaryFile temporary(ini.parent_path());
    std::wstring contents=L"\uFEFF[Money]\r\nprograma="+exe+L"\r\narquivo="+base+L"\r\n";
    writeAll(temporary.path,contents.data(),static_cast<DWORD>(contents.size()*sizeof(wchar_t)));
    temporary.publish(ini,true);
}
static fs::path ensureBackup(const fs::path& data,const std::wstring& base){
    auto backupFolder=data/L"Backups";fs::create_directories(backupFolder);
    // The snapshot itself must never become the working financial file.
    for(auto directory=fs::canonical(base).parent_path();;directory=directory.parent_path()){
        if(fs::equivalent(directory,backupFolder))throw std::runtime_error("Selecione seu arquivo de trabalho. A cópia de segurança deve permanecer guardada.");
        if(directory==directory.root_path())break;
    }
    FileHandle source(CreateFileW(base.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    LARGE_INTEGER size={};
    if(source.value==INVALID_HANDLE_VALUE || !GetFileSizeEx(source.value,&size) || size.QuadPart<=0)
        throw std::runtime_error("Feche outros programas que usam o arquivo e selecione um arquivo financeiro válido.");
    unsigned long long key=14695981039346656037ULL;for(wchar_t ch:base){key^=(unsigned short)towlower(ch);key*=1099511628211ULL;}
    wchar_t name[64];swprintf_s(name,L"%016llx-antes-de-parcelas.mny",key);auto backup=backupFolder/name;
    auto checksum=backup;checksum+=L".sha256";
    if(!fs::exists(backup)){
        if(fs::exists(checksum))throw std::runtime_error("A cópia de segurança original está ausente. Restaure a cópia antes de abrir o Money.");
        TemporaryFile temporary(backupFolder);
        if(!CopyFileW(base.c_str(),temporary.path.c_str(),FALSE))throw std::runtime_error("Não foi possível criar a cópia de segurança inicial.");
        auto digest=file_hash::sha256(base);
        if(digest.empty() || digest!=file_hash::sha256(temporary.path))throw std::runtime_error("A cópia de segurança não confere. O Money não foi aberto.");
        temporary.publish(backup);
    }
    // Earlier installations have a snapshot but no digest. Establish its
    // baseline once, then check that same snapshot on every later launch.
    FileHandle snapshot(CreateFileW(backup.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
    auto digest=file_hash::sha256(backup);
    if(snapshot.value==INVALID_HANDLE_VALUE || !GetFileSizeEx(snapshot.value,&size) || size.QuadPart<=0 || digest.size()!=64)
        throw std::runtime_error("A cópia de segurança está vazia ou ilegível. Confira a pasta de backups.");
    std::string expected;
    for(wchar_t hex: digest)expected.push_back(static_cast<char>(hex));
    if(fs::exists(checksum)){
        std::ifstream in(checksum,std::ios::binary);
        char stored[64];
        if(!in.read(stored,sizeof(stored)) || in.peek()!=std::char_traits<char>::eof() || expected.compare(0,expected.size(),stored,sizeof(stored))!=0)
            throw std::runtime_error("A cópia de segurança foi alterada. Confira a pasta de backups antes de abrir o Money.");
    }else{
        TemporaryFile temporary(backupFolder);
        writeAll(temporary.path,expected.data(),static_cast<DWORD>(expected.size()));
        temporary.publish(checksum);
    }
    return backup;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR command,int){
    HANDLE singleton=CreateMutexW(nullptr,FALSE,L"Local\\MoneyParcelasLauncher");
    if(!singleton || GetLastError()==ERROR_ALREADY_EXISTS){if(singleton)CloseHandle(singleton);return 2;}
    int code=1;
    try{
        if(moneyRunning())throw std::runtime_error("Feche o Money e abra novamente por Money 100 para carregar a extensão.");
        wchar_t own[MAX_PATH]={},local[MAX_PATH]={};GetModuleFileNameW(nullptr,own,MAX_PATH);
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))throw std::runtime_error("Não foi possível localizar a pasta do usuário.");
        fs::path data=fs::path(local)/L"MoneyParcelas"/L"Dados";fs::create_directories(data);
        fs::path ini=data/L"abertura.ini";
        auto exe=readSetting(ini,L"programa"),base=readSetting(ini,L"arquivo");
        if(wcsstr(command,L"/configurar")){exe.clear();base.clear();}
        if(exe.empty() || !fs::exists(exe))exe=choose(L"Selecione o programa Microsoft Money 99",L"Microsoft Money (MSMONEY.EXE)\0MSMONEY.EXE;MoneyPOC.exe\0\0");
        if(exe.empty()){CloseHandle(singleton);return 0;}
        const auto components=verifyMoney(exe);
        if(base.empty() || !fs::exists(base))base=choose(L"Selecione seu arquivo financeiro do Money",L"Arquivo do Money (*.mny)\0*.mny\0\0");
        if(base.empty()){CloseHandle(singleton);return 0;}
        if(_wcsicmp(fs::path(base).extension().c_str(),L".mny"))throw std::runtime_error("Selecione um arquivo .mny existente.");
        base=fs::absolute(base).wstring();exe=fs::absolute(exe).wstring();
        // Copy before the first extension launch for each selected database.
        // The path is hashed only to name the backup; the original is untouched.
        ensureBackup(data,base);
        if(exe!=readSetting(ini,L"programa") || base!=readSetting(ini,L"arquivo"))saveSettings(ini,exe,base);
        auto library=fs::path(own).parent_path()/L"MoneyParcelas.dll";
        HMODULE dll=LoadLibraryExW(library.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH);
        auto callback=dll?(HOOKPROC)GetProcAddress(dll,"_MoneyHook@12"):nullptr;
        if(!callback){if(dll)FreeLibrary(dll);throw std::runtime_error("A extensão não foi encontrada. Reinstale Money 100.");}
        std::wstring args=L"\""+exe+L"\" \""+base+L"\"";
        auto environment=moneyEnvironment(exe,components);
        STARTUPINFOW startup={};startup.cb=sizeof(startup);PROCESS_INFORMATION process={};
        if(!CreateProcessW(exe.c_str(),&args[0],nullptr,nullptr,FALSE,CREATE_UNICODE_ENVIRONMENT,environment.data(),components.c_str(),&startup,&process)){FreeLibrary(dll);throw std::runtime_error("Não foi possível abrir o Money.");}
        auto eventName=L"Local\\MoneyParcelasReady-"+std::to_wstring(process.dwProcessId);
        HANDLE ready=CreateEventW(nullptr,TRUE,FALSE,eventName.c_str());
        HHOOK hook=nullptr;Target target={process.dwProcessId,nullptr};
        WaitForInputIdle(process.hProcess,10000);
        for(int attempt=0;ready && attempt<150 && !hook;++attempt){
            EnumWindows(findTarget,(LPARAM)&target);
            if(target.window){DWORD pid=0;DWORD thread=GetWindowThreadProcessId(target.window,&pid);
                if(thread && pid==process.dwProcessId){hook=SetWindowsHookExW(WH_CALLWNDPROC,callback,dll,thread);if(hook){DWORD_PTR ignored=0;SendMessageTimeoutW(target.window,WM_NULL,0,0,SMTO_ABORTIFHUNG,5000,&ignored);}}}
            if(!hook && WaitForSingleObject(process.hProcess,100)==WAIT_OBJECT_0)break;
        }
        bool active=hook && WaitForSingleObject(ready,5000)==WAIT_OBJECT_0;
        if(!active && target.window)PostMessageW(target.window,WM_CLOSE,0,0);
        if(!active)MessageBoxW(nullptr,L"A extensão não iniciou. Feche o Money e confira a instalação antes de lançar parcelas.",L"Money 100",MB_ICONERROR);
        WaitForSingleObject(process.hProcess,INFINITE);
        if(hook)UnhookWindowsHookEx(hook);if(ready)CloseHandle(ready);FreeLibrary(dll);CloseHandle(process.hThread);CloseHandle(process.hProcess);code=active?0:1;
    }catch(const std::exception& error){auto message=errorText(error);MessageBoxW(nullptr,message.c_str(),L"Money 100",MB_ICONINFORMATION);}
    CloseHandle(singleton);return code;
}
