#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <cstdio>
#include "installment_math.h"
#include "active_file.h"
#include "register_display.h"
#include "register_layout.h"
#include "account_view.h"
#include "setup_resources.h"

static HINSTANCE module;
static HWND mainWindow;
static bool started=false,initializing=false;
static std::wstring folder;
static std::wstring StateDirectory(){
    wchar_t local[MAX_PATH]={};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))return {};
    return std::wstring(local)+L"\\MoneyParcelas\\Dados";
}

static HWND editor=nullptr,amount=nullptr,number=nullptr,label=nullptr,preview=nullptr,notice=nullptr;
static bool updating=false;
static const UINT labelID=0x6990,countID=0x6991,previewID=0x6992,noticeID=0x6993;
static HHOOK inputHook=nullptr;
static bool inputActive=false;
static HWND customFocus=nullptr;
static HHOOK focusHook=nullptr;
static std::wstring basePath;
static bool CurrentDatabasePathMatches(){
    wchar_t path[MAX_PATH]={};
    DWORD bytes=sizeof(path);
    if(basePath.empty() || RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Money\\7.0",
        L"CurrentFile",RRF_RT_REG_SZ,nullptr,path,&bytes)!=ERROR_SUCCESS)return false;
    return CompareStringOrdinal(path,-1,basePath.c_str(),-1,TRUE)==CSTR_EQUAL;
}
static bool CurrentDatabaseMatches(){
    return CurrentDatabasePathMatches() && active_file::heldByCurrentProcess(basePath);
}
static std::wstring WindowText(HWND w){
    wchar_t buffer[1024]={};if(!GetWindowTextW(w,buffer,1024))return L"";return buffer;
}
static void TextIfChanged(HWND w,const std::wstring& value){
    if(WindowText(w)!=value)SetWindowTextW(w,value.c_str());
}
static std::wstring Money100Title(std::wstring title){
    constexpr wchar_t original[]=L"Microsoft Money";
    constexpr wchar_t suffix[]=L" - Microsoft Money";
    constexpr size_t length=ARRAYSIZE(suffix)-1;
    if(title==original)return L"Money 100";
    if(title.size()>=length && title.compare(title.size()-length,length,suffix)==0)
        title.replace(title.size()-length,length,L" - Money 100");
    return title;
}
static void ApplyWindowIcons(HWND window){
    for(int kind:{ICON_SMALL,ICON_BIG}){
        const int width=GetSystemMetrics(kind==ICON_SMALL?SM_CXSMICON:SM_CXICON);
        const int height=GetSystemMetrics(kind==ICON_SMALL?SM_CYSMICON:SM_CYICON);
        HANDLE icon=LoadImageW(module,MAKEINTRESOURCEW(IDI_MONEY_PARCELAS),IMAGE_ICON,width,height,LR_SHARED);
        if(icon)SendMessageW(window,WM_SETICON,kind,reinterpret_cast<LPARAM>(icon));
    }
}
#include "native_batch.h"
static LRESULT CALLBACK FocusHook(int code,WPARAM wp,LPARAM lp){
    HWND target=(HWND)wp;
    if(code==HCBT_SETFOCUS && !busy && customFocus && OnScreen(customFocus) &&
       target!=customFocus && (target==editor || IsChild(editor,target)))return 1;
    return CallNextHookEx(focusHook,code,wp,lp);
}
static void FocusCount(bool selectAll=false){
    customFocus=number;inputActive=true;SetFocus(number);
    if(selectAll)SendMessageW(number,EM_SETSEL,0,-1);
}
static LRESULT CALLBACK CountProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(m==WM_GETDLGCODE)return DLGC_WANTALLKEYS|DLGC_WANTCHARS|DLGC_HASSETSEL;
    if(m==WM_SETFOCUS)inputActive=true;
    if(m==WM_KILLFOCUS)inputActive=false;
    return DefSubclassProc(w,m,wp,lp);
}
static LRESULT CALLBACK InputHook(int code,WPARAM wp,LPARAM lp){
    if(code>=0 && wp==PM_REMOVE && IsWindow(number)){
        MSG* msg=(MSG*)lp;
        if(busy && GetAncestor(msg->hwnd,GA_ROOT)==mainWindow && ((msg->message>=WM_KEYFIRST&&msg->message<=WM_KEYLAST)||(msg->message>=WM_MOUSEFIRST&&msg->message<=WM_MOUSELAST))){msg->message=WM_NULL;return CallNextHookEx(inputHook,code,wp,lp);}
        if(msg->message==WM_LBUTTONDBLCLK && IsChild(mainWindow,msg->hwnd)){
            wchar_t cls[32]={};
            GetClassNameW(msg->hwnd,cls,ARRAYSIZE(cls));
            // A double-click on a register row can start editing an existing
            // transaction. Category popups and other controls are not rows.
            if(wcscmp(cls,L"ClassReg")==0)EndDraft();
        }
        // MFC's custom traversal knows only the original fields. Extend it here,
        // before the host's PreTranslateMessage can redirect focus to Montante.
        if(!busy && OnScreen(number) && msg->message==WM_KEYDOWN && msg->wParam==VK_TAB){
            HWND focus=GetFocus();bool back=(GetKeyState(VK_SHIFT)&0x8000)!=0;HWND next=nullptr;
            if(focus==amount && !back)next=number;
            else if(focus==number)next=back?amount:optionsButton;
            else if(focus==optionsButton)next=back?number:GetDlgItem(editor,8);
            else if(focus==GetDlgItem(editor,8) && back)next=optionsButton;
            if(next){customFocus=(next==number||next==optionsButton)?next:nullptr;inputActive=next==number;SetFocus(next);if(next==number)FocusCount(true);msg->message=WM_NULL;return CallNextHookEx(inputHook,code,wp,lp);}
        }
        if(GetFocus()==optionsButton && msg->message==WM_KEYDOWN && (msg->wParam==VK_SPACE || msg->wParam==VK_RETURN)){
            PostMessageW(editor,WM_APP+0x63A,0,0);msg->message=WM_NULL;return CallNextHookEx(inputHook,code,wp,lp);
        }
        int requested=0;
        if(msg->message==WM_KEYDOWN && msg->wParam==VK_RETURN && OnScreen(number) &&
           msg->hwnd!=GetDlgItem(editor,28) && (msg->hwnd==editor || IsChild(editor,msg->hwnd)) &&
           (!installments::count(Read(number),requested) || requested!=1)){
            if(!saveQueued)saveQueued=PostMessageW(editor,SaveMessage,0,0)!=FALSE;
            msg->message=WM_NULL;return CallNextHookEx(inputHook,code,wp,lp);
        }
        if(msg->message==WM_LBUTTONDOWN || msg->message==WM_LBUTTONUP || msg->message==WM_LBUTTONDBLCLK){
            if(msg->hwnd==optionsButton){
                customFocus=optionsButton;inputActive=false;SetFocus(optionsButton);if(msg->message==WM_LBUTTONUP)PostMessageW(editor,WM_APP+0x63A,0,0);msg->message=WM_NULL;msg->wParam=0;msg->lParam=0;
            }else if(msg->hwnd==number){
                FocusCount();
                SendMessageW(number,msg->message,msg->wParam,msg->lParam);
                msg->message=WM_NULL;msg->wParam=0;msg->lParam=0;
            }else if(msg->message==WM_LBUTTONDOWN){customFocus=nullptr;inputActive=false;}
        }
        if(msg->hwnd==number && msg->message==WM_MOUSEMOVE && (msg->wParam&MK_LBUTTON)){
            SendMessageW(number,msg->message,msg->wParam,msg->lParam);msg->message=WM_NULL;
        }
        if((msg->hwnd==number || ((inputActive || GetFocus()==number) && IsChild(editor,msg->hwnd))) &&
           (msg->message==WM_KEYDOWN || msg->message==WM_KEYUP || msg->message==WM_CHAR)){
            if(msg->message==WM_KEYDOWN){
                bool control=(GetKeyState(VK_CONTROL)&0x8000)!=0;
                if(control && msg->wParam=='A')SendMessageW(number,EM_SETSEL,0,-1);
                else if(control && msg->wParam=='V')SendMessageW(number,WM_PASTE,0,0);
                else if(control && msg->wParam=='C')SendMessageW(number,WM_COPY,0,0);
                else if(control && msg->wParam=='X')SendMessageW(number,WM_CUT,0,0);
                else if(!control && msg->wParam>='0' && msg->wParam<='9')SendMessageW(number,WM_CHAR,msg->wParam,msg->lParam);
                else if(!control && msg->wParam>=VK_NUMPAD0 && msg->wParam<=VK_NUMPAD9)SendMessageW(number,WM_CHAR,L'0'+msg->wParam-VK_NUMPAD0,msg->lParam);
                else if(msg->wParam==VK_BACK)SendMessageW(number,WM_CHAR,VK_BACK,msg->lParam);
                else if(msg->wParam==VK_DELETE || msg->wParam==VK_LEFT || msg->wParam==VK_RIGHT || msg->wParam==VK_HOME || msg->wParam==VK_END)
                    SendMessageW(number,WM_KEYDOWN,msg->wParam,msg->lParam);
                else if(msg->wParam==VK_ESCAPE){customFocus=nullptr;inputActive=false;SetFocus(amount);PostMessageW(editor,WM_KEYDOWN,VK_ESCAPE,msg->lParam);}
            }
            // The host's MFC preprocessing otherwise reroutes these keystrokes
            // into its last registered native amount field.
            msg->message=WM_NULL;msg->wParam=0;msg->lParam=0;
        }
    }
    return CallNextHookEx(inputHook,code,wp,lp);
}
static void Layout();
static void UpdatePreview(){
    if(updating || !IsWindow(editor) || !IsWindow(number))return;
    updating=true;
    const auto value=WindowText(number);
    int n=0;bool single=installments::count(value,n) && n==1;
    const auto text=installments::preview(WindowText(amount),value);
    const bool resized=WindowText(preview)!=text;
    if(resized)SetWindowTextW(preview,text.c_str());
    TextIfChanged(notice,single?L"":L"Data = primeira parcela. Opções: ...");
    if(resized)Layout();
    updating=false;
}
static LRESULT CALLBACK AmountProc(HWND w,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    LRESULT result=DefSubclassProc(w,message,wp,lp);
    if(message==WM_SETTEXT || message==WM_KEYUP || message==WM_KILLFOCUS)UpdatePreview();
    return result;
}
static LRESULT CALLBACK EditorProc(HWND w,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(message==SaveMessage){customFocus=nullptr;SaveInstallments();return 0;}
    if(message==WM_APP+0x63A){customFocus=nullptr;OpenOptions();return 0;}
    if(message==WM_COMMAND){
        if(LOWORD(wp)==countID){
            if(HIWORD(wp)==EN_CHANGE)UpdatePreview();
            // Money's custom register does not recognize this new control ID;
            // it must not process its focus and edit notifications.
            return 0;
        }
        if(LOWORD(wp)==0x6994){if(HIWORD(wp)==BN_CLICKED)OpenOptions();return 0;}
        if(LOWORD(wp)==27 && HIWORD(wp)==BN_CLICKED && IsWindow(number) && !internalSave){
            if(busy)return 0;
            int n=0;
            if(!installments::count(WindowText(number),n) || n>1){
                SaveInstallments();
                return 0;
            }
        }
    }
    if(message==WM_CTLCOLORSTATIC && ((HWND)lp==label || (HWND)lp==preview || (HWND)lp==notice)){
        SetBkColor((HDC)wp,RGB(248,248,240));SetTextColor((HDC)wp,RGB(0,0,0));
        SetDCBrushColor((HDC)wp,RGB(248,248,240));return (LRESULT)GetStockObject(DC_BRUSH);
    }
    if(message==WM_NCDESTROY && w==editor){
        if(GetParent(w)==draftForm && !openingDraft)EndDraft();
        editor=amount=number=label=preview=notice=optionsButton=customFocus=nullptr;
        inputActive=saveQueued=false;
        RemoveWindowSubclass(w,EditorProc,0x4D3939);
    }
    bool singleCommit=message==WM_COMMAND && LOWORD(wp)==27 && HIWORD(wp)==BN_CLICKED && !internalSave;
    auto result=DefSubclassProc(w,message,wp,lp);
    if(singleCommit && !OnScreen(editor))EndDraft();
    return result;
}
static BOOL CALLBACK FindEditor(HWND w,LPARAM p){
    wchar_t cls[128];GetClassNameW(w,cls,128);
    if(wcscmp(cls,L"ClassRegisterEdit")==0 && IsWindowVisible(w)){
        HWND value=GetDlgItem(w,4);RECT r,c;
        if(value && IsWindowVisible(value)){
            GetWindowRect(value,&r);MapWindowPoints(nullptr,w,(POINT*)&r,2);GetClientRect(w,&c);
            if(r.left>=0 && r.top>=0 && r.bottom<c.bottom){*(HWND*)p=w;return FALSE;}
        }
    }
    return TRUE;
}
static void Layout(){
    if(!IsWindow(editor) || !IsWindow(amount))return;
    RECT r,c;GetWindowRect(amount,&r);MapWindowPoints(nullptr,editor,(POINT*)&r,2);GetClientRect(editor,&c);
    const int height=max(18,r.bottom-r.top), y=r.bottom+4, width=r.right-r.left;
    bool visible=IsWindowVisible(editor) && r.left>=70 && r.top>=0 && y+height+18<=c.bottom && width>=180;
    int show=visible?SW_SHOWNOACTIVATE:SW_HIDE;
    ShowWindow(label,show);ShowWindow(number,show);ShowWindow(preview,show);ShowWindow(optionsButton,show);
    if(!visible){ShowWindow(notice,SW_HIDE);return;}
    MoveWindow(label,r.left-70,y+2,66,height,TRUE);
    MoveWindow(number,r.left,y,42,height,TRUE);
    MoveWindow(optionsButton,r.left+46,y,24,height,TRUE);
    int previewX=r.left+76, previewY=y+2;
    int previewWidth=max(1,c.right-previewX-4), previewHeight=height;
    const auto text=WindowText(preview);
    HDC dc=GetDC(preview);
    if(dc && !text.empty()){
        auto font=(HFONT)SendMessageW(preview,WM_GETFONT,0,0);
        auto previous=font?SelectObject(dc,font):nullptr;
        RECT required={0,0,previewWidth,0};
        DrawTextW(dc,text.c_str(),-1,&required,DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);
        previewHeight=max(height,required.bottom);
        if(required.right>previewWidth || previewY+previewHeight>c.bottom){
            // The remaining row can use the space below the label and input.
            previewX=max(4,r.left-70);previewY=y+height+1;
            previewWidth=c.right-previewX-4;previewHeight=c.bottom-previewY;
        }
        if(previous)SelectObject(dc,previous);
    }
    if(dc)ReleaseDC(preview,dc);
    MoveWindow(preview,previewX,previewY,previewWidth,previewHeight,TRUE);
    bool roomForNotice=previewY==y+2 && previewHeight==height;
    ShowWindow(notice,roomForNotice?SW_SHOWNOACTIVATE:SW_HIDE);
    if(roomForNotice)MoveWindow(notice,r.left,y+height+1,c.right-r.left-4,17,TRUE);
}
static void Attach(HWND found){
    if(IsWindow(editor)){
        RemoveWindowSubclass(editor,EditorProc,0x4D3939);
        RemoveWindowSubclass(amount,AmountProc,0x4D3939);
        for(HWND child:{number,label,preview,notice,optionsButton}){
            if(child && GetParent(child)==editor)DestroyWindow(child);
        }
    }
    inputActive=saveQueued=false;
    customFocus=nullptr;
    editor=found;amount=GetDlgItem(editor,4);
    HFONT font=(HFONT)SendMessageW(amount,WM_GETFONT,0,0);
    if(!font)font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
    label=CreateWindowExW(0,L"STATIC",L"Parcelas:",WS_CHILD,0,0,1,1,editor,(HMENU)labelID,module,nullptr);
    number=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"1",WS_CHILD|WS_TABSTOP|ES_NUMBER|ES_AUTOHSCROLL,0,0,1,1,editor,(HMENU)countID,module,nullptr);
    preview=CreateWindowExW(0,L"STATIC",L"",WS_CHILD,0,0,1,1,editor,(HMENU)previewID,module,nullptr);
    notice=CreateWindowExW(0,L"STATIC",L"",WS_CHILD,0,0,1,1,editor,(HMENU)noticeID,module,nullptr);
    optionsButton=CreateWindowExW(0,L"BUTTON",L"...",WS_CHILD|WS_TABSTOP|BS_PUSHBUTTON,0,0,1,1,editor,(HMENU)0x6994,module,nullptr);
    for(HWND control:{label,number,preview,notice,optionsButton})SendMessageW(control,WM_SETFONT,(WPARAM)font,TRUE);
    SendMessageW(number,EM_SETLIMITTEXT,3,0);
    SetWindowSubclass(editor,EditorProc,0x4D3939,0);
    SetWindowSubclass(amount,AmountProc,0x4D3939,0);
    SetWindowSubclass(number,CountProc,0x4D3939,0);

    Layout();UpdatePreview();
}

