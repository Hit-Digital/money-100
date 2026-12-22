#define UNICODE
#define _UNICODE
#include <windows.h>
#include "batch_model.h"
#include "journal_store.h"
#include "purchase_memo.h"
#include <cassert>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

using namespace installments;
using Fields=std::map<std::wstring,std::wstring>;
static Fields fields(const std::wstring& text){
    Fields out;std::wistringstream stream(text);std::wstring line;
    while(std::getline(stream,line)){if(!line.empty()&&line.back()==L'\r')line.pop_back();auto p=line.find(L'=');if(p!=std::wstring::npos)out[line.substr(0,p)]=line.substr(p+1);}
    return out;
}
static Batch fixture(){
    Batch b;b.id=L"e77ac4e235d2";b.account=L"Cartão de teste";b.key=L"test";b.payee=L"Loja";b.category=L"Alimentação";b.memo=L"Nota 123";b.numberPrefix=L"25/11/2026";
    b.rows=planFromFirst(10000,3,{2026,12,15},true);return b;
}
static Batch load(const Fields& f,const std::wstring& base=L"C:\\test\\base.mny",const std::wstring& account=L"Cartão de teste"){
    return readBatch([&](const wchar_t* name){auto it=f.find(name);return it==f.end()?L"__MISSING__":it->second;},base,account,L"test");
}
template<class F>static void rejects(F f){bool rejected=false;try{f();}catch(const std::exception&){rejected=true;}assert(rejected);}
static void checkSpellingAndRecovery(){
    namespace fs=std::filesystem;
    const auto dir=fs::temp_directory_path()/(L"parcelas-identidade-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    assert(fs::create_directory(dir));
    const std::wstring original=L"C:\\Financeiro\\Novembro\\Família.mny";
    const std::wstring alias=L"c:/FINANCEIRO/NOVEMBRO/FAMÍLIA.MNY";
    const std::wstring other=L"C:\\Cliente2\\Novembro\\Família.mny";
    const std::wstring account=L"Cartão de crédito",changed=L"CARTÃO DE CRÉDITO";
    const auto stable=journalKey(original,account);
    assert(stable==journalKey(alias,account) && stable!=journalKey(other,account) && stable!=journalKey(original,changed));
    const auto key=journalHash(original+L"|"+account);
    const auto foreign=journalHash(other+L"|"+account);
    auto write=[&](const std::wstring& id,const Batch& batch,const std::wstring& base){
        auto path=dir/(L"lote-"+id+L".ini");
        std::ofstream file(path,std::ios::binary|std::ios::trunc);
        unsigned short bom=0xfeff;auto text=journalText(batch,base);
        file.write((const char*)&bom,2);file.write((const char*)text.data(),static_cast<std::streamsize>(text.size()*sizeof(wchar_t)));assert(file);
        return path;
    };
    Batch batch=fixture();batch.phase=L"attempt";batch.confirmed=1;batch.account=account;
    auto otherPath=write(foreign,batch,other);
    for(int v=1;v<=3;++v){
        batch.version=v;auto oldPath=write(key,batch,original);
        auto found=findAccountJournals(dir,alias,account);
        assert(findAccountJournals(dir,alias,changed).pendingKey.empty());
        assert(found.pendingKey==key && found.stableKey==stable && found.settingsKeys.back()==key);
        auto loaded=readBatch([&](const wchar_t* field){return journalValue(oldPath,field);},alias,account,found.pendingKey);
        rejects([&]{readBatch([&](const wchar_t* field){return journalValue(oldPath,field);},alias,changed,found.pendingKey);});
        assert(loaded.confirmed==1 && loaded.phase==L"attempt" && loaded.version==v);
        assert(findAccountJournals(dir,other,account).pendingKey==foreign);
        auto conflicting=write(stable,batch,alias);
        rejects([&]{findAccountJournals(dir,original,account);});
        assert(fs::exists(conflicting) && fs::exists(oldPath));
        assert(fs::remove(conflicting) && fs::remove(oldPath));
    }
    assert(WritePrivateProfileStringW(L"Lote",L"account",L"INVÁLIDO",otherPath.c_str()));
    assert(findAccountJournals(dir,alias,account).pendingKey.empty());
    rejects([&]{findAccountJournals(dir,other,account);});
    {
        JournalReservation lock(dir,original,account);
        rejects([&]{JournalReservation same(dir,alias,account);});
        JournalReservation independent(dir,other,account);
    }
    {JournalReservation again(dir,alias,account);}
    assert(fs::remove(otherPath) && fs::remove(dir));
}
static void checkFileObjectAliases(){
    namespace fs=std::filesystem;
    const auto dir=fs::temp_directory_path()/(L"parcelas-objeto-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    assert(fs::create_directory(dir));
    const auto original=dir/L"Arquivo financeiro longo.mny",alias=dir/L"Outro nome.mny",copy=dir/L"Copia.mny";
    {std::ofstream db(original,std::ios::binary);db<<"fixture";assert(db);}
    fs::create_hard_link(original,alias);
    fs::copy_file(original,copy);
    // Use the same exclusive open that our host double uses for the financial file.
    auto host=CreateFileW(original.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(host!=INVALID_HANDLE_VALUE);
    auto b=fixture();
    const auto originalId=journalFileObject(original.native());
    assert(originalId.size()==48 && originalId==journalFileObject(alias.native()) && originalId!=journalFileObject(copy.native()));
    assert(journalKey(original.native(),b.account)==journalKey(alias.native(),b.account));
    assert(journalKey(original.native(),b.account)!=journalKey(copy.native(),b.account));
    {
        JournalReservation lock(dir,original.native(),b.account);
        rejects([&]{JournalReservation same(dir,alias.native(),b.account);});
        JournalReservation independent(dir,copy.native(),b.account);
    }
    wchar_t shortPath[MAX_PATH]={};
    if(GetShortPathNameW(original.c_str(),shortPath,MAX_PATH) && original.native()!=shortPath){
        assert(journalFileObject(shortPath)==originalId && journalKey(shortPath,b.account)==journalKey(alias.native(),b.account));
    }
    assert(CloseHandle(host));
    const auto oldKey=journalHash(original.native()+L"|"+b.account);
    const auto journal=dir/(L"lote-"+oldKey+L".ini");
    auto write=[&]{
        auto text=journalText(b,original.native());
        std::ofstream file(journal,std::ios::binary|std::ios::trunc);unsigned short bom=0xfeff;
        file.write((const char*)&bom,2);file.write((const char*)text.data(),static_cast<std::streamsize>(text.size()*sizeof(wchar_t)));assert(file);
    };
    b.phase=L"attempt";b.confirmed=1;
    for(int version=1;version<=4;++version){
        b.version=version;
        if(version==4)b.fileIdentity=originalId;
        write();
        assert(findAccountJournals(dir,alias.native(),b.account).pendingKey==oldKey);
        assert(findAccountJournals(dir,copy.native(),b.account).pendingKey.empty());
    }
    assert(fs::remove(original));
    assert(findAccountJournals(dir,alias.native(),b.account).pendingKey==oldKey);
    fs::copy_file(copy,original);
    assert(journalFileObject(original.native())!=originalId);
    bool blockedReplacement=false;
    try{findAccountJournals(dir,original.native(),b.account);}
    catch(const std::exception& error){blockedReplacement=std::string(error.what()).find("substituído")!=std::string::npos;}
    assert(blockedReplacement);
    assert(findAccountJournals(dir,alias.native(),b.account).pendingKey==oldKey);
    b.phase=L"done";b.confirmed=static_cast<int>(b.rows.size());write();
    const auto replacement=findAccountJournals(dir,original.native(),b.account);
    assert(replacement.pendingKey.empty());
    assert(replacement.stableKey==journalKey(original.native(),b.account));
    assert(std::find(replacement.settingsKeys.begin(),replacement.settingsKeys.end(),oldKey)==replacement.settingsKeys.end());
    assert(fs::remove(original) && fs::remove(alias) && fs::remove(copy) && fs::remove(journal) && fs::remove(dir));
}
int wmain(int argc,wchar_t** argv){
    assert(newPurchaseMemo(L"Pedido João 42")==L"Pedido João 42");
    assert(newPurchaseMemo(L"Pedido João 42 [P99:012345abcdef:R:3/3]")==L"Pedido João 42");
    assert(newPurchaseMemo(L"[P99:012345abcdef:1/12]").empty());
    assert(newPurchaseMemo(L"Nota  [P99:012345abcdef:R:1/600]  ")==L"Nota ");
    for(const auto& invalid:{L"[P99:bad:R:1/3]",L"[P99:012345abcdef:R:0/3]",
        L"[P99:012345abcdef:R:4/3]",L"[P99:012345abcdef:R:1/3] texto",
        L"[P99:012345abcdef:R:1/3] [P99:012345abcdef:R:2/3]"})
        assert(newPurchaseMemo(invalid)==invalid);
    if(argc==4 && std::wstring(argv[1])==L"--alias-probe"){
        const auto left=journalFileObject(argv[2]),right=journalFileObject(argv[3]);
        assert(journalBaseIdentity(argv[2])!=journalBaseIdentity(argv[3]));
        assert(!left.empty() && left==right && journalKey(argv[2],L"Conta")==journalKey(argv[3],L"Conta"));
        std::cout<<"OK: distinct names resolve to one file identity and reservation key.\n";
        return 0;
    }
    checkSpellingAndRecovery();
    checkFileObjectAliases();
    auto b=fixture();
    assert(rowNumber(b,0)==L"25/11/2026 1/3");
    assert(rowNumber(b,1)==L"25/11/2026 2/3");
    assert(rowNumber(b,2)==L"25/11/2026 3/3");
    assert(equal(b.rows[0].date,{2026,12,15})&&equal(b.rows[1].date,{2027,1,15})&&equal(b.rows[2].date,{2027,2,15}));
    assert(b.rows[0].cents==3333&&b.rows[1].cents==3333&&b.rows[2].cents==3334);
    assert(rowMemo(b,1)==L"Nota 123 [P99:e77ac4e235d2:R:2/3]");
    assert(batchSummary(b).find(L"25/11/2026 2/3   15/01/2027   R$ 33,33")!=std::wstring::npos);
    b.numberPrefix=L"";assert(rowNumber(b,0)==L"1/3");
    b.numberPrefix=L"Pedido Á-123";assert(rowNumber(b,2)==L"Pedido Á-123 3/3");
    assert(equal(planFromFirst(300,3,{2027,1,31},true)[2].date,{2027,3,31}));
    assert(equal(planFromFirst(300,3,{2028,1,31},true)[1].date,{2028,2,29}));
    assert(equal(planFromFirst(300,3,{2028,2,29},true)[2].date,{2028,4,29}));
    auto bank=planFromFirst(300,3,{2026,12,15},false);
    assert(equal(bank[0].date,{2026,12,15})&&equal(bank[1].date,{2027,1,14})&&equal(bank[2].date,{2027,2,13}));
    rejects([]{planFromFirst(100,3,{2099,12,15},true);});
    rejects([]{planFromFirst(2,3,{2026,12,15},true);});
    rejects([]{planFromFirst(100,601,{2026,12,15},true);});
    rejects([]{planFromFirst(100,3,{2026,2,30},true);});
    rejects([]{planFromFirst(100000000000LL,3,{2026,12,15},true);});
    for(bool card:{false,true})for(int n=2;n<=600;++n){
        b=fixture();b.rows=planFromFirst(100001,n,{2026,12,15},card);long long sum=0;
        for(size_t i=0;i<b.rows.size();++i){sum+=b.rows[i].cents;assert(rowNumber(b,i)==L"25/11/2026 "+std::to_wstring(i+1)+L"/"+std::to_wstring(n));assert(valid(b.rows[i].date));}
        assert(sum==100001&&equal(b.rows[0].date,{2026,12,15}));
    }
    // Recovery uses the durable prefix and reviewed dates, never the current form
    // or later changes to account settings. Simulate every interruption boundary.
    for(int accepted=0;accepted<=3;++accepted){
        b=fixture();b.confirmed=accepted;b.phase=accepted==3?L"done":L"confirmed";
        auto restored=load(fields(journalText(b,L"C:\\test\\base.mny")));
        assert(restored.confirmed==accepted&&restored.numberPrefix==b.numberPrefix);
        std::vector<int> saved(3,0);for(int i=0;i<accepted;++i)saved[i]=1;
        for(size_t i=restored.confirmed;i<restored.rows.size();++i){++saved[i];assert(rowNumber(restored,i)==rowNumber(b,i));assert(equal(restored.rows[i].date,b.rows[i].date));}
        for(auto times:saved)assert(times==1);
    }
    b=fixture();b.confirmed=1;b.phase=L"attempt";
    auto uncertain=load(fields(journalText(b,L"C:\\test\\base.mny")));
    assert(uncertain.phase==L"attempt"&&uncertain.confirmed==1); // must still ask, never assume acceptance
    // Legacy v1 must retain old schedules and must not invent Number values.
    b.version=1;b.numberPrefix=L"";b.rows={{{2027,2,15},3333},{{2027,3,15},3333},{{2027,4,15},3334}};b.phase=L"confirmed";
    auto legacy=load(fields(journalText(b,L"C:\\test\\base.mny")));
    assert(legacy.version==1&&legacy.confirmed==1&&legacy.numberPrefix.empty());
    assert(equal(legacy.rows[0].date,{2027,2,15})&&equal(legacy.rows[2].date,{2027,4,15}));
    assert(journalText(legacy,L"C:\\test\\base.mny").find(L"version=1")!=std::wstring::npos);
    b=fixture();auto good=fields(journalText(b,L"C:\\test\\base.mny"));
    rejects([&]{load(good,L"C:\\wrong.mny");});
    rejects([&]{load(good,L"C:\\test\\base.mny",L"Outra conta");});
    for(auto change:std::vector<std::pair<std::wstring,std::wstring>>{{L"version",L"5"},{L"id",L"__MISSING__"},{L"id",L"e77ac4e235dz"},{L"confirmed",L"1junk"},{L"confirmed",L"1"},{L"confirmed",L"4"},{L"count",L"601"},{L"phase",L"unknown"},{L"number",L"zzzz"},{L"row0",L"15/12/2026|-1"},{L"row1",L"15/01/2027|3337"},{L"row1",L"16/10/2026|3333"},{L"row2",L"16/01/2027|3334"},{L"row0",L"15/12/2026|999999999999999999999"}}){
        auto bad=good;bad[change.first]=change.second;rejects([&]{load(bad);});
    }
    auto missing=good;missing.erase(L"number");rejects([&]{load(missing);});
    rejects([]{unhex(L"0000");});rejects([]{unhex(L"12");});
    assert(equal(parseDate(L"2/1/2027"),{2027,1,2}));
    for(auto malformed:{L"1/+1/2027",L"01/01/4294969323",L"001/01/2027",L"1/1/2027 ",L"29/2/2027"})
        rejects([&]{parseDate(malformed);});
    auto longReview=fixture();
    longReview.numberPrefix=L"25/11/2026";longReview.rows=planFromFirst(99999999999LL,600,{2026,1,31},true);
    longReview.confirmed=599;longReview.phase=L"attempt";
    auto fullText=batchSummary(longReview);
    assert(fullText.size()>32767 && fullText.find(L"600/600")!=std::wstring::npos);
    auto maxMemo=longReview;
    maxMemo.memo.clear();
    maxMemo.memo.assign(255-rowMemo(maxMemo,599).size()-1,L'X');
    validateBatch(maxMemo);
    assert(rowMemo(maxMemo,599).size()==255);
    maxMemo.memo+=L'X';
    rejects([&]{validateBatch(maxMemo);});
    auto recoveredLong=load(fields(journalText(longReview,L"C:\\test\\base.mny")));
    assert(recoveredLong.confirmed==599 && rowMemo(recoveredLong,599).find(L":600/600]")!=std::wstring::npos);
    // v3 persists the original Number and recovers exactly that value.
    for(int accepted=0;accepted<=3;++accepted){
        b=fixture();b.version=3;b.confirmed=accepted;b.phase=accepted==3?L"done":L"confirmed";
        auto v3=load(fields(journalText(b,L"C:\\test\\base.mny")));
        assert(v3.version==3 && v3.confirmed==accepted && v3.memo==L"Nota 123");
        for(size_t i=0;i<v3.rows.size();++i){
            assert(storedRowNumber(v3,i)==L"25/11/2026");
            assert(rowNumber(v3,i)==L"25/11/2026 "+std::to_wstring(i+1)+L"/3");
            assert(rowMemo(v3,i)==rowMemo(b,i));
        }
        v3.numberPrefix=L"";assert(storedRowNumber(v3,0).empty()&&rowNumber(v3,0)==L"1/3");
    }
    // Exercise the same UTF-16 INI reader as production, with no GUI or Money.
    wchar_t dir[MAX_PATH];assert(GetTempPathW(MAX_PATH,dir));
    auto path=std::wstring(dir)+L"money99-v23-test-"+std::to_wstring(GetCurrentProcessId())+L".ini";
    b=fixture();b.version=2;b.numberPrefix=L"Número Á-123";b.confirmed=1;b.phase=L"confirmed";
    auto serialized=journalText(b,L"C:\\test\\base.mny");
    {std::ofstream file(path,std::ios::binary);assert(file);unsigned short bom=0xfeff;file.write((const char*)&bom,2);file.write((const char*)serialized.data(),(std::streamsize)(serialized.size()*sizeof(wchar_t)));assert(file);}
    auto reader=[&](const wchar_t* name){wchar_t text[4096];GetPrivateProfileStringW(L"Lote",name,L"__MISSING__",text,4096,path.c_str());return std::wstring(text);};
    auto restored=readBatch(reader,L"C:\\test\\base.mny",b.account,L"test");
    assert(restored.numberPrefix==b.numberPrefix&&rowNumber(restored,1)==L"Número Á-123 2/3"&&restored.memo==L"Nota 123"&&restored.confirmed==1);
    assert(DeleteFileW(path.c_str()));
    for(int arg=1;arg<argc;++arg){
        auto saved=[&](const wchar_t* name){wchar_t text[4096];GetPrivateProfileStringW(L"Lote",name,L"__MISSING__",text,4096,argv[arg]);return std::wstring(text);};
        auto old=readBatch(saved,unhex(saved(L"base")),unhex(saved(L"account")),L"compatibility-check");
        assert(old.version>=1&&old.version<=4);
        std::cout<<"Read-only journal compatibility: version="<<old.version<<", confirmed="<<old.confirmed<<", count="<<old.rows.size()<<"\n";
    }
    std::cout<<"OK: agreed Number/date example; 1198 card/bank plans; month ends/leap years; exact cents; review; v2 UTF-16 journal roundtrip; recovery boundaries; uncertain phase; v1 compatibility; corrupt journals rejected. No UI, focus, input, or Money process used.\n";
}
