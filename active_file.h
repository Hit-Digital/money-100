#pragma once
#include <windows.h>
#include <restartmanager.h>
#include <string>
#include <vector>
#pragma comment(lib, "rstrtmgr.lib")

namespace active_file {
// Restart Manager reuses stale results within a session even when the same
// resource is re-registered. Each check needs its own session to detect a
// financial file being closed or switched between two installment saves.
inline bool heldByCurrentProcess(const std::wstring& path) noexcept {
    const DWORD attributes=GetFileAttributesW(path.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_DIRECTORY))return false;
    FILETIME started={},exited={},kernel={},user={};
    if(!GetProcessTimes(GetCurrentProcess(),&started,&exited,&kernel,&user))return false;

    DWORD session=0;
    wchar_t key[CCH_RM_SESSION_KEY+1]={};
    if(RmStartSession(&session,0,key)!=ERROR_SUCCESS)return false;
    LPCWSTR file=path.c_str();
    DWORD rebootReasons=0;
    bool found=false;
    if(RmRegisterResources(session,1,&file,0,nullptr,0,nullptr)==ERROR_SUCCESS){
        try{
            std::vector<RM_PROCESS_INFO> holders(1);
            for(int attempt=0;attempt<3;++attempt){
                UINT needed=0,count=static_cast<UINT>(holders.size());
                auto result=RmGetList(session,&needed,&count,holders.data(),&rebootReasons);
                if(result==ERROR_MORE_DATA && needed>holders.size()){
                    holders.resize(needed);
                    continue;
                }
                if(result==ERROR_SUCCESS){
                    for(UINT i=0;i<count;++i){
                        const auto& process=holders[i].Process;
                        if(process.dwProcessId==GetCurrentProcessId() && CompareFileTime(&started,&process.ProcessStartTime)==0){
                            found=true;
                            break;
                        }
                    }
                }
                break;
            }
        }catch(const std::exception&){found=false;}
    }
    RmEndSession(session);
    return found;
}
}
