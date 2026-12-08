#include "client_launcher.cpp"
#include "active_file.h"
#include <iostream>

static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
template<class F> static void mustReject(F action,const char* message){
    try{action();}catch(const std::exception&){return;}
    throw std::runtime_error(message);
}
static void writeFixture(const fs::path& file,const char* bytes){
    std::ofstream out(file,std::ios::binary);out<<bytes;out.close();require(bool(out),"cannot write test fixture");
}
static std::wstring environmentValue(const wchar_t* name){
    DWORD size=GetEnvironmentVariableW(name,nullptr,0);
    if(!size)return {};
    std::wstring value(size,L'\0');
    DWORD length=GetEnvironmentVariableW(name,value.data(),size);
    require(length<size,"environment read failed");value.resize(length);return value;
}
static int environmentChild(const wchar_t* directory,const wchar_t* prefix){
    wchar_t cwd[MAX_PATH]={};GetCurrentDirectoryW(MAX_PATH,cwd);
    return fs::path(cwd)==fs::path(directory) && environmentValue(L"Path").rfind(prefix,0)==0?0:5;
}
static void testEnvironment(const fs::path& root,const fs::path& program){
    const auto directory=root/L"ambiente João"/L"System";
    fs::create_directories(directory);
    const auto exe=directory.parent_path()/L"MSMONEY.EXE";
    const auto parentPath=environmentValue(L"Path");
    auto block=moneyEnvironment(exe,directory);
    require(block.size()>1 && !block.back() && !block[block.size()-2],"missing environment terminators");
    std::wstring childPath;int count=0;
    for(auto item=block.data();*item;item+=wcslen(item)+1){
        if(!_wcsnicmp(item,L"PATH=",5)){childPath=item+5;++count;}
    }
    const auto expected=directory.wstring()+(parentPath.empty()?L"":L";"+parentPath);
    require(count==1 && childPath==expected,"component search path or inherited Path changed");
    require(environmentValue(L"Path")==parentPath,"launcher changed its own Path");
    auto args=L"\""+program.wstring()+L"\" /environment \""+directory.wstring()+L"\" \""+directory.wstring()+L"\"";
    PROCESS_INFORMATION process={};STARTUPINFOW startup={};startup.cb=sizeof(startup);
    require(CreateProcessW(program.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|CREATE_UNICODE_ENVIRONMENT,
        block.data(),directory.c_str(),&startup,&process)!=FALSE,"child environment process failed");
    FileHandle child(process.hProcess);CloseHandle(process.hThread);
    require(WaitForSingleObject(child.value,10000)==WAIT_OBJECT_0,"child environment process did not exit");
    DWORD code=1;require(GetExitCodeProcess(child.value,&code) && code==0,"child did not receive the component directory and Unicode Path");
    std::cout<<"OK: child DLL search path, Unicode directory, preserved parent environment.\n";
}
static int holdTestFile(const wchar_t* file,const wchar_t* ready,const wchar_t* stop){
    FileHandle handle(CreateFileW(file,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
    FileHandle signal(OpenEventW(EVENT_MODIFY_STATE,FALSE,ready));
    FileHandle wait(OpenEventW(SYNCHRONIZE,FALSE,stop));
    if(handle.value==INVALID_HANDLE_VALUE || !signal.value || !wait.value || !SetEvent(signal.value))return 3;
    return WaitForSingleObject(wait.value,30000)==WAIT_OBJECT_0?0:4;
}
static void testActiveFile(const fs::path& root,const fs::path& program){
    auto base=root/L"one"/L"Mesmo.mny", homonym=root/L"two"/L"Mesmo.mny", other=root/L"two"/L"Outro.mny";
    fs::create_directories(base.parent_path());fs::create_directories(other.parent_path());
    for(auto& file:{base,homonym,other})writeFixture(file,"file ownership fixture");
    {
        FileHandle lock(CreateFileW(base.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr));
        require(lock.value!=INVALID_HANDLE_VALUE,"exclusive fixture failed");
        require(active_file::heldByCurrentProcess(base),"exclusive file not detected");
        bool queried=false;
        const bool direct=active_file::heldByOwnHandle(base.wstring(),queried);
        if(queried)require(direct,"own-handle check lost the exclusive financial file");
        require(!active_file::heldByCurrentProcess(homonym) && !active_file::heldByCurrentProcess(other),"other path accepted");
    }
    require(!active_file::heldByCurrentProcess(base),"closed file accepted");
    {
        bool queried=false;
        require(!active_file::heldByOwnHandle(base.wstring(),queried),"metadata reference counted as the working financial file");
    }
    auto prefix=L"Local\\MoneyParcelasQa-"+std::to_wstring(GetCurrentProcessId());
    auto ready=prefix+L"-ready", stop=prefix+L"-stop";
    FileHandle signal(CreateEventW(nullptr,TRUE,FALSE,ready.c_str()));
    FileHandle finish(CreateEventW(nullptr,TRUE,FALSE,stop.c_str()));
    require(signal.value && finish.value,"cannot create test events");
    auto args=L"\""+program.wstring()+L"\" /hold \""+base.wstring()+L"\" "+ready+L" "+stop;
    PROCESS_INFORMATION process={}; STARTUPINFOW startup={};startup.cb=sizeof(startup);
    require(CreateProcessW(program.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&process)!=FALSE,"cannot start second file holder");
    FileHandle child(process.hProcess);CloseHandle(process.hThread);
    require(WaitForSingleObject(signal.value,10000)==WAIT_OBJECT_0,"other process did not signal");
    const bool foreignAccepted=active_file::heldByCurrentProcess(base);
    {
        FileHandle shared(CreateFileW(base.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
        require(shared.value!=INVALID_HANDLE_VALUE,"shared fixture failed");
        const bool ownFileWithReader=active_file::heldByCurrentProcess(base);
        SetEvent(finish.value);
        require(WaitForSingleObject(child.value,10000)==WAIT_OBJECT_0,"other process did not exit");
        require(!foreignAccepted,"foreign process accepted as this Money");
        require(ownFileWithReader,"additional reader hid this process's open file");
        require(active_file::heldByCurrentProcess(base),"re-opened file with one holder not detected");
        require(!active_file::heldByCurrentProcess(homonym),"homonym accepted after reopening the original");
    }
    require(!active_file::heldByCurrentProcess(base),"closed file was cached after reopening");
    require(!active_file::heldByCurrentProcess(root) && !active_file::heldByCurrentProcess(root/L"missing"),"invalid path accepted");
}
// Use copies in the new test directory; never write into either reference installation.
static void testCompatibility(const fs::path& reference,const fs::path& fixture){
    verifyMoney(reference);
    const auto system=fixture/L"System";
    fs::create_directories(system);
    const auto exe=fixture/L"MSMONEY.EXE";
    fs::copy_file(reference,exe);
    const wchar_t* names[]={L"mnyob99.dll",L"mscofd.dll",L"msofd.dll",L"mnyutil.dll"};
    for(const auto name:names){
        fs::path source=reference.parent_path()/name;
        if(!fs::exists(source))source=reference.parent_path()/L"System"/name;
        fs::copy_file(source,system/name);
        fs::permissions(system/name,fs::perms::owner_write,fs::perm_options::add);
    }
    require(verifyMoney(exe)==fs::absolute(system),"System component directory not selected");
    for(const auto name:names)fs::rename(system/name,fixture/name);
    require(verifyMoney(exe)==fs::absolute(fixture),"root component directory not selected");
    fs::rename(fixture/names[0],system/names[0]);
    mustReject([&]{verifyMoney(exe);},"split component set accepted");
    fs::copy_file(system/names[0],fixture/names[0]);
    verifyMoney(exe); // Matching duplicate.
    writeFixture(system/names[0],"unexpected");
    mustReject([&]{verifyMoney(exe);},"invalid System duplicate hidden by valid root");
    fs::copy_file(fixture/names[0],system/names[0],fs::copy_options::overwrite_existing);
    for(size_t i=1;i<4;++i)fs::copy_file(fixture/names[i],system/names[i]);
    writeFixture(fixture/names[0],"unexpected");
    mustReject([&]{verifyMoney(exe);},"invalid root duplicate hidden by valid System");
    fs::remove(fixture/names[0]);
    fs::remove(system/names[0]);
    mustReject([&]{verifyMoney(exe);},"missing component accepted");
    fs::path source=reference.parent_path()/names[0];
    if(!fs::exists(source))source=reference.parent_path()/L"System"/names[0];
    fs::copy_file(source,system/names[0]);
    verifyMoney(exe);
    fs::permissions(exe,fs::perms::owner_write,fs::perm_options::add);
    std::fstream edit(exe,std::ios::in|std::ios::out|std::ios::binary);
    char byte=0;edit.read(&byte,1);edit.seekp(0);edit.put(static_cast<char>(byte^1));edit.close();
    require(bool(edit) && fs::file_size(exe)==fs::file_size(reference),"invalid mutation fixture");
    mustReject([&]{verifyMoney(exe);},"single-byte change in executable accepted");
}
static int runTests(int argc,wchar_t** argv){
    if(argc==4 && std::wstring(argv[1])==L"/environment")return environmentChild(argv[2],argv[3]);
    if(argc==5 && std::wstring(argv[1])==L"/hold")return holdTestFile(argv[2],argv[3],argv[4]);
    if(argc<2 || argc>5)return 2;
    const auto root=fs::absolute(argv[argc-1]);
    require(!fs::exists(root) || fs::is_empty(root),"test directory must be empty");
    fs::create_directories(root);
    testActiveFile(root,fs::absolute(argv[0]));
    testEnvironment(root,fs::absolute(argv[0]));
    for(int i=1;i<argc-1;++i){
        testCompatibility(fs::absolute(argv[i]),root/(L"compat-"+std::to_wstring(i)));
        std::cout<<"OK: reference "<<i<<", original layouts, conflicting and missing components, modified executable.\n";
    }
    if(argc==2)std::cout<<"Real Money compatibility check skipped (no reference executable supplied).\n";
    const auto fake=root/L"incompativel.exe";writeFixture(fake,"incompatible");
    mustReject([&]{verifyMoney(fake);},"incompatible executable accepted");
    const auto base=root/L"arquivo teste.mny";writeFixture(base,"test backup bytes");
    auto backup=ensureBackup(root,base.wstring());
    const auto original=file_hash::sha256(backup);
    require(!original.empty() && original==file_hash::sha256(base),"backup content changed");
    writeFixture(base,"changed after first use");
    require(ensureBackup(root,base.wstring())==backup && file_hash::sha256(backup)==original,"first backup replaced");
    mustReject([&]{ensureBackup(root,backup.wstring());},"snapshot accepted as working file");
    mustReject([&]{ensureBackup(root,(root/L"missing.mny").wstring());},"missing source accepted");
    {
        FileHandle writer(CreateFileW(base.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
        require(writer.value!=INVALID_HANDLE_VALUE,"writer fixture failed");
        mustReject([&]{ensureBackup(root,base.wstring());},"file open for writing accepted");
    }
    auto checksum=backup;checksum+=L".sha256";
    fs::remove(checksum);
    require(ensureBackup(root,base.wstring())==backup && fs::exists(checksum),"legacy snapshot not adopted");
    writeFixture(backup,"changed snapshot");
    mustReject([&]{ensureBackup(root,base.wstring());},"changed snapshot accepted");
    fs::remove(backup);
    mustReject([&]{ensureBackup(root,base.wstring());},"missing registered snapshot silently recreated");
    fs::remove(checksum);
    writeFixture(backup,"");
    mustReject([&]{ensureBackup(root,base.wstring());},"empty legacy snapshot accepted");
    auto other=root/L"outra.mny";writeFixture(other,"");
    mustReject([&]{ensureBackup(root,other.wstring());},"empty financial file accepted");

    auto ini=root/L"abertura.ini";
    const auto program=L"C:\\金額\\Money99.exe", account=L"C:\\支出\\João.mny";
    saveSettings(ini,program,account);
    require(readSetting(ini,L"programa")==program && readSetting(ini,L"arquivo")==account,"Unicode selections corrupted");
    {
        FileHandle locked(CreateFileW(ini.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
        require(locked.value!=INVALID_HANDLE_VALUE,"settings lock failed");
        mustReject([&]{saveSettings(ini,L"changed",L"also changed");},"locked settings replaced");
    }
    require(readSetting(ini,L"programa")==program && readSetting(ini,L"arquivo")==account,"partially updated selection");
    std::cout<<"OK: file ownership, incompatible executable rejection, backup integrity and locks, legacy snapshots, isolated Unicode settings.\n";
    return 0;
}
int wmain(int argc,wchar_t** argv){
    try{return runTests(argc,argv);}
    catch(const std::exception& error){std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}
}
