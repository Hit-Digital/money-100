#define UNICODE
#define _UNICODE
#include "account_view.h"
#include <iostream>
#include <stdexcept>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"advapi32.lib")
static void requireAt(bool value,const char* expression,int line){
    if(!value)throw std::runtime_error(std::string("account view contract failed at ")+std::to_string(line)+": "+expression);
}
#define require(value) requireAt((value),#value,__LINE__)
static HWND grid=nullptr;
static int current=15,top=8,sort=2,filter=7,views=0,moves=0,retained=0;
static bool editing=false;
static HWND __fastcall window(void*,void*){return grid;}
static int __fastcall getSort(void*,void*){return sort;}
static int __fastcall getFilter(void*,void*){return filter;}
static int __fastcall isEditing(void*,void*){return editing?1:0;}
static void __fastcall move(void*,void*,int row){current=row;++moves;}
static void __fastcall construct(void* account,void*){*(int*)account=42;++retained;}
static void __fastcall destroy(void*,void*){--retained;}
static void __fastcall getAccount(void*,void*,void* account){require(*(int*)account==42);}
static void __fastcall setView(void*,void*,void* account,int order,int f,void* view,int flags){
    require(*(int*)account==42 && f==filter && !view && !flags);sort=order;++views;
}
static LRESULT CALLBACK gridProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_VSCROLL && LOWORD(wp)==SB_TOP)top=0;
    return DefWindowProcW(w,msg,wp,lp);
}
static LRESULT CALLBACK dividerProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_WINDOWPOSCHANGING){
        if(GetWindowLongPtrW(w,GWLP_USERDATA))((WINDOWPOS*)lp)->cy=1;
        SetWindowLongPtrW(w,GWLP_USERDATA,1);
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static HWND child(HWND parent,int id,int x,int y,int width,int height,const wchar_t* cls=L"STATIC"){
    auto w=CreateWindowExW(0,cls,L"",WS_CHILD|WS_VISIBLE,x,y,width,height,parent,
        (HMENU)(UINT_PTR)id,GetModuleHandleW(nullptr),nullptr);require(w!=nullptr);return w;
}
static account_view::Amount expectedAmount={{0xabcdef01,0x12345678,0xdeadbeef,0x10203040}};
static void __cdecl setAmount(HWND target,account_view::Amount amount,UINT flags){
    require(memcmp(&amount,&expectedAmount,sizeof(amount))==0 && flags==0x8400);
    auto r=account_view::bounds(target,GetParent(target));
    HDC dc=GetDC(target);auto old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));SIZE text={};
    constexpr wchar_t reference[]=L"-999.999.999.999,99";
    require(GetTextExtentPoint32W(dc,reference,ARRAYSIZE(reference)-1,&text)!=FALSE);
    SelectObject(dc,old);ReleaseDC(target,dc);
    require(r.left>=89 && r.right-r.left>=text.cx);
}
static void test(){
    using namespace account_view;
    require(!install()); // No Money module: no patches in an unrelated process.
    auto instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc={};wc.lpfnWndProc=gridProc;wc.hInstance=instance;wc.lpszClassName=L"ClassReg";wc.cbWndExtra=sizeof(void*);
    require(RegisterClassW(&wc)!=0);
    wc.lpfnWndProc=DefWindowProcW;wc.lpszClassName=L"ClassMoneyStatic";wc.cbWndExtra=0;require(RegisterClassW(&wc)!=0);
    wc.lpszClassName=L"ClassAccount";require(RegisterClassW(&wc)!=0);
    wc.lpszClassName=L"ClassBarnPenLine";wc.lpfnWndProc=dividerProc;require(RegisterClassW(&wc)!=0);
    HWND page=CreateWindowExW(0,L"STATIC",L"",WS_POPUP|WS_VISIBLE,0,0,800,500,nullptr,nullptr,instance,nullptr);
    HWND account=child(page,0,144,20,650,300,L"ClassAccount");
    grid=child(account,0,0,16,650,270,L"ClassReg");
    SetWindowLongPtrW(grid,0,1234);
    host=instance;regWindow=(Window)window;sortOrder=(GetInt)getSort;filterOrder=(GetInt)getFilter;
    account_view::editing=(Editing)isEditing;moveFirst=(Move)move;originalView=(SetView)setView;
    constructAccount=(AccountOp)construct;destroyAccount=(AccountOp)destroy;account_view::getAccount=(GetAccount)::getAccount;
    update(account,L"Conta A");
    require(current==0 && top==0 && sort==1 && filter==7 && views==1 && moves==1 && retained==0);
    current=9;top=6;sort=2;
    update(account,L"Conta A");require(current==9 && top==6 && sort==2 && views==1 && moves==1);
    update(account,L"Conta B");require(current==0 && top==0 && sort==1 && views==2 && moves==2);
    ::editing=true;current=3;sort=2;
    update(account,L"Conta C");require(current==3 && sort==2 && views==2);
    ::editing=false;update(account,L"Conta C");require(current==3 && views==2);
    update(nullptr,L"");update(account,L"Conta C");require(current==0 && sort==1 && views==3);
    // A new page with the same account name is an account entry too.
    DestroyWindow(page);
    page=CreateWindowExW(0,L"STATIC",L"",WS_POPUP|WS_VISIBLE,0,0,800,500,nullptr,nullptr,instance,nullptr);
    account=child(page,0,144,20,650,300,L"ClassAccount");grid=child(account,0,0,16,650,270,L"ClassReg");
    SetWindowLongPtrW(grid,0,1234);current=8;top=4;
    update(account,L"Conta C");require(current==0 && top==0 && moves==4);
    // Widen the sidebar without adding rows: labels, amounts, dividers and
    // buttons retain their native vertical alignment, including repeated passes.
    HWND values[6];int ids[]={3120,3121,3122,3123,3124,3139};
    for(int i=0;i<6;++i)values[i]=child(page,ids[i],65,110+i*26,65,13,L"ClassMoneyStatic");
    child(page,3141,11,18,113,15,L"ClassMoneyStatic");
    auto label=child(page,3133,11,162,60,13,L"ClassMoneyStatic");
    child(page,3130,26,110,59,13,L"ClassMoneyStatic");
    auto heading=child(page,3114,144,0,650,20,L"ClassMoneyStatic");
    auto divider=child(page,1728,8,300,129,2,L"ClassBarnPenLine");
    child(page,3103,11,320,59,20);
    child(page,3104,74,320,59,20);
    originalAmount=setAmount;
    const auto before=bounds(account,page),dividerBefore=bounds(divider,page);
    amount(values[2],expectedAmount,0x8400);
    const auto placed=bounds(values[2],page);
    require(placed.top==162 && placed.top==bounds(label,page).top);
    layout(page);layout(page);const auto after=bounds(values[2],page),reg=registerBounds(account,page);
    require(EqualRect(&placed,&after) && reg.left>before.left && reg.right==before.right);
    require(reg.top==before.top && reg.bottom==before.bottom);
    require(bounds(heading,page).left==reg.left && bounds(heading,page).right==reg.right);
    require(bounds(divider,page).top==dividerBefore.top);
    require(bounds(divider,page).right==dividerBefore.right+(reg.left-before.left));
    for(int i=0;i<6;++i)require(bounds(values[i],page).top==110+i*26);
    require(GetDlgItem(page,3104)!=nullptr);
    // Money can restore the native viewport when resizing. Apply one width
    // adjustment again, with no accumulated offset, and restore on exit.
    MoveWindow(account,144,20,850,430,FALSE);MoveWindow(heading,144,0,850,20,FALSE);
    register_layout::update(page);layout(page);
    const auto resized=registerBounds(account,page);require(resized.left==reg.left && resized.right==994 && resized.bottom==450);
    restorePanel();require(bounds(account,page).left==144 && bounds(account,page).right==994);
    require(bounds(values[2],page).left==65 && bounds(values[2],page).top==162);
    DestroyWindow(page);require(!panel && !navigation.page && controls.empty());
    host=nullptr;
}
int wmain(){
    auto previous=GetThreadDesktop(GetCurrentThreadId());
    auto name=L"Money100AccountView-"+std::to_wstring(GetCurrentProcessId());
    auto desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
    try{require(desktop && SetThreadDesktop(desktop));test();require(SetThreadDesktop(previous)!=FALSE);CloseDesktop(desktop);}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    std::cout<<"Account navigation, reconciliation layout and native value preservation passed\n";return 0;
}
