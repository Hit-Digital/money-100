#pragma once
#include "schedule.h"

namespace installments {
template<class Char>
inline std::basic_string<Char> referenceDate(const std::basic_string<Char>& value){
    if(value.size()<8 || value.size()>10)return value;
    std::wstring text;
    for(const auto ch:value){
        if((ch<'0' || ch>'9') && ch!='/')return value;
        text.push_back(static_cast<wchar_t>(ch));
    }
    try {
        const auto formatted=dateText(parseDate(text));
        std::basic_string<Char> result;
        for(const auto ch:formatted)result.push_back(static_cast<Char>(ch));
        return result;
    }catch(const std::exception&){return value;}
}
inline bool sameReference(const std::wstring& expected,const std::wstring& actual){
    return expected==actual || referenceDate(expected)==referenceDate(actual);
}
}