static BOOL CALLBACK FindMain(HWND w,LPARAM p) {
    DWORD pid=0;GetWindowThreadProcessId(w,&pid);
    if(pid==GetCurrentProcessId() && !GetWindow(w,GW_OWNER) && IsWindowVisible(w)) {
        wchar_t title[256]={};GetWindowTextW(w,title,256);
        if(GetMenu(w) && wcsstr(title,L"Microsoft Money")){*(HWND*)p=w;return FALSE;}
    }
    return TRUE;
}

static void CALLBACK Tick(HWND,UINT,UINT_PTR,DWORD) {
    const auto title=WindowText(mainWindow);
    const auto branded=Money100Title(title);
    if(title!=branded)SetWindowTextW(mainWindow,branded.c_str());
    if(busy)return;
    account_view::install();
    register_layout::update(mainWindow);
    register_layout::Search accountSearch={mainWindow,nullptr};
    EnumChildWindows(mainWindow,register_layout::findAccount,(LPARAM)&accountSearch);
    account_view::update(accountSearch.account,AccountName());
    HWND found=nullptr;EnumChildWindows(mainWindow,FindEditor,(LPARAM)&found);
    if(!found)return;
    if(found!=editor)Attach(found);
    else {Layout();UpdatePreview();}
    if(openingDraft && draftForm==GetParent(found) && OnScreen(found))openingDraft=false;
}

