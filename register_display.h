#pragma once
#include <windows.h>
#include <intrin.h>
#include <cstring>
#include <oleauto.h>
#include "file_hash.h"
#include "display_number.h"

namespace register_display {
using Getter=void* (__thiscall*)(void*,void*);
using Characters=const char* (__thiscall*)(void*);
using Destroy=void (__thiscall*)(void*);
inline Getter original=nullptr,memoGetter=nullptr;
inline Characters characters=nullptr;
inline Destroy destroy=nullptr;
inline HMODULE host=nullptr;
inline bool ready=false;
inline thread_local bool reading=false;
// Observed register draw path: Number -> formatted cell -> row -> grid.
// The formatter owns a 0x300-byte scratch area and the row a 0x100-byte
// text buffer, then sends it to ExtTextOutA. No model setter is on this path.
inline constexpr size_t renderReadSite=0x190114;
inline bool matchesRegisterPath(const size_t* frames,size_t count){
    constexpr size_t required[]={0x190114,0x19a291,0x199c43,0x1996d4};
    size_t next=0;
    for(size_t i=0;i<count && next<4;++i)if(frames[i]==required[next])++next;
    return next==4;
}
inline bool registerPath(){
    void* frames[20]={};size_t relative[20]={};
    USHORT count=CaptureStackBackTrace(0,20,frames,nullptr);
    for(USHORT i=0;i<count;++i)relative[i]=(size_t)frames[i]-(size_t)host;
    return matchesRegisterPath(relative,count);
}
// No C++ objects in the SEH boundary. Getter and destructor are native,
// version-checked COfdString operations, with a four-byte temporary object.
inline bool copyMemo(void* object,char* output,size_t capacity){
    void* temporary=nullptr;bool ok=false;
    __try {
        __try {
            memoGetter(object,&temporary);
            const char* value=characters(&temporary);
            auto count=strnlen_s(value,capacity);
            if(value && count<capacity){memcpy(output,value,count+1);ok=true;}
        } __finally {destroy(&temporary);}
    } __except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    return ok;
}
inline bool composeResult(void* result,const std::string& memo){
    if(!result)return false;
    const char* stored=characters(result);
    const auto length=strnlen_s(stored,128);if(!stored || length>=128)return false;
    std::string before(stored,length);
    auto after=installments::displayNumber(before,memo);if(after==before)return false;
    BSTR replacement=SysAllocStringByteLen(after.data(),(UINT)after.size());
    if(!replacement)return false;
    auto value=(BSTR*)result;
    BSTR previous=*value;*value=replacement;SysFreeString(previous);return true;
}
inline void inspect(void* object,void* result,size_t caller) noexcept {
    if(!ready || reading || !result || caller!=renderReadSite || !registerPath())return;
    reading=true;
    try{
        char memo[512]={};
        if(copyMemo(object,memo,sizeof(memo)))composeResult(result,memo);
    }catch(...){/* On allocation failure Money keeps its original display value. */}
    reading=false;
}
inline void* __fastcall observe(void* object,void*,void* destination){
    size_t caller=(size_t)_ReturnAddress()-(size_t)host;
    void* result=original(object,destination);
    inspect(object,result,caller);return result;
}
inline bool install(HMODULE money){
    if(ready)return true;
    wchar_t path[MAX_PATH]={};
    if(!money || !GetModuleFileNameW(money,path,MAX_PATH) ||
       file_hash::sha256(path)!=L"09554dbda4b48d01370e247ba7a5881b07ac183aad7b21782903e28df36614df")return false;
    HMODULE ofd=GetModuleHandleW(L"mscofd.dll");
    if(!ofd || !GetModuleFileNameW(ofd,path,MAX_PATH) ||
       file_hash::sha256(path)!=L"86e8ebae269530e71a9a14ba28d7207468fc957beebf4bf7c7fe3330a2090aa3")return false;
    Getter expected=(Getter)GetProcAddress(ofd,MAKEINTRESOURCEA(2784));
    memoGetter=(Getter)GetProcAddress(ofd,MAKEINTRESOURCEA(2799));
    characters=(Characters)GetProcAddress(ofd,MAKEINTRESOURCEA(627));
    destroy=(Destroy)GetProcAddress(ofd,MAKEINTRESOURCEA(502));
    auto slot=(Getter*)((BYTE*)money+0x2a4564);
    if(!expected || !memoGetter || !characters || !destroy || *slot!=expected)return false;
    DWORD protection=0;if(!VirtualProtect(slot,sizeof(*slot),PAGE_READWRITE,&protection))return false;
    original=expected;host=money;*slot=(Getter)observe;
    DWORD ignored=0;if(!VirtualProtect(slot,sizeof(*slot),protection,&ignored)){*slot=expected;return false;}
    ready=true;
    return true;
}
}
