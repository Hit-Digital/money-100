#pragma once
#include "batch_model.h"

namespace installments {
inline std::wstring journalValue(const std::filesystem::path& path,const wchar_t* name){
    wchar_t text[4096];
    DWORD count=GetPrivateProfileStringW(L"Lote",name,L"__MISSING__",text,4096,path.c_str());
    if(count>=4095)throw std::runtime_error("Registro de recuperação grande demais.");
    return text;
}
struct AccountJournals {
    std::wstring stableKey;
    std::wstring pendingKey;
    std::vector<std::wstring> settingsKeys;
};
inline AccountJournals findAccountJournals(const std::filesystem::path& stateDirectory,const std::wstring& base,const std::wstring& account){
    const auto baseId=journalFileObject(base);
    AccountJournals found;
    found.stableKey=journalKey(base,account);
    bool reusePathSettings=true;
    // Earlier releases hashed the literal spellings. The journal itself carries
    // the complete base and account, so arbitrary older spellings are discoverable.
    for(const auto& entry:std::filesystem::directory_iterator(stateDirectory)){
        const auto name=identityCase(entry.path().filename().native());
        if(name.size()!=25 || name.rfind(L"LOTE-",0)!=0 || name.substr(21)!=L".INI")continue;
        auto key=name.substr(5,16);
        if(key.find_first_not_of(L"0123456789ABCDEF")!=std::wstring::npos)continue;
        for(auto& c:key)if(c>=L'A' && c<=L'F')c+=L'a'-L'A';
        auto read=[&](const wchar_t* field){return journalValue(entry.path(),field);};
        auto match=journalFileMatch(unhex(read(L"base")),base,read(L"fileIdentity"),baseId);
        if(match==JournalFileMatch::different || unhex(read(L"account"))!=account){
            if(key==found.stableKey)throw std::runtime_error("O nome do registro de recuperação já pertence a outra base ou conta.");
            continue;
        }
        if(match!=JournalFileMatch::same){
            if(read(L"phase")==L"done" && key!=found.stableKey){reusePathSettings=false;continue;}
            if(match==JournalFileMatch::replaced)throw std::runtime_error("O arquivo financeiro deste lote foi substituído no mesmo local. Confira o arquivo original e suas parcelas antes de continuar.");
            throw std::runtime_error("Não foi possível confirmar a identidade do arquivo de um lote existente. Confira o arquivo original antes de continuar.");
        }
        const auto batch=readBatch(read,base,account,key);
        found.settingsKeys.push_back(key);
        if(batch.phase==L"done")continue;
        if(!found.pendingKey.empty())throw std::runtime_error("Há mais de um lote pendente para esta conta. Confira os registros antes de retomar ou criar parcelas.");
        found.pendingKey=key;
    }
    if(reusePathSettings){
        found.settingsKeys.insert(found.settingsKeys.begin(),{
            journalHash(base+L"|"+account),journalHash(journalBaseIdentity(base)+L"|"+account)});
    }
    return found;
}
// File sharing applies across Windows sessions. A crashed process releases the
// reservation automatically, while the durable journal remains for recovery.
class JournalReservation {
    HANDLE handle=INVALID_HANDLE_VALUE;
public:
    JournalReservation(const std::filesystem::path& stateDirectory,const std::wstring& base,const std::wstring& account){
        const auto path=stateDirectory/(L"lote-"+journalKey(base,account)+L".lock");
        handle=CreateFileW(path.c_str(),GENERIC_WRITE|DELETE,0,nullptr,OPEN_ALWAYS,FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        if(handle==INVALID_HANDLE_VALUE)throw std::runtime_error("O registro de parcelas desta conta está ocupado ou indisponível.");
    }
    JournalReservation(const JournalReservation&)=delete;
    JournalReservation& operator=(const JournalReservation&)=delete;
    HANDLE release(){auto current=handle;handle=INVALID_HANDLE_VALUE;return current;}
    ~JournalReservation(){if(handle!=INVALID_HANDLE_VALUE)CloseHandle(handle);}
};
}
