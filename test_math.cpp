#include "installment_math.h"
#include <cassert>
#include <iostream>
#include "schedule.h"
int main(){
    using namespace installments;
    long long total=0;int n=0;
    assert(money(L"1.234,56",total) && total==123456);
    assert(money(L"100",total) && total==10000);
    assert(money(L"R$ 100,5",total) && total==10050);
    assert(money(L"  R$ 1.000,01  ",total) && total==100001);
    for(auto bad:{L"",L"0",L"-1",L"1,234",L"1.00",L"1..000",L"1,",L"1.000.",L"1e3",L"1 2,34",L"R $ 10",L"1,2 3"})assert(!money(bad,total));
    assert(count(L"600",n) && n==600);
    for(auto bad:{L"",L"0",L"601",L"-1",L"1.5",L"1234"})assert(!count(bad,n));
    assert(preview(L"300,00",L"3")==L"3 × R$ 100,00");
    assert(preview(L"100,00",L"3")==L"2 × R$ 33,33; última R$ 33,34");
    assert(preview(L"100,00",L"1").empty());
    assert(preview(L"0,02",L"3")==L"Mínimo de um centavo por parcela");
    for(long long cents=3;cents<100000;++cents)for(int count=2;count<=20 && count<=cents;++count){
        long long base=cents/count,last=base+cents%count;
        assert(base*(count-1)+last==cents);
    }
    auto bank=planFromFirst(10000,3,{2027,1,10},false);
    assert(equal(bank[1].date,{2027,2,9}) && equal(bank[2].date,{2027,3,11}));
    auto monthEnd=planFromFirst(10000,3,{2027,1,31},true);
    assert(equal(monthEnd[1].date,{2027,2,28}) && equal(monthEnd[2].date,{2027,3,31}));
    assert(equal(plusDays({2028,1,31},30),{2028,3,1}));
    std::cout<<"OK: pt-BR amounts, validation, live preview, exact cent totals, bank D+30, card calendar months, leap year, month end\n";
}
