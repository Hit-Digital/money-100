#pragma once
#include <string>
#include "reference_number.h"

namespace installments {
struct InstallmentTag {std::string suffix;bool referenceOnly=false;};
inline InstallmentTag installmentTag(const std::string& memo){
    InstallmentTag tag;
    auto start=memo.rfind("[P99:");
    if(start==std::string::npos || memo.find("[P99:")!=start)return tag;
    auto end=memo.find(']',start);if(end==std::string::npos)return tag;
    for(size_t i=end+1;i<memo.size();++i)if(memo[i]!=' ')return tag;
    auto colon=memo.find(':',start+5);
    if(colon!=start+17)return tag; // 12 hexadecimal characters in the batch ID.
    for(size_t i=start+5;i<colon;++i)if(!((memo[i]>='0'&&memo[i]<='9')||(memo[i]>='a'&&memo[i]<='f')||(memo[i]>='A'&&memo[i]<='F')))return tag;
    size_t indexStart=colon+1;
    const bool referenceOnly=memo.compare(indexStart,2,"R:")==0;
    if(referenceOnly)indexStart+=2;
    auto slash=memo.find('/',indexStart);if(slash==std::string::npos || slash>=end)return tag;
    auto parse=[&](size_t from,size_t to){
        if(from==to || to-from>3 || memo[from]=='0')return 0;
        int n=0;for(size_t i=from;i<to;++i){if(memo[i]<'0'||memo[i]>'9')return 0;n=n*10+memo[i]-'0';}return n;
    };
    int index=parse(indexStart,slash),count=parse(slash+1,end);
    if(index<1 || count<2 || count>600 || index>count)return tag;
    tag.referenceOnly=referenceOnly;tag.suffix=std::to_string(index)+"/"+std::to_string(count);return tag;
}
inline std::string displayNumber(const std::string& stored,const std::string& memo){
    auto tag=installmentTag(memo);if(tag.suffix.empty())return stored;
    // Old versions already wrote the suffix into Number. Never append twice.
    if(!tag.referenceOnly && (stored==tag.suffix || (stored.size()>tag.suffix.size() && stored.compare(stored.size()-tag.suffix.size(),tag.suffix.size(),tag.suffix)==0 && stored[stored.size()-tag.suffix.size()-1]==' ')))return stored;
    const auto reference=tag.referenceOnly?referenceDate(stored):stored;
    return reference+(reference.empty()?"":" ")+tag.suffix;
}
}
