#include "display_number.h"
#include <iostream>
#include <stdexcept>
static void require(bool value){if(!value)throw std::runtime_error("display assertion failed");}
int main(){
    using namespace installments;
    const std::string memo="Observacao original [P99:e77ac4e235d2:1/3]";
    require(displayNumber("25/11/2026",memo)=="25/11/2026 1/3");
    require(displayNumber("",memo)=="1/3");
    require(displayNumber("25/11/26 1/3",memo)=="25/11/26 1/3");
    require(displayNumber("1/3",memo)=="1/3");
    const auto explicitReference="Nota [P99:e77ac4e235d2:R:1/3]";
    require(displayNumber("OS 1/3",explicitReference)=="OS 1/3 1/3");
    require(displayNumber("1/3",explicitReference)=="1/3 1/3");
    require(displayNumber("",explicitReference)=="1/3");
    require(displayNumber("25/11/2026",explicitReference)=="25/11/2026 1/3");
    require(displayNumber("8/12/2026",explicitReference)=="08/12/2026 1/3");
    require(displayNumber("1/1/2027",explicitReference)=="01/01/2027 1/3");
    require(displayNumber("29/2/2028",explicitReference)=="29/02/2028 1/3");
    require(displayNumber("29/2/2027",explicitReference)=="29/2/2027 1/3");
    require(displayNumber("8/12/2026","Memo normal")=="8/12/2026");
    require(displayNumber("000123",explicitReference)=="000123 1/3");
    require(sameReference(L"08/12/2026",L"8/12/2026"));
    require(!sameReference(L"08/12/2026",L"9/12/2026"));
    require(!sameReference(L"000123",L"123"));
    require(displayNumber("25/11/2026","Memo normal")=="25/11/2026");
    require(displayNumber("25/11/2026",memo+"  ")=="25/11/2026 1/3");
    for(const auto& invalid:{"[P99:e77ac4e235d2:0/3]","[P99:e77ac4e235d2:4/3]","[P99:e77ac4e235d2:1/601]","[P99:e77ac4e235d2:1/1]","[P99:e77ac4e235d2:01/3]","[P99:e77ac4e235d2:1/3] outro","[P99:invalid:1/3]","[P99:e77ac4e235d2:1/3] [P99:e77ac4e235d2:2/3]"})
        require(displayNumber("25/11/2026",invalid)=="25/11/2026");
    for(int n=2;n<=600;++n)for(int i=1;i<=n;++i){
        auto suffix=std::to_string(i)+"/"+std::to_string(n);
        auto marker="[P99:e77ac4e235d2:"+suffix+"]";
        require(displayNumber("25/11/2026",marker)=="25/11/2026 "+suffix);
        require(displayNumber("25/11/2026","[P99:e77ac4e235d2:R:"+suffix+"]")=="25/11/2026 "+suffix);
    }
    std::cout<<"OK: display composition, empty Number, legacy suffix, user Memo, invalid/ambiguous markers and all installment indexes 2..600. No Money/UI used.\n";
}
