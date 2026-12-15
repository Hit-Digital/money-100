#pragma once
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include "file_hash.h"

namespace account_view {
// These adapters only use the verified Portuguese Money 99 account module.
// The native amount, currency, filter and reconciliation calculations are retained.
struct Amount { DWORD data[4]; };
static_assert(sizeof(Amount)==16);
using SetAmount=void (__cdecl*)(HWND,Amount,UINT);
using SetView=void (__thiscall*)(void*,void*,int,int,void*,int);
using Move=void (__thiscall*)(void*,int);
using Editing=int (__thiscall*)(void*);
using Window=HWND (__thiscall*)(void*);
using GetInt=int (__thiscall*)(void*);
using AccountOp=void (__thiscall*)(void*);
using GetAccount=void (__thiscall*)(void*,void*);
inline SetAmount originalAmount=nullptr;
inline SetView originalView=nullptr;
inline Move moveFirst=nullptr;
inline Editing editing=nullptr;
inline Window regWindow=nullptr;
inline GetInt sortOrder=nullptr,filterOrder=nullptr;
inline AccountOp constructAccount=nullptr,destroyAccount=nullptr;
inline GetAccount getAccount=nullptr;
inline HMODULE host=nullptr;
inline bool applying=false;
struct Navigation { HWND page=nullptr,rows=nullptr; std::wstring name; };
inline Navigation navigation;
inline constexpr wchar_t navigationMark[]=L"Money100.AccountNavigation";
struct Control { HWND window; RECT before; int lines; bool value; };
inline HWND panel=nullptr;
inline std::vector<Control> controls;
inline constexpr UINT_PTR subclassID=0x4d395641;
inline constexpr wchar_t ownerMark[]=L"Money100.AccountPanel";
inline RECT bounds(HWND window,HWND parent){
    RECT r={};GetWindowRect(window,&r);MapWindowPoints(nullptr,parent,(POINT*)&r,2);return r;
}
inline LRESULT CALLBACK panelProc(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_NCDESTROY){
        if(navigation.page==window){RemovePropW(window,navigationMark);navigation={};}
        if(panel==window){RemovePropW(window,ownerMark);panel=nullptr;controls.clear();}
        RemoveWindowSubclass(window,panelProc,subclassID);
    }
    return DefSubclassProc(window,msg,wp,lp);
}
inline bool reconciliation(HWND page){
    wchar_t cls[48]={};
    HWND value=GetDlgItem(page,3122);
    return value && GetClassNameW(value,cls,ARRAYSIZE(cls)) &&
        wcscmp(cls,L"ClassMoneyStatic")==0 && GetDlgItem(page,3123) &&
        GetDlgItem(page,3124) && GetDlgItem(page,3141) && GetDlgItem(page,3104);
}
inline void layout(HWND page){
    if(applying || !reconciliation(page))return;
    applying=true;
    if(panel!=page || GetPropW(page,ownerMark)!=&controls){
        if(IsWindow(panel) && GetPropW(panel,ownerMark)==&controls){
            RemovePropW(panel,ownerMark);RemoveWindowSubclass(panel,panelProc,subclassID);
        }
        panel=nullptr;controls.clear();
        // One extra line for each of the six monetary fields. The original
        // labels and native controls remain in place in the tab order.
        const int ids[][3]={
            {3120,1,1},{3131,1,0},{3119,1,0},{3121,2,1},
            {3127,2,0},{3148,2,0},{3149,2,0},{3140,2,0},{3138,2,0},
            {3139,3,1},{3174,3,0},{3133,3,0},{3122,4,1},
            {3134,4,0},{3123,5,1},{3135,5,0},{3136,5,0},{3124,6,1},
            {3157,6,0},{3158,6,0},{3170,6,0},{3125,6,0},{3103,6,0},{3104,6,0}
        };
        for(const auto& item:ids){
            HWND child=GetDlgItem(page,item[0]);
            if(child)controls.push_back({child,bounds(child,page),item[1],item[2]!=0});
        }
        if(!SetWindowSubclass(page,panelProc,subclassID,0) || !SetPropW(page,ownerMark,&controls)){
            RemoveWindowSubclass(page,panelProc,subclassID);controls.clear();applying=false;return;
        }
        panel=page;
    }
    const auto value=bounds(GetDlgItem(page,3122),page);
    const int line=max(1,value.bottom-value.top);
    const auto label=bounds(GetDlgItem(page,3133),page);
    const auto edge=bounds(GetDlgItem(page,3141),page);
    // The heading occupies the same sidebar as the monetary fields. Keep
    // the original right edge, including at non-default display scaling.
    int right=0;
    for(const auto& item:controls)if(item.value)right=max(right,item.before.right);
    for(const auto& item:controls){
        RECT target=item.before;OffsetRect(&target,0,item.lines*line);
        if(item.value){target.left=min(label.left,edge.left);target.right=right;}
        const auto actual=bounds(item.window,page);
        if(!EqualRect(&actual,&target)){
            SetWindowPos(item.window,nullptr,target.left,target.top,
                target.right-target.left,target.bottom-target.top,SWP_NOACTIVATE|SWP_NOZORDER);
            // Money's custom static controls cache their text painting bounds.
            // Reapply the existing display text after moving a control so a
            // resize does not leave an otherwise valid value visually blank.
            wchar_t cls[48]={},text[1024]={};
            if(GetClassNameW(item.window,cls,ARRAYSIZE(cls)) &&
                wcscmp(cls,L"ClassMoneyStatic")==0 && GetWindowTextW(item.window,text,ARRAYSIZE(text)))
                SetWindowTextW(item.window,text);
        }
    }
    applying=false;
}
inline void __cdecl amount(HWND target,Amount value,UINT flags){
    const int id=GetDlgCtrlID(target);
    if(id==3120 || id==3121 || id==3122 || id==3123 || id==3124 || id==3139){
        try{layout(GetParent(target));}catch(...){applying=false;}
    }
    originalAmount(target,value,flags);
}
inline bool replace(void** slot,void* value){
    DWORD before=0;if(!VirtualProtect(slot,sizeof(*slot),PAGE_READWRITE,&before))return false;
    void* previous=*slot;*slot=value;DWORD ignored=0;
    if(!VirtualProtect(slot,sizeof(*slot),before,&ignored)){*slot=previous;return false;}
    return true;
}
inline bool install(){
    if(host)return true;
    HMODULE module=GetModuleHandleW(L"mpacct.dll"),money=GetModuleHandleW(L"mnyob99.dll");
    wchar_t path[MAX_PATH]={};
    if(!module || !money || !GetModuleFileNameW(module,path,MAX_PATH) ||
        file_hash::sha256(path)!=L"b1cd6dbcd97a6b56b025f6af8a5abb31f2c3fefe8a5bbe762c44543b09daf1e1")return false;
    auto get=[money](const char* name){return GetProcAddress(money,name);};
    auto setAmount=(SetAmount)get("?SetHctlAmt@@YAXPAUHWND__@@VCAmt@@I@Z");
    auto setView=(SetView)get("?SetView@CRegW@@QAEXAAVCAcct@@W4__MIDL___MIDL_itf_IOfd_0097_0005@@W4FILTREG@@PAVCOfdView@@H@Z");
    moveFirst=(Move)get("?MoveItemCur@CRegW@@QAEXH@Z");
    editing=(Editing)get("?FEditing@CRegW@@QAEHXZ");
    regWindow=(Window)get("?HwndGet@CRegW@@QAEPAUHWND__@@XZ");
    sortOrder=(GetInt)get("?SoTrnGet@CRegW@@QAE?AW4__MIDL___MIDL_itf_IOfd_0097_0005@@XZ");
    filterOrder=(GetInt)get("?FiltRegGet@CRegW@@QAE?AW4FILTREG@@XZ");
    constructAccount=(AccountOp)get("??0CAcct@@QAE@XZ");
    destroyAccount=(AccountOp)get("??1CAcct@@UAE@XZ");
    getAccount=(GetAccount)get("?GetAcct@CRegW@@QAEXPAVCAcct@@@Z");
    auto amountSlot=(void**)((BYTE*)module+0x12e04);
    if(!setAmount || !setView || !moveFirst || !editing || !regWindow ||
        !sortOrder || !filterOrder || !constructAccount || !destroyAccount || !getAccount ||
        *amountSlot!=(void*)setAmount)return false;
    originalAmount=setAmount;originalView=setView;host=module;
    if(!replace(amountSlot,(void*)amount)){host=nullptr;return false;}
    return true;
}
inline void update(HWND account,const std::wstring& name){
    if(panel && IsWindow(panel) && IsWindowVisible(GetDlgItem(panel,3122)))layout(panel);
    if(!host || !account || name.empty()){navigation={};return;}
    HWND page=GetParent(account),rows=FindWindowExW(account,nullptr,L"ClassReg",nullptr);
    if(!rows || !IsWindowVisible(rows))return;
    if(navigation.page==page && navigation.rows==rows && navigation.name==name &&
        GetPropW(page,navigationMark)==&navigation)return;
    // ClassReg stores its native register handle in its verified four-byte
    // window extra slot. Confirm the exported wrapper resolves to this HWND.
    void* wrapper=(void*)GetWindowLongPtrW(rows,0);
    if(!wrapper || regWindow(&wrapper)!=rows)return;
    if(!SetWindowSubclass(page,panelProc,subclassID,0) ||
        !SetPropW(page,navigationMark,&navigation))return;
    navigation={page,rows,name};
    // If the user has already started editing, leave their draft and focus alone.
    if(editing(&wrapper))return;
    if(sortOrder(&wrapper)!=1){
        // CAcct is the native eight-byte account reference. Its constructor,
        // assignment and destructor retain/release the reference normally.
        struct Account {
            void* data[2]={};
            Account(){constructAccount(this);}
            ~Account(){destroyAccount(this);}
        } current;
        getAccount(&wrapper,&current);
        originalView(&wrapper,&current,1,filterOrder(&wrapper),nullptr,0);
    }
    moveFirst(&wrapper,0);
    SendMessageW(rows,WM_VSCROLL,SB_TOP,0);
}
}
