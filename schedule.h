#pragma once
#include <string>
#include <vector>
#include <stdexcept>
namespace installments {
struct Date{int y,m,d;};
inline int days(int y,int m){static int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};return lengths[m-1]+(m==2 && y%4==0 && (y%100!=0 || y%400==0));}
inline bool valid(Date d){return d.y>=2000 && d.y<=2099 && d.m>=1 && d.m<=12 && d.d>=1 && d.d<=days(d.y,d.m);}
inline Date month(Date a,int offset,int anchor=0){int value=a.y*12+a.m-1+offset;Date r{value/12,value%12+1,anchor?anchor:a.d};if(r.d>days(r.y,r.m))r.d=days(r.y,r.m);return r;}
inline Date plusDays(Date a,int n){while(n-->0){if(++a.d>days(a.y,a.m)){a.d=1;if(++a.m>12){a.m=1;++a.y;}}}return a;}
inline bool equal(Date a,Date b){return a.y==b.y && a.m==b.m && a.d==b.d;}
inline std::wstring dateText(Date d){wchar_t text[16];swprintf_s(text,L"%02d/%02d/%04d",d.d,d.m,d.y);return text;}
inline Date parseDate(const std::wstring& text){
    const char* error="Data inválida. Use DD/MM/AAAA entre 2000 e 2099.";
    size_t pos=0;
    auto part=[&](size_t minDigits,size_t maxDigits){
        auto start=pos;
        int value=0;
        while(pos<text.size() && pos-start<maxDigits && text[pos]>=L'0' && text[pos]<=L'9'){
            value=value*10+text[pos++]-L'0';
        }
        if(pos-start<minDigits)throw std::runtime_error(error);
        return value;
    };
    Date date{};
    date.d=part(1,2);
    if(pos==text.size() || text[pos++]!=L'/')throw std::runtime_error(error);
    date.m=part(1,2);
    if(pos==text.size() || text[pos++]!=L'/')throw std::runtime_error(error);
    date.y=part(4,4);
    if(pos!=text.size() || !valid(date))throw std::runtime_error(error);
    return date;
}
struct Row{Date date;long long cents;};
// User supplies the first posting date independently of the purchase reference.
// Card installments advance by calendar month; bank debits retain D+30 spacing.
inline std::vector<Row> planFromFirst(long long total,int count,Date first,bool card){
    if(total<count || total>99999999999LL || count<1 || count>600 || !valid(first))throw std::runtime_error("Valores de parcelamento inválidos.");
    std::vector<Row> result;
    result.reserve(count);
    Date date=first;
    for(int i=0;i<count;++i){
        if(!valid(date))throw std::runtime_error("Data de parcela fora do período permitido.");
        result.push_back({date,total/count+(i==count-1?total%count:0)});
        date=card?month(date,1,first.d):plusDays(date,30);
    }
    return result;
}
}