static void RegisterButton(HWND source){
    wchar_t cls[32]={};
    GetClassNameW(source,cls,ARRAYSIZE(cls));
    if(wcscmp(cls,L"ClassMoneyPushbutton")!=0)return;
    if(editor && source==GetDlgItem(editor,28)){EndDraft();return;}
    HWND form=GetParent(source);
    GetClassNameW(form,cls,ARRAYSIZE(cls));
    if(wcscmp(cls,L"ClassReg")!=0)return;
    auto name=Read(source);
    if(name==L"N&ovo" || name==L"Novo"){
        BeginDraft(form);
        if(!busy && IsWindow(number))TextIfChanged(number,L"1");
    }else if((name==L"Edi&tar" || name==L"Editar") && form==draftForm)EndDraft();
}

extern "C" __declspec(dllexport) LRESULT CALLBACK MoneyHook(int code,WPARAM wp,LPARAM lp) {
    // Fail closed even if a caller passes a global hook by mistake.
    if(!GetModuleHandleW(L"mnyob99.dll") ||
       (!GetModuleHandleW(L"MoneyPOC.exe") && !GetModuleHandleW(L"MSMONEY.EXE")))
        return CallNextHookEx(nullptr,code,wp,lp);
    if(code>=0 && started){
        account_view::install();
        auto command=(CWPSTRUCT*)lp;
        if(command->hwnd==mainWindow && command->message==WM_DESTROY){
            batchRunning=false;
            EndDraft();
            ReleaseReservation();
        }
        if(command->message==WM_COMMAND && HIWORD(command->wParam)==BN_CLICKED && command->lParam)
            RegisterButton((HWND)command->lParam);
    }
    if(code>=0 && !started && !initializing){
        initializing=true;
        EnumWindows(FindMain,(LPARAM)&mainWindow);
        if(mainWindow){
            started=true;
            folder=StateDirectory();
            int argc=0;LPWSTR* args=CommandLineToArgvW(GetCommandLineW(),&argc);
            if(args){
                if(argc>1){
                    wchar_t full[32768];
                    DWORD length=GetFullPathNameW(args[1],32768,full,nullptr);
                    if(length && length<32768)basePath=full;
                }
                LocalFree(args);
            }
            auto name=basePath.substr(basePath.find_last_of(L"\\/")+1);auto dot=name.find_last_of(L".");if(dot!=std::wstring::npos)name.resize(dot);initialTitle=name+L" - Money 100";
            if(folder.empty() || basePath.empty())return CallNextHookEx(nullptr,code,wp,lp);
            inputHook=SetWindowsHookExW(WH_GETMESSAGE,InputHook,module,GetCurrentThreadId());
            focusHook=SetWindowsHookExW(WH_CBT,FocusHook,module,GetCurrentThreadId());
            if(inputHook && focusHook && register_display::install(GetModuleHandleW(L"mnyob99.dll")) &&
               SetTimer(mainWindow,0x4D393950,500,Tick)){
                ApplyWindowIcons(mainWindow);
                Tick(nullptr,0,0,0);
                auto eventName=L"Local\\MoneyParcelasReady-"+std::to_wstring(GetCurrentProcessId());
                HANDLE ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,eventName.c_str());
                if(ready){SetEvent(ready);CloseHandle(ready);}
            }
        }
        else initializing=false;
    }
    return CallNextHookEx(nullptr,code,wp,lp);
}

BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){module=instance;DisableThreadLibraryCalls(instance);}
    return TRUE;
}
