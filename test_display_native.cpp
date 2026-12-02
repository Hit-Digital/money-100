#define UNICODE
#define _UNICODE
#include "register_display.h"
#include "register_layout.h"
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"comctl32.lib")
#include <iostream>
#include <stdexcept>
static const char* memoText="Nota original [P99:e77ac4e235d2:2/3]";
static bool failMemo=false;
static unsigned destroyed=0;
static void require(bool value){if(!value)throw std::runtime_error("native display contract failed");}
static void* __fastcall FakeMemo(void*,void*,void* output){
    *(BSTR*)output=SysAllocStringByteLen(memoText,(UINT)strlen(memoText));
    if(failMemo)RaiseException(0xe1234567,0,0,nullptr);
    return output;
}
static const char* __fastcall FakeCharacters(void* object,void*){return *(const char**)object?*(const char**)object:"";}
static void __fastcall FakeDestroy(void* object,void*){SysFreeString(*(BSTR*)object);*(BSTR*)object=nullptr;++destroyed;}
static void testNarrowWindow(){
    using namespace register_layout;
    auto previous=GetThreadDesktop(GetCurrentThreadId());
    auto name=L"MoneyParcelasLayout-"+std::to_wstring(GetCurrentProcessId());
    auto desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
    require(desktop && SetThreadDesktop(desktop));
    auto instance=GetModuleHandleW(nullptr);
    for(auto cls:{L"ClassAccount",L"ClassReg"}){
        WNDCLASSW wc={};wc.hInstance=instance;wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=cls;
        require(RegisterClassW(&wc)!=0);
    }
    HWND page=CreateWindowExW(0,L"STATIC",L"",WS_POPUP|WS_VISIBLE,0,0,852,560,nullptr,nullptr,instance,nullptr);
    HWND account=CreateWindowExW(0,L"ClassAccount",L"",WS_CHILD|WS_VISIBLE,184,100,650,240,page,nullptr,instance,nullptr);
    HWND rows=CreateWindowExW(0,L"ClassReg",L"",WS_CHILD|WS_VISIBLE,0,16,650,192,account,nullptr,instance,nullptr);
    HWND form=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE,184,350,650,150,page,nullptr,instance,nullptr);
    require(page && rows && form);
    const auto formBefore=bounds(form,page),before=bounds(account,page);
    update(page);
    require(view.clipped && view.width==measureWidth(rows) && view.width>650);
    require(view.offset==0 && view.placed.left==before.left && view.placed.bottom<before.bottom);
    for(int n=0;n<3;++n)update(page);
    SendMessageW(page,WM_HSCROLL,MAKEWPARAM(SB_RIGHT,0),(LPARAM)view.bar);
    require(view.placed.right==before.right && view.offset==view.width-650);
    RECT clip={}; HRGN region=CreateRectRgn(0,0,0,0);
    require(GetWindowRgn(account,region)==SIMPLEREGION && GetRgnBox(region,&clip)==SIMPLEREGION &&
        clip.left==view.offset && clip.right==view.width);
    DeleteObject(region);
    SendMessageW(page,WM_HSCROLL,MAKEWPARAM(SB_LEFT,0),(LPARAM)view.bar);
    require(view.offset==0 && view.placed.left==before.left);
    RECT formAfter=bounds(form,page);
    require(EqualRect(&formBefore,&formAfter));
    MoveWindow(account,184,100,view.width+100,240,TRUE);
    update(page);
    require(!view.clipped && !IsWindowVisible(view.bar));
    MoveWindow(account,184,100,650,240,TRUE);
    update(page);require(view.clipped);
    detach();
    auto restored=bounds(account,page);
    require(EqualRect(&before,&restored));
    update(page);
    // The host occasionally rebuilds or hides its child controls while the
    // account and page themselves survive a change of register.
    ShowWindow(view.bar,SW_HIDE);
    update(page);
    require(view.account==account && IsWindowVisible(view.bar));
    DestroyWindow(view.bar);
    update(page);
    require(view.account==account && owns(view.bar) && view.clipped);
    DestroyWindow(rows);
    rows=CreateWindowExW(0,L"ClassReg",L"",WS_CHILD|WS_VISIBLE,0,16,650,192,account,nullptr,instance,nullptr);
    update(page);
    require(view.account==account && view.rows==rows && view.clipped);
    // Leave the previous register marked visible and first in Z order while
    // Money moves it far outside the page and opens the other account.
    MoveWindow(account,-32000,100,650,240,TRUE);
    HWND next=CreateWindowExW(0,L"ClassAccount",L"",WS_CHILD|WS_VISIBLE,184,100,650,240,page,nullptr,instance,nullptr);
    HWND nextRows=CreateWindowExW(0,L"ClassReg",L"",WS_CHILD|WS_VISIBLE,0,16,650,192,next,nullptr,instance,nullptr);
    require(nextRows && SetWindowRgn(next,CreateRectRgn(0,0,650,240),TRUE));
    SetWindowPos(account,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    update(page);
    require(view.account==next && view.rows==nextRows && view.clipped && IsWindowVisible(view.bar));
    MoveWindow(next,184,100,view.width,220,TRUE);
    update(page);
    require(view.clipped && view.viewport.right-view.viewport.left==650);
    ShowWindow(next,SW_HIDE);
    MoveWindow(account,184,100,650,240,TRUE);
    update(page);
    require(view.account==account && view.clipped && IsWindowVisible(view.bar));
    detach();
    // Observed Money 99 navigation: the same ClassAccount and ClassReg
    // survive the destruction of their old page. A 488x805 region must not
    // remain on the register when Money restores it to 488x822 on the next.
    HWND oldPage=CreateWindowExW(0,L"STATIC",L"",WS_VISIBLE|WS_CHILD,0,0,852,540,page,nullptr,instance,nullptr);
    require(oldPage && SetParent(account,oldPage));
    MoveWindow(account,144,20,488,822,TRUE);
    update(page);
    require(view.account==account && view.clipped);
    RECT parkedRegion={};
    require(GetWindowRgnBox(account,&parkedRegion)==SIMPLEREGION && parkedRegion.right==488 &&
        parkedRegion.bottom==822-GetSystemMetrics(SM_CYHSCROLL));
    ShowWindow(account,SW_HIDE);
    require(SetParent(account,page)==oldPage && DestroyWindow(oldPage));
    require(!view.page && GetWindowRgnBox(account,&parkedRegion)==ERROR);
    update(page);require(!view.account);
    HWND newPage=CreateWindowExW(0,L"STATIC",L"",WS_VISIBLE|WS_CHILD,0,0,852,540,page,nullptr,instance,nullptr);
    require(newPage && SetParent(account,newPage));
    MoveWindow(account,144,20,488,822,TRUE);ShowWindow(account,SW_SHOWNA);
    update(page);
    require(view.account==account && view.page==newPage && view.clipped && IsWindowVisible(view.bar));
    DestroyWindow(page);
    require(!view.account && !view.page && !view.bar);
    require(SetThreadDesktop(previous) && CloseDesktop(desktop));
}
int main(){
    using namespace register_display;
    const size_t grid[]={123,0x190114,0x19a291,0x199c43,0x1996d4,456};
    require(matchesRegisterPath(grid,6));
    require(!matchesRegisterPath(grid,4));
    require(!matchesRegisterPath(grid+2,4));
    const size_t wrong[]={0x190114,0x199c43,0x19a291,0x1996d4};
    require(!matchesRegisterPath(wrong,4));
    memoGetter=(Getter)FakeMemo;characters=(Characters)FakeCharacters;destroy=(Destroy)FakeDestroy;
    char memo[512]={};require(copyMemo(nullptr,memo,sizeof(memo)) && std::string(memo)==memoText && destroyed==1);
    failMemo=true;require(!copyMemo(nullptr,memo,sizeof(memo)) && destroyed==2);failMemo=false;
    char tooSmall[4]={};require(!copyMemo(nullptr,tooSmall,sizeof(tooSmall)) && destroyed==3);
    struct Result {DWORD before;BSTR value;DWORD after;} result={0x12345678,SysAllocStringByteLen("25/11/2026",10),0x87654321};
    ready=false;
    inspect(nullptr,&result.value,123);
    require(std::string((char*)result.value)=="25/11/2026" && destroyed==3);
    ready=true;inspect(nullptr,&result.value,renderReadSite);
    require(std::string((char*)result.value)=="25/11/2026" && destroyed==3); // A getter call alone is never sufficient.
    require(!composeResult(nullptr,memoText));
    require(composeResult(&result.value,memoText));
    require(std::string((char*)result.value)=="25/11/2026 2/3" && SysStringByteLen(result.value)==14);
    require(!composeResult(&result.value,memoText)); // Does not append again.
    require(result.before==0x12345678 && result.after==0x87654321);
    require(std::string(memoText)=="Nota original [P99:e77ac4e235d2:2/3]");
    SysFreeString(result.value);
    testNarrowWindow();
    std::cout<<"OK: native Number composition, Memo cleanup, narrow register, horizontal scrolling, resizing and account navigation.\n";
}
