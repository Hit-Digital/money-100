#pragma once
#include "display_number.h"

namespace installments {
// Money's payee autocomplete copies the previous transaction's Memo, including
// our suffix. Only use this for a verified NEW purchase after pending journals
// have been ruled out. Never rewrite a stored transaction or a recovery batch.
inline std::wstring newPurchaseMemo(const std::wstring& memo){
    const auto start=memo.rfind(L"[P99:");
    if(start==std::wstring::npos || memo.find(L"[P99:")!=start)return memo;
    std::string marker;
    for(wchar_t c:memo.substr(start)){
        if(c>127)return memo;
        marker.push_back(static_cast<char>(c));
    }
    if(installmentTag(marker).suffix.empty())return memo;
    return memo.substr(0,start && memo[start-1]==L' '?start-1:start);
}
}
