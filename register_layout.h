#pragma once
#include <windows.h>
#include <commctrl.h>

namespace register_layout {
// The Money 99 register assigns a little over one tenth of the available
// width to Number. The vertical scroll bar and cell margins consume space too.
inline int minimumWidth(int textWidth,int verticalBar){
    return (textWidth+8)*10+verticalBar;
}
inline int measureWidth(HWND rows){
    HDC dc=GetDC(rows);
    if(!dc)return 0;
    HFONT font=(HFONT)SendMessageW(rows,WM_GETFONT,0,0);
    if(!font)font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto previous=SelectObject(dc,font);
    constexpr wchar_t reference[]=L"88/88/8888 600/600";
    SIZE size={};
    const BOOL measured=GetTextExtentPoint32W(dc,reference,ARRAYSIZE(reference)-1,&size);
    if(previous)SelectObject(dc,previous);
    ReleaseDC(rows,dc);
    return measured?minimumWidth(size.cx,GetSystemMetrics(SM_CXVSCROLL)):0;
}

struct View {
    HWND account=nullptr,rows=nullptr,page=nullptr,bar=nullptr;
    RECT viewport={},placed={};
    int width=0,offset=0;
    bool clipped=false,hadFullRegion=false;
};
inline View view;
inline constexpr int barID=0x6995;
inline constexpr wchar_t ownerMark[]=L"MoneyParcelas.RegisterLayout";
inline bool owns(HWND window){return window && GetPropW(window,ownerMark)==&view;}
inline RECT bounds(HWND window,HWND parent){
    RECT rect={};
    GetWindowRect(window,&rect);
    MapWindowPoints(nullptr,parent,(POINT*)&rect,2);
    return rect;
}
inline void showSlice(){
    const RECT& r=view.viewport;
    const int available=r.right-r.left;
    const int barHeight=GetSystemMetrics(SM_CYHSCROLL);
    const int height=r.bottom-r.top-barHeight;
    if(height<=0 || available<=0)return;
    const int maxOffset=view.width-available;
    view.offset=max(0,min(view.offset,maxOffset));
    const int offset=view.offset;
    // The control stays in its original parent. Its header, rows, selection
    // and balance strip scroll together and Money still receives their input.
    HRGN clip=CreateRectRgn(offset,0,offset+available,height);
    if(!clip)return;
    if(!SetWindowRgn(view.account,clip,FALSE)){DeleteObject(clip);return;}
    view.clipped=true;
    SetWindowPos(view.account,nullptr,r.left-offset,r.top,view.width,height,SWP_NOACTIVATE|SWP_NOZORDER);
    view.placed=bounds(view.account,view.page);
    SetWindowPos(view.bar,HWND_TOP,r.left,r.bottom-barHeight,available,barHeight,
        SWP_NOACTIVATE|SWP_SHOWWINDOW);
    SCROLLINFO info={sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS,0,view.width-1,(UINT)available,offset,0};
    SetScrollInfo(view.bar,SB_CTL,&info,TRUE);
    InvalidateRect(view.page,&r,TRUE);
    RedrawWindow(view.account,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
inline void restore(bool resetPosition=true){
    if(!view.clipped || !owns(view.account))return;
    SetWindowRgn(view.account,nullptr,TRUE);
    const bool samePage=GetParent(view.account)==view.page;
    RECT actual=samePage?bounds(view.account,view.page):view.viewport;
    if(resetPosition && samePage && EqualRect(&actual,&view.placed)){
        const auto& r=view.viewport;
        SetWindowPos(view.account,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE|SWP_NOZORDER);
    }
    if(view.hadFullRegion){
        RECT final=samePage && resetPosition?bounds(view.account,view.page):view.viewport;
        auto region=CreateRectRgn(0,0,final.right-final.left,final.bottom-final.top);
        if(region && !SetWindowRgn(view.account,region,TRUE))DeleteObject(region);
    }
    if(owns(view.bar))ShowWindow(view.bar,SW_HIDE);
    view.offset=0;
    view.clipped=false;
}
inline LRESULT CALLBACK pageProc(HWND page,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    if(message==WM_NCDESTROY){
        if(page==view.page){
            // Money parks ClassAccount in the main window before destroying
            // its page, then reuses the same register for the next account.
            // Its window region survives reparenting. Release our clip while
            // we still own the handle; its new parent owns its position.
            restore(false);
            if(owns(view.account))RemovePropW(view.account,ownerMark);
            if(owns(view.bar))RemovePropW(view.bar,ownerMark);
            view={};
        }
        RemoveWindowSubclass(page,pageProc,id);
    }
    if(message==WM_HSCROLL && view.clipped && view.page==page && (HWND)lp==view.bar){
        const int available=view.viewport.right-view.viewport.left;
        const int step=GetSystemMetrics(SM_CXHSCROLL);
        switch(LOWORD(wp)){
            case SB_LINELEFT:view.offset-=step;break;
            case SB_LINERIGHT:view.offset+=step;break;
            case SB_PAGELEFT:view.offset-=available;break;
            case SB_PAGERIGHT:view.offset+=available;break;
            case SB_LEFT:view.offset=0;break;
            case SB_RIGHT:view.offset=view.width-available;break;
            case SB_THUMBPOSITION:case SB_THUMBTRACK:view.offset=HIWORD(wp);break;
            default:return 0;
        }
        showSlice();
        return 0;
    }
    return DefSubclassProc(page,message,wp,lp);
}
inline void detach(){
    if(owns(view.account)){
        restore(GetParent(view.account)==view.page);
        RemovePropW(view.account,ownerMark);
    }
    if(IsWindow(view.page))
        RemoveWindowSubclass(view.page,pageProc,0x4D39434C);
    if(owns(view.bar)){
        RemovePropW(view.bar,ownerMark);
        DestroyWindow(view.bar);
    }
    view={};
}
struct Search {HWND main,account;};
inline BOOL CALLBACK findAccount(HWND window,LPARAM result){
    wchar_t name[32]={};
    if(!IsWindowVisible(window) || !GetClassNameW(window,name,ARRAYSIZE(name)) ||
        wcscmp(name,L"ClassAccount")!=0)return TRUE;
    HWND rows=FindWindowExW(window,nullptr,L"ClassReg",nullptr);
    if(!rows || !IsWindowVisible(rows))return TRUE;
    auto& search=*(Search*)result;
    RECT visible={};
    GetWindowRect(rows,&visible);
    for(HWND parent=window;parent;parent=GetParent(parent)){
        RECT rect={};
        GetClientRect(parent,&rect);
        MapWindowPoints(parent,nullptr,(POINT*)&rect,2);
        if(!IntersectRect(&visible,&visible,&rect))return TRUE;
        if(parent==search.main)break;
    }
    // Money can park a previous account offscreen or cover it with the new
    // page while leaving WS_VISIBLE set. Pick the page actually under the grid.
    if(!search.account)search.account=window;
    POINT point={(visible.left+visible.right)/2,(visible.top+visible.bottom)/2};
    for(HWND parent=search.main;parent;){
        POINT client=point;ScreenToClient(parent,&client);
        HWND child=ChildWindowFromPointEx(parent,client,CWP_SKIPINVISIBLE|CWP_SKIPTRANSPARENT);
        if(child==window){search.account=window;return FALSE;}
        if(!child || child==parent)break;
        parent=child;
    }
    return TRUE;
}
inline void update(HWND main){
    Search search={main,nullptr};
    EnumChildWindows(main,findAccount,(LPARAM)&search);
    HWND account=search.account;
    HWND rows=account?FindWindowExW(account,nullptr,L"ClassReg",nullptr):nullptr;
    if(view.account && (view.account!=account || !owns(view.account) || !owns(view.bar) ||
        GetParent(account)!=view.page || view.rows!=rows))detach();
    if(!account)return;
    HWND page=GetParent(account);
    RECT actual=bounds(account,page);
    const bool moved=!EqualRect(&actual,&view.placed);
    if(!view.clipped)view.viewport=actual;
    else if(moved){
        // A navigation/layout pass may update only the height, leaving the
        // expanded width in place, or vice versa. Preserve the other axis.
        if(actual.left!=view.placed.left || actual.right!=view.placed.right){
            view.viewport.left=actual.left;view.viewport.right=actual.right;
        }
        if(actual.top!=view.placed.top || actual.bottom!=view.placed.bottom){
            view.viewport.top=actual.top;view.viewport.bottom=actual.bottom;
        }
    }
    const auto& r=view.viewport;
    int width=measureWidth(rows);
    if(r.right-r.left>=width || r.right<=r.left || r.bottom-r.top<=2*GetSystemMetrics(SM_CYHSCROLL)){
        restore();
        return;
    }
    if(!view.account){
        // Money can give a recreated register an explicit, full rectangular
        // region. Resize that rectangle and preserve any other custom shape.
        RECT region={},full={0,0,actual.right-actual.left,actual.bottom-actual.top};
        int regionType=GetWindowRgnBox(account,&region);
        view.hadFullRegion=regionType==SIMPLEREGION && EqualRect(&region,&full);
        if(regionType!=ERROR && !view.hadFullRegion)return;
        view.account=account;view.rows=rows;view.page=page;
        view.bar=CreateWindowExW(0,L"SCROLLBAR",L"Rolagem horizontal da movimentação",
            WS_CHILD|WS_TABSTOP|SBS_HORZ,0,0,0,0,page,(HMENU)(UINT_PTR)barID,GetModuleHandleW(nullptr),nullptr);
        if(!view.bar){view={};return;}
        if(!SetPropW(view.bar,ownerMark,&view)){
            DestroyWindow(view.bar);view={};return;
        }
        if(!SetPropW(account,ownerMark,&view) || !SetWindowSubclass(page,pageProc,0x4D39434C,0)){detach();return;}
    }
    RECT bar=bounds(view.bar,page),expectedBar={r.left,r.bottom-GetSystemMetrics(SM_CYHSCROLL),r.right,r.bottom};
    if(view.clipped && !moved && view.width==width && IsWindowVisible(view.bar) && EqualRect(&bar,&expectedBar))return;
    view.width=width;
    showSlice();
}
}
