#pragma once
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include "file_hash.h"
#include "register_layout.h"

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
enum class Placement { fixed, amount, divider, text, firstButton, lastButton, registerView };
struct Control { HWND window; RECT before,placed,requested; Placement placement; };
inline HWND panel=nullptr;
inline std::vector<Control> controls;
inline HWND registerWindow=nullptr;
inline RECT registerBefore={},registerPlaced={};
inline constexpr UINT_PTR subclassID=0x4d395641;
inline constexpr wchar_t ownerMark[]=L"Money100.AccountPanel";
inline RECT bounds(HWND window,HWND parent){
    RECT r={};GetWindowRect(window,&r);MapWindowPoints(nullptr,parent,(POINT*)&r,2);return r;
}
inline LRESULT CALLBACK panelProc(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(msg==WM_NCDESTROY){
        if(navigation.page==window){RemovePropW(window,navigationMark);navigation={};}
        if(panel==window){RemovePropW(window,ownerMark);panel=nullptr;controls.clear();registerWindow=nullptr;}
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
inline Placement placement(int id){
    switch(id){
    case 3120:case 3121:case 3122:case 3123:case 3124:case 3139:return Placement::amount;
    case 1726:case 1727:case 1728:case 3135:case 3174:return Placement::divider;
    case 3141:case 3128:case 3137:case 3169:case 3129:case 3148:case 3149:
    case 3140:case 3125:case 3158:return Placement::text;
    case 3103:return Placement::firstButton;
    case 3104:return Placement::lastButton;
    case 3114:return Placement::registerView;
    default:return Placement::fixed;
    }
}
inline RECT registerBounds(HWND account,HWND page){
    if(register_layout::view.account==account && register_layout::view.clipped)
        return register_layout::view.viewport;
    return bounds(account,page);
}
inline void position(HWND child,const RECT& target,HWND page){
    const auto actual=bounds(child,page);if(EqualRect(&target,&actual))return;
    SetWindowPos(child,nullptr,target.left,target.top,target.right-target.left,
        target.bottom-target.top,SWP_NOACTIVATE|SWP_NOZORDER);
    // Native Money controls cache their painting bounds. Refresh their own
    // text after resizing; the formatter, amount and currency stay native.
    wchar_t cls[48]={},text[1024]={};
    if(GetClassNameW(child,cls,ARRAYSIZE(cls)) && wcscmp(cls,L"ClassMoneyStatic")==0 &&
        GetWindowTextW(child,text,ARRAYSIZE(text)))SetWindowTextW(child,text);
}
inline int amountWidth(HWND value){
    HDC dc=GetDC(value);if(!dc)return 0;
    HFONT font=(HFONT)SendMessageW(value,WM_GETFONT,0,0);
    if(!font)font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto old=SelectObject(dc,font);SIZE size={};
    constexpr wchar_t example[]=L"-R$ 999.999.999.999,99";
    const BOOL measured=GetTextExtentPoint32W(dc,example,ARRAYSIZE(example)-1,&size);
    if(old)SelectObject(dc,old);ReleaseDC(value,dc);
    return measured?size.cx+max(4,size.cy/3):0;
}
inline void restorePanel(){
    if(!panel)return;
    const bool wasApplying=applying;applying=true;
    if(IsWindow(registerWindow) && GetParent(registerWindow)==panel){
        auto actual=registerBounds(registerWindow,panel);
        if(EqualRect(&actual,&registerPlaced)){
            if(register_layout::view.account==registerWindow)register_layout::detach();
            position(registerWindow,registerBefore,panel);
        }
    }
    for(const auto& c:controls)if(IsWindow(c.window) && GetParent(c.window)==panel){
        const auto actual=bounds(c.window,panel);
        if(EqualRect(&actual,&c.placed))position(c.window,c.before,panel);
    }
    if(IsWindow(panel) && GetPropW(panel,ownerMark)==&controls){
        RemovePropW(panel,ownerMark);
        if(navigation.page!=panel)RemoveWindowSubclass(panel,panelProc,subclassID);
    }
    panel=nullptr;registerWindow=nullptr;controls.clear();
    applying=wasApplying;
}
inline void layout(HWND page){
    if(applying || !reconciliation(page))return;
    applying=true;
    if(panel!=page || GetPropW(page,ownerMark)!=&controls){
        restorePanel();
        registerWindow=FindWindowExW(page,nullptr,L"ClassAccount",nullptr);
        if(!registerWindow){applying=false;return;}
        registerBefore=registerBounds(registerWindow,page);registerPlaced=registerBefore;
        // Keep every native row and separator at its original vertical
        // position. Only the sidebar width and the adjacent viewport change.
        for(HWND child=GetWindow(page,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
            auto mode=placement(GetDlgCtrlID(child));
            if(mode!=Placement::fixed){auto r=bounds(child,page);controls.push_back({child,r,r,r,mode});}
        }
        if(!SetWindowSubclass(page,panelProc,subclassID,0) || !SetPropW(page,ownerMark,&controls)){
            RemoveWindowSubclass(page,panelProc,subclassID);controls.clear();applying=false;return;
        }
        panel=page;
    }
    auto accountActual=registerBounds(registerWindow,page);
    if(!EqualRect(&accountActual,&registerPlaced)){
        // A Money resize may reset the whole viewport, or only its height.
        if(accountActual.left!=registerPlaced.left)registerBefore=accountActual;
        else {registerBefore.right+=accountActual.right-registerPlaced.right;
            registerBefore.top=accountActual.top;registerBefore.bottom=accountActual.bottom;}
    }
    int numberLeft=0,right=0,width=0;
    for(int id:{3130,3131,3133,3134,3136,3138}){
        HWND label=GetDlgItem(page,id);if(label)numberLeft=max(numberLeft,bounds(label,page).right);
    }
    numberLeft+=4;
    for(auto& item:controls){
        auto actual=bounds(item.window,page);
        if(!EqualRect(&actual,&item.placed))item.before=actual;
        if(item.placement==Placement::amount){right=max(right,item.before.right);width=max(width,amountWidth(item.window));}
    }
    const int margin=max(4,registerBefore.left-right);
    const int extra=max(0,numberLeft+width+margin-registerBefore.left);
    if(!width || registerBefore.right-registerBefore.left<=extra+32){applying=false;return;}
    RECT accountTarget=registerBefore;accountTarget.left+=extra;
    const bool moved=!EqualRect(&accountActual,&accountTarget);
    if(moved && register_layout::view.account==registerWindow)register_layout::detach();
    for(auto& item:controls){
        RECT target=item.before;
        switch(item.placement){
        case Placement::amount:target.left=numberLeft;target.right=right+extra;break;
        case Placement::divider:case Placement::text:target.right+=extra;break;
        case Placement::firstButton:target.right+=extra/2;break;
        case Placement::lastButton:target.left+=extra/2;target.right+=extra;break;
        case Placement::registerView:target.left+=extra;break;
        default:break;
        }
        const auto actual=bounds(item.window,page);
        // Custom native separators normalize their height in WM_WINDOWPOSCHANGING.
        // Remember the accepted rectangle separately from the requested one so
        // subsequent passes do not mistake that normalization for a Money resize.
        if(!EqualRect(&actual,&item.placed) || !EqualRect(&target,&item.requested))
            position(item.window,target,page);
        item.requested=target;item.placed=bounds(item.window,page);
    }
    if(moved)position(registerWindow,accountTarget,page);
    registerPlaced=accountTarget;
    if(moved)register_layout::update(GetAncestor(page,GA_ROOT));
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
    if(panel){
        if(IsWindow(panel) && reconciliation(panel) && IsWindowVisible(GetDlgItem(panel,3122)))layout(panel);
        else restorePanel();
    }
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
