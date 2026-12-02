#pragma once
#include <windows.h>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace installments {
inline std::wstring identityCase(const std::wstring& text){
    if(text.empty())return {};
    int size=LCMapStringW(LOCALE_INVARIANT,LCMAP_UPPERCASE,text.data(),static_cast<int>(text.size()),nullptr,0);
    if(!size)throw std::runtime_error("Não foi possível identificar a conta ou o arquivo.");
    std::wstring result(size,L'\0');
    if(LCMapStringW(LOCALE_INVARIANT,LCMAP_UPPERCASE,text.data(),static_cast<int>(text.size()),result.data(),size)!=size)
        throw std::runtime_error("Não foi possível identificar a conta ou o arquivo.");
    return result;
}
inline std::wstring journalBaseIdentity(const std::wstring& path){
    auto value=identityCase(std::filesystem::path(path).lexically_normal().native());
    if(value.rfind(L"\\\\?\\UNC\\",0)==0)return L"\\\\"+value.substr(8);
    if(value.rfind(L"\\\\?\\",0)==0 && value.size()>6 && value[5]==L':')return value.substr(4);
    return value;
}
inline std::wstring journalFileObject(const std::wstring& path){
    // Query metadata only. Even an exclusive data handle held by Money is
    // compatible with this open. Never keep this handle during the owner check.
    HANDLE file=CreateFileW(path.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return {};
    FILE_ID_INFO info{};
    bool ok=GetFileInformationByHandleEx(file,FileIdInfo,&info,sizeof(info))!=FALSE;
    CloseHandle(file);
    if(!ok || !info.VolumeSerialNumber)return {};
    static constexpr wchar_t digits[]=L"0123456789ABCDEF";
    wchar_t value[49]={};
    swprintf_s(value,L"%016llX",static_cast<unsigned long long>(info.VolumeSerialNumber));
    bool hasId=false;
    for(size_t i=0;i<sizeof(info.FileId.Identifier);++i){
        auto byte=info.FileId.Identifier[i];
        hasId=hasId || byte!=0;
        value[16+2*i]=digits[byte>>4];
        value[17+2*i]=digits[byte&15];
    }
    return hasId?value:L"";
}
enum class JournalFileMatch {same,different,replaced,unverified};
inline JournalFileMatch journalFileMatch(const std::wstring& recorded,const std::wstring& current,
                                         const std::wstring& recordedId,const std::wstring& currentId){
    const bool hasRecordedId=!recordedId.empty() && recordedId!=L"__MISSING__";
    if(hasRecordedId && recordedId==currentId)return JournalFileMatch::same;
    const bool sameLocation=journalBaseIdentity(recorded)==journalBaseIdentity(current)
        || (!currentId.empty() && journalFileObject(recorded)==currentId);
    if(!sameLocation)return JournalFileMatch::different;
    if(!hasRecordedId)return JournalFileMatch::same;
    return currentId.empty()?JournalFileMatch::unverified:JournalFileMatch::replaced;
}
inline std::wstring journalHash(const std::wstring& value){
    unsigned long long hash=14695981039346656037ULL;
    for(wchar_t c:value){hash^=static_cast<unsigned short>(c);hash*=1099511628211ULL;}
    wchar_t text[17];swprintf_s(text,L"%016llx",hash);return text;
}
inline std::wstring journalKey(const std::wstring& base,const std::wstring& account){
    auto identity=journalFileObject(base);
    return journalHash((identity.empty()?journalBaseIdentity(base):identity)+L"|"+account);
}
}
