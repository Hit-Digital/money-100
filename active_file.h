#pragma once
#include <windows.h>
#include <restartmanager.h>
#include <string>
#include <vector>
#include <cstring>
#pragma comment(lib, "rstrtmgr.lib")

namespace active_file {
struct HandleEntry {
    HANDLE value;
    ULONG_PTR references,handles;
    ULONG access,type,attributes,reserved;
};
struct HandleSnapshot {
    ULONG_PTR count,reserved;
    HandleEntry entries[1];
};
struct OwnedHandle {
    HANDLE value;
    ~OwnedHandle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
// Inspect only this process. A metadata-only reference must not count as an
// already open financial file. FileIdInfo compares the volume and 128-bit file ID.
inline bool heldByOwnHandle(const std::wstring& path,bool& queried) noexcept {
    queried=false;
    using Query=LONG (NTAPI*)(HANDLE,ULONG,PVOID,ULONG,PULONG);
    const auto query=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationProcess"));
    if(!query)return false;
    OwnedHandle reference{CreateFileW(path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                     nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(reference.value==INVALID_HANDLE_VALUE)return false;
    FILE_ID_INFO expected{};
    if(!GetFileInformationByHandleEx(reference.value,FileIdInfo,&expected,sizeof(expected)))return false;
    const FILE_ID_128 empty{};
    if(!memcmp(&expected.FileId,&empty,sizeof(empty)))return false;
    try {
        std::vector<unsigned char> buffer(65536);
        for(int attempt=0;attempt<5;++attempt){
            ULONG needed=0;
            const auto status=query(GetCurrentProcess(),51,buffer.data(),static_cast<ULONG>(buffer.size()),&needed);
            if(status<0){
                if(needed<=buffer.size() || needed>8*1024*1024)return false;
                buffer.resize(needed);continue;
            }
            const auto snapshot=reinterpret_cast<const HandleSnapshot*>(buffer.data());
            const auto header=2*sizeof(ULONG_PTR);
            if(buffer.size()<header || snapshot->count>(buffer.size()-header)/sizeof(HandleEntry))return false;
            queried=true;
            for(ULONG_PTR i=0;i<snapshot->count;++i){
                const auto handle=snapshot->entries[i].value;
                if(handle==reference.value)continue;
                HANDLE copy=nullptr;
                if(!DuplicateHandle(GetCurrentProcess(),handle,GetCurrentProcess(),&copy,0,FALSE,DUPLICATE_SAME_ACCESS))continue;
                OwnedHandle candidate{copy};
                FILE_ID_INFO actual{};
                if(GetFileType(copy)==FILE_TYPE_DISK &&
                   GetFileInformationByHandleEx(copy,FileIdInfo,&actual,sizeof(actual)) &&
                   actual.VolumeSerialNumber==expected.VolumeSerialNumber &&
                   !memcmp(&actual.FileId,&expected.FileId,sizeof(actual.FileId)))return true;
            }
            return false;
        }
    }catch(const std::exception&){return false;}
    return false;
}
// Restart Manager reuses stale results within a session even when the same
// resource is re-registered. Each check needs its own session to detect a
// financial file being closed or switched between two installment saves.
inline bool heldByCurrentProcess(const std::wstring& path) noexcept {
    const DWORD attributes=GetFileAttributesW(path.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_DIRECTORY))return false;
    bool queried=false;
    const bool held=heldByOwnHandle(path,queried);
    if(queried)return held;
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
