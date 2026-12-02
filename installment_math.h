#pragma once
#include <string>
#include <cwctype>

namespace installments {
inline bool count(const std::wstring& value,int& result) {
    if(value.empty() || value.size()>3)return false;
    result=0;
    for(wchar_t c:value){if(c<L'0' || c>L'9')return false;result=result*10+c-L'0';}
    return result>=1 && result<=600;
}
inline bool money(const std::wstring& input,long long& cents) {
    size_t first=0,last=input.size();
    while(first<last && iswspace(input[first]))++first;
    while(last>first && iswspace(input[last-1]))--last;
    if(input.compare(first,2,L"R$")==0){
        first+=2;
        while(first<last && iswspace(input[first]))++first;
    }
    if(first>=last)return false;
    std::wstring value=input.substr(first,last-first);
    size_t comma=value.find(L',');
    if(comma!=std::wstring::npos && value.find(L',',comma+1)!=std::wstring::npos)return false;
    std::wstring integer=value.substr(0,comma);
    std::wstring decimal=comma==std::wstring::npos?L"":value.substr(comma+1);
    if(integer.empty() || decimal.size()>2 || (comma!=std::wstring::npos && decimal.empty()))return false;
    if(integer.find(L'.')!=std::wstring::npos){
        size_t start=0,group=0;
        while(start<integer.size()){
            size_t end=integer.find(L'.',start);if(end==std::wstring::npos)end=integer.size();
            size_t length=end-start;
            if(length==0 || (group==0 ? length>3 : length!=3))return false;
            ++group;start=end+1;
        }
        if(integer.back()==L'.')return false;
    }
    long long whole=0;
    for(wchar_t c:integer){
        if(c==L'.')continue;
        if(c<L'0' || c>L'9')return false;
        whole=whole*10+c-L'0';if(whole>999999999)return false;
    }
    int fraction=0;
    for(wchar_t c:decimal){if(c<L'0' || c>L'9')return false;fraction=fraction*10+c-L'0';}
    if(decimal.size()==1)fraction*=10;
    cents=whole*100+fraction;return cents>0;
}
inline std::wstring currency(long long cents){
    std::wstring result=L"R$ "+std::to_wstring(cents/100)+L",";
    if(cents%100<10)result+=L"0";
    return result+std::to_wstring(cents%100);
}
inline std::wstring preview(const std::wstring& amount,const std::wstring& number){
    int n=0;long long total=0;
    if(!count(number,n))return L"Use de 1 a 600 parcelas";
    if(n==1)return L"";
    if(!money(amount,total))return L"Informe o montante";
    if(total<n)return L"Mínimo de um centavo por parcela";
    long long base=total/n,remainder=total%n;
    if(!remainder)return std::to_wstring(n)+L" × "+currency(base);
    return std::to_wstring(n-1)+L" × "+currency(base)+L"; última "+currency(base+remainder);
}
}
