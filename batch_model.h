#pragma once
#include "installment_math.h"
#include "schedule.h"
#include "journal_identity.h"
#include <functional>
#include <stdexcept>

namespace installments {
struct Batch {
    int version=4;
    std::wstring id,account,payee,category,memo,key,numberPrefix,fileIdentity;
    std::vector<Row> rows;
    int confirmed=0;
    std::wstring phase=L"prepared";
};
inline void cleanText(const std::wstring& value,size_t limit){
    if(value.size()>limit || value.find_first_of(L"\r\n\t")!=std::wstring::npos || value.find(L'\0')!=std::wstring::npos)
        throw std::runtime_error("Texto muito longo ou com quebra de linha.");
}
inline std::wstring rowNumber(const Batch& b,size_t i){
    if(i>=b.rows.size())throw std::runtime_error("Parcela fora do lote.");
    return b.numberPrefix+(b.numberPrefix.empty()?L"":L" ")+std::to_wstring(i+1)+L"/"+std::to_wstring(b.rows.size());
}
inline std::wstring rowMemo(const Batch& b,size_t i){
    if(i>=b.rows.size())throw std::runtime_error("Parcela fora do lote.");
    return b.memo+(b.memo.empty()?L"":L" ")+L"[P99:"+b.id+(b.version>=4?L":R:":L":")+std::to_wstring(i+1)+L"/"+std::to_wstring(b.rows.size())+L"]";
}
inline std::wstring storedRowNumber(const Batch& b,size_t i){
    if(i>=b.rows.size())throw std::runtime_error("Parcela fora do lote.");
    return b.version>=3?b.numberPrefix:rowNumber(b,i);
}
inline std::wstring hex(const std::wstring& value){
    std::wstring out;
    for(unsigned short c:value){wchar_t text[5];swprintf_s(text,L"%04x",c);out+=text;}
    return out;
}
inline std::wstring unhex(const std::wstring& value){
    if(value.size()%4)throw std::runtime_error("Registro de recuperação inválido.");
    std::wstring out;
    for(size_t i=0;i<value.size();i+=4){unsigned int n=0;for(size_t j=0;j<4;++j){
        wchar_t c=value[i+j];int digit=c>=L'0'&&c<=L'9'?c-L'0':c>=L'a'&&c<=L'f'?c-L'a'+10:c>=L'A'&&c<=L'F'?c-L'A'+10:-1;
        if(digit<0)throw std::runtime_error("Registro de recuperação inválido.");n=n*16+digit;
    }if(n==0)throw std::runtime_error("Registro de recuperação inválido.");out+=(wchar_t)n;}
    return out;
}
inline long long integer(const std::wstring& value,long long limit){
    if(value.empty())throw std::runtime_error("Valor ausente no registro de lote.");
    long long n=0;for(wchar_t c:value){if(c<L'0'||c>L'9'||n>(limit-(c-L'0'))/10)throw std::runtime_error("Valor inválido no registro de lote.");n=n*10+c-L'0';if(n>limit)throw std::runtime_error("Valor inválido no registro de lote.");}return n;
}
inline void validateBatch(const Batch& b){
    if((b.version<1||b.version>4)||b.rows.size()<2||b.rows.size()>600||b.confirmed<0||b.confirmed>(int)b.rows.size()||b.id.empty()||b.account.empty()||b.payee.empty()||b.category.empty())throw std::runtime_error("Dados do lote inconsistentes.");
    if(b.phase!=L"prepared"&&b.phase!=L"attempt"&&b.phase!=L"confirmed"&&b.phase!=L"done")throw std::runtime_error("Fase do lote inválida.");
    if((b.phase==L"done"&&b.confirmed!=(int)b.rows.size())||(b.phase==L"attempt"&&b.confirmed==(int)b.rows.size())||(b.phase==L"prepared"&&b.confirmed!=0))throw std::runtime_error("Andamento do lote inconsistente.");
    if(b.id.size()!=12 || b.id.find_first_not_of(L"0123456789abcdefABCDEF")!=std::wstring::npos)throw std::runtime_error("Identificador de lote inválido.");
    if(!b.fileIdentity.empty() && (b.fileIdentity.size()!=48 || b.fileIdentity.find_first_not_of(L"0123456789ABCDEF")!=std::wstring::npos))
        throw std::runtime_error("Identificador do arquivo inválido.");
    cleanText(b.account,1000);cleanText(b.payee,100);cleanText(b.category,200);cleanText(b.memo,255);cleanText(b.numberPrefix,100);
    if(rowMemo(b,b.rows.size()-1).size()>255)throw std::runtime_error("O Memo e a identificação da parcela ultrapassam os 255 caracteres do Money. Abrevie o Memo antes de gravar.");
    for(auto row:b.rows)if(!valid(row.date)||row.cents<=0||row.cents>99999999999LL)throw std::runtime_error("Parcela inválida no lote.");
    if(b.version>=2){
        long long total=0;
        bool bank=true,card=true;
        const Date first=b.rows.front().date;
        for(size_t i=0;i<b.rows.size();++i){
            total+=b.rows[i].cents;
            if(i){
                bank=bank && equal(b.rows[i].date,plusDays(b.rows[i-1].date,30));
                card=card && equal(b.rows[i].date,month(first,(int)i,first.d));
            }
        }
        if(total>99999999999LL || (!card && !bank))throw std::runtime_error("Total ou datas inconsistentes no registro de lote.");
        const auto count=static_cast<long long>(b.rows.size());
        for(size_t i=0;i<b.rows.size();++i){
            if(b.rows[i].cents!=total/count+(i+1==b.rows.size()?total%count:0))throw std::runtime_error("Distribuição de valores inconsistente no registro de lote.");
        }
    }
}
inline std::wstring journalText(const Batch& b,const std::wstring& base){
    validateBatch(b);
    std::wstring value=L"[Lote]\r\nversion="+std::to_wstring(b.version)+L"\r\nid="+b.id+L"\r\nbase="+hex(base)+L"\r\naccount="+hex(b.account)+L"\r\npayee="+hex(b.payee)+L"\r\ncategory="+hex(b.category)+L"\r\nmemo="+hex(b.memo)+L"\r\n";
    if(b.version>=2)value+=L"number="+hex(b.numberPrefix)+L"\r\n";
    if(b.version>=4 && !b.fileIdentity.empty())value+=L"fileIdentity="+b.fileIdentity+L"\r\n";
    value+=L"confirmed="+std::to_wstring(b.confirmed)+L"\r\nphase="+b.phase+L"\r\ncount="+std::to_wstring(b.rows.size())+L"\r\n";
    for(size_t i=0;i<b.rows.size();++i)value+=L"row"+std::to_wstring(i)+L"="+dateText(b.rows[i].date)+L"|"+std::to_wstring(b.rows[i].cents)+L"\r\n";
    return value;
}
inline Batch readBatch(const std::function<std::wstring(const wchar_t*)>& read,const std::wstring& base,const std::wstring& account,const std::wstring& key){
    Batch b;b.key=key;auto version=read(L"version");
    if(version.size()!=1 || version[0]<L'1' || version[0]>L'4')throw std::runtime_error("Registro de lote inválido.");
    b.version=version[0]-L'0';
    if(b.version>=4){b.fileIdentity=read(L"fileIdentity");if(b.fileIdentity==L"__MISSING__")b.fileIdentity.clear();}
    if(journalFileMatch(unhex(read(L"base")),base,b.fileIdentity,journalFileObject(base))!=JournalFileMatch::same)throw std::runtime_error("O lote pertence a outra base Money ou o arquivo original foi substituído.");
    b.id=read(L"id");b.account=unhex(read(L"account"));b.payee=unhex(read(L"payee"));b.category=unhex(read(L"category"));b.memo=unhex(read(L"memo"));
    if(b.version>=2){auto encoded=read(L"number");if(encoded==L"__MISSING__")throw std::runtime_error("Número ausente no registro de lote.");b.numberPrefix=unhex(encoded);}
    b.confirmed=(int)integer(read(L"confirmed"),600);b.phase=read(L"phase");int count=(int)integer(read(L"count"),600);
    if(count<2||b.account!=account)throw std::runtime_error("Dados do lote inconsistentes.");
    for(int i=0;i<count;++i){auto value=read((L"row"+std::to_wstring(i)).c_str());auto split=value.find(L'|');if(split==std::wstring::npos)throw std::runtime_error("Parcela inválida no lote.");b.rows.push_back({parseDate(value.substr(0,split)),integer(value.substr(split+1),99999999999LL)});}
    validateBatch(b);return b;
}
inline std::wstring batchSummary(const Batch& b){
    long long total=0;for(auto row:b.rows)total+=row.cents;
    std::wstring value=L"Conta: "+b.account+L"\r\nFavorecido: "+b.payee+L"\r\nCategoria: "+b.category+L"\r\nTotal: "+currency(total)+L"\r\n";
    if(b.version>=2)value+=L"Número: "+(b.numberPrefix.empty()?L"somente a identificação da parcela":b.numberPrefix)+L"\r\nA data informada é o vencimento da primeira parcela.\r\n";
    value+=L"\r\n";
    for(size_t i=0;i<b.rows.size();++i)value+=(b.version>=2?rowNumber(b,i):std::to_wstring(i+1)+L"/"+std::to_wstring(b.rows.size()))+L"   "+dateText(b.rows[i].date)+L"   "+currency(b.rows[i].cents)+(i<(size_t)b.confirmed?L"   já aceita pelo Money":L"")+L"\r\n";
    return value;
}
}
