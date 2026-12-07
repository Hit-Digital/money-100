#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <filesystem>
#include <string>
#include <stdexcept>
#include "setup_resources.h"
#include "error_text.h"
namespace fs=std::filesystem;
static void drawSetupHeader(HWND dialog,const DRAWITEMSTRUCT& item){
    HDC dc=item.hDC;
    const RECT& rect=item.rcItem;
    const int height=rect.bottom-rect.top;
    const int padding=height/4;
    const int saved=SaveDC(dc);
    SetDCBrushColor(dc,RGB(32,32,32));
    FillRect(dc,&rect,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
    HINSTANCE instance=reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog,GWLP_HINSTANCE));
    HRSRC resource=FindResourceW(instance,MAKEINTRESOURCEW(IDB_HIT_LOGO),RT_BITMAP);
    auto bitmap=static_cast<const BITMAPINFO*>(LockResource(LoadResource(instance,resource)));
    if(bitmap){
        const auto& header=bitmap->bmiHeader;
        const int h=height-2*padding;
        const int w=MulDiv(h,header.biWidth,header.biHeight);
        // The embedded, uncompressed 24-bit DIB has no color table.
        const auto pixels=reinterpret_cast<const BYTE*>(bitmap)+header.biSize;
        SetStretchBltMode(dc,HALFTONE);
        SetBrushOrgEx(dc,0,0,nullptr);
        StretchDIBits(dc,rect.left+padding,rect.top+padding,w,h,0,0,header.biWidth,header.biHeight,
            pixels,bitmap,DIB_RGB_COLORS,SRCCOPY);
    }
    RECT title=rect;
    title.right-=padding;
    SelectObject(dc,reinterpret_cast<HFONT>(SendMessageW(dialog,WM_GETFONT,0,0)));
    SetTextColor(dc,RGB(255,255,255));
    SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,L"Money 100",-1,&title,DT_RIGHT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
    RestoreDC(dc,saved);
}
static INT_PTR CALLBACK setupDialog(HWND dialog,UINT message,WPARAM wp,LPARAM lp){
    if(message==WM_INITDIALOG){
        auto instance=reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(dialog,GWLP_HINSTANCE));
        SendMessageW(dialog,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(LoadIconW(instance,MAKEINTRESOURCEW(IDI_MONEY_PARCELAS))));
        if(lp){
            SetWindowTextW(dialog,L"Instalação concluída");
            SetDlgItemTextW(dialog,IDC_SETUP_BODY,L"Abra o atalho Money 100 na Área de Trabalho. Na primeira abertura, selecione o Money 99 e o arquivo financeiro (.mny), se solicitado. A extensão cria uma cópia de segurança.\r\n\r\nPara escolher outro arquivo, abra o menu Iniciar e selecione Money 100 → Trocar arquivo ou instalação.");
            HWND cancel=GetDlgItem(dialog,IDCANCEL);
            RECT place{};
            GetWindowRect(cancel,&place);
            MapWindowPoints(nullptr,dialog,reinterpret_cast<POINT*>(&place),2);
            ShowWindow(cancel,SW_HIDE);
            SetWindowPos(GetDlgItem(dialog,IDOK),nullptr,place.left,place.top,0,0,SWP_NOSIZE|SWP_NOZORDER);
            SetDlgItemTextW(dialog,IDOK,L"&Concluir");
        }
        return TRUE;
    }
    if(message==WM_DRAWITEM && wp==IDC_SETUP_HEADER){
        drawSetupHeader(dialog,*reinterpret_cast<const DRAWITEMSTRUCT*>(lp));
        return TRUE;
    }
    if(message==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)){
        EndDialog(dialog,LOWORD(wp));
        return TRUE;
    }
    return FALSE;
}
static void check(bool value){if(!value)throw std::runtime_error("Não foi possível concluir a instalação. Feche o Money e tente novamente.");}
static void extract(HINSTANCE module,int id,const fs::path& output){
    HRSRC resource=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);check(resource!=nullptr);
    DWORD size=SizeofResource(module,resource);void* bytes=LockResource(LoadResource(module,resource));check(bytes && size);
    HANDLE file=CreateFileW(output.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_FLAG_WRITE_THROUGH,nullptr);check(file!=INVALID_HANDLE_VALUE);
    DWORD written=0;bool ok=WriteFile(file,bytes,size,&written,nullptr) && written==size && FlushFileBuffers(file);CloseHandle(file);check(ok);
}
static bool replace(const fs::path& from,const fs::path& to){
    return MoveFileExW(from.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
}
static void removeIfPresent(const fs::path& path){
    if(DeleteFileW(path.c_str()))return;
    auto error=GetLastError();
    check(error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND);
}
static void updateProgram(HINSTANCE module,const fs::path& bin){
    const auto exe=bin/L"Money 100.exe", dll=bin/L"MoneyParcelas.dll";
    const auto newExe=bin/L"Money 100.exe.novo", newDll=bin/L"MoneyParcelas.dll.novo";
    const auto oldExe=bin/L"Money 100.exe.anterior", oldDll=bin/L"MoneyParcelas.dll.anterior";
    const auto previous=fs::exists(exe)?exe:bin/L"Money com Parcelas.exe";
    const bool hadExe=fs::exists(previous), hadDll=fs::exists(dll);
    try{
        extract(module,201,newExe);
        extract(module,202,newDll);
        if(hadExe && hadDll)check(CopyFileW(dll.c_str(),oldDll.c_str(),FALSE)!=FALSE);
        // Keep the shortcut unavailable until both matching payloads are in
        // place. A power loss in this window is repaired by running setup again.
        if(hadExe)check(replace(previous,oldExe));
        if(!replace(newDll,dll)){
            if(hadExe)check(replace(oldExe,previous));
            check(false);
        }
        if(!replace(newExe,exe)){
            if(hadExe && hadDll)check(replace(oldDll,dll));
            else if(!hadDll)removeIfPresent(dll);
            if(hadExe)check(replace(oldExe,previous));
            check(false);
        }
    }catch(...){
        DeleteFileW(newExe.c_str());
        DeleteFileW(newDll.c_str());
        throw;
    }
}
struct InstallMutex {
    HANDLE handle;
    explicit InstallMutex(bool test) : handle(CreateMutexW(nullptr,FALSE,test?L"Local\\MoneyParcelasSetupTest":L"Local\\MoneyParcelasLauncher")){
        DWORD error=GetLastError();
        if(!handle || error==ERROR_ALREADY_EXISTS){
            if(handle)CloseHandle(handle);
            throw std::runtime_error("Feche o Money 100 ou aguarde o outro instalador e tente novamente.");
        }
    }
    ~InstallMutex(){CloseHandle(handle);}
};
static fs::path special(int id){wchar_t path[MAX_PATH]={};check(SUCCEEDED(SHGetFolderPathW(nullptr,id,nullptr,SHGFP_TYPE_CURRENT,path)));return path;}
static void removeShortcuts(const fs::path& desktop,const fs::path& programs,const std::wstring& name){
    const auto link=name+L".lnk";
    removeIfPresent(desktop/link);
    const auto menu=programs/name;
    removeIfPresent(menu/link);
    for(auto item:{L"Trocar arquivo ou instalação.lnk",L"Trocar arquivo ou instalacao.lnk",L"Desinstalar.lnk"})removeIfPresent(menu/item);
    // Leave any shortcuts the user added to this folder in place.
    RemoveDirectoryW(menu.c_str());
}
static void removeLegacyProgram(const fs::path& bin){
    for(auto name:{L"Money com Parcelas.exe",L"Money com Parcelas.exe.novo",L"Money com Parcelas.exe.anterior"})removeIfPresent(bin/name);
}
static void shortcut(const fs::path& path,const fs::path& target,const wchar_t* args=L""){
    IShellLinkW* link=nullptr;check(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_IShellLinkW,(void**)&link)));
    bool ok=SUCCEEDED(link->SetPath(target.c_str())) && SUCCEEDED(link->SetArguments(args)) && SUCCEEDED(link->SetWorkingDirectory(target.parent_path().c_str()));
    if(ok)ok=SUCCEEDED(link->SetIconLocation(target.c_str(),-IDI_MONEY_PARCELAS));
    IPersistFile* persist=nullptr;if(ok)ok=SUCCEEDED(link->QueryInterface(IID_IPersistFile,(void**)&persist));if(ok)ok=SUCCEEDED(persist->Save(path.c_str(),TRUE));
    if(persist)persist->Release();link->Release();check(ok);
    SHChangeNotify(SHCNE_UPDATEITEM,SHCNF_PATHW,path.c_str(),nullptr);
}
int WINAPI wWinMain(HINSTANCE module,HINSTANCE,PWSTR,int){
    bool quiet=false,test=false,remove=false,valid=true;fs::path root;int argc=0;auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!args)return 1;
    for(int i=1;i<argc;++i){
        if(!_wcsicmp(args[i],L"/quiet"))quiet=true;
        else if(!_wcsicmp(args[i],L"/uninstall"))remove=true;
        else if(!_wcsicmp(args[i],L"/testdir") && i+1<argc && fs::path(args[i+1]).is_absolute()){
            test=true;root=args[++i];
        }else valid=false;
    }
    LocalFree(args);
    try{
        check(valid);
        InstallMutex active(test);
        if(root.empty())root=special(CSIDL_LOCAL_APPDATA)/L"MoneyParcelas";
        check(root.is_absolute() && root.has_filename());
        fs::path bin=root/L"Programa";
        const auto desktop=test?root/L"Desktop":special(CSIDL_DESKTOPDIRECTORY);
        const auto programs=test?root/L"Menu":special(CSIDL_PROGRAMS);
        if(remove){
            check(!test); // Never recursively delete a caller-provided path.
            for(auto name:{L"Money 100.exe",L"MoneyParcelas.dll",L"Money 100.exe.anterior",L"MoneyParcelas.dll.anterior",L"Money 100.exe.novo",L"MoneyParcelas.dll.novo"})removeIfPresent(bin/name);
            removeLegacyProgram(bin);
            removeShortcuts(desktop,programs,L"Money 100");
            removeShortcuts(desktop,programs,L"Money com Parcelas");
            auto result=RegDeleteTreeW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MoneyParcelas");
            check(result==ERROR_SUCCESS || result==ERROR_FILE_NOT_FOUND);
            if(!quiet)MessageBoxW(nullptr,L"Extensão removida. Seus arquivos financeiros, backups e histórico de lotes foram preservados.",L"Money 100",MB_ICONINFORMATION);return 0;
        }
        if(!quiet){
            auto choice=DialogBoxParamW(module,MAKEINTRESOURCEW(IDD_SETUP),nullptr,setupDialog,FALSE);
            check(choice!=-1);
            if(choice!=IDOK)return 0;
        }
        fs::create_directories(bin);fs::create_directories(root/L"Dados");
        updateProgram(module,bin);
        wchar_t own[MAX_PATH]={};GetModuleFileNameW(nullptr,own,MAX_PATH);auto uninstaller=root/L"Desinstalar.exe";
        if(!fs::exists(uninstaller) || !fs::equivalent(own,uninstaller)){
            auto temporary=root/L"Desinstalar.exe.novo";
            if(!CopyFileW(own,temporary.c_str(),FALSE) || !replace(temporary,uninstaller)){
                DeleteFileW(temporary.c_str());check(false);
            }
        }
        check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
        auto menu=programs/L"Money 100";
        if(test)fs::create_directories(desktop);
        fs::create_directories(menu);
        shortcut(desktop/L"Money 100.lnk",bin/L"Money 100.exe");
        shortcut(menu/L"Money 100.lnk",bin/L"Money 100.exe");
        shortcut(menu/L"Trocar arquivo ou instalação.lnk",bin/L"Money 100.exe",L"/configurar");
        removeIfPresent(menu/L"Trocar arquivo ou instalacao.lnk");
        shortcut(menu/L"Desinstalar.lnk",uninstaller,L"/uninstall");CoUninitialize();
        removeShortcuts(desktop,programs,L"Money com Parcelas");
        removeLegacyProgram(bin);
        if(!test){
            HKEY key=nullptr;check(RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MoneyParcelas",0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)==ERROR_SUCCESS);
            auto put=[&](const wchar_t* name,const std::wstring& value){check(RegSetValueExW(key,name,0,REG_SZ,(const BYTE*)value.c_str(),(DWORD)((value.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS);};
            put(L"DisplayName",L"Money 100");put(L"DisplayVersion",L"0.52");put(L"InstallLocation",root.wstring());
            put(L"DisplayIcon",L"\""+(bin/L"Money 100.exe").wstring()+L"\",0");put(L"UninstallString",L"\""+uninstaller.wstring()+L"\" /uninstall");RegCloseKey(key);
        }
        if(!quiet && DialogBoxParamW(module,MAKEINTRESOURCEW(IDD_SETUP),nullptr,setupDialog,TRUE)==-1)
            MessageBoxW(nullptr,L"Instalação concluída. Abra o atalho Money 100 na Área de Trabalho.",L"Money 100",MB_ICONINFORMATION);
        return 0;
    }catch(const std::exception& error){if(!quiet){auto message=errorText(error);MessageBoxW(nullptr,message.c_str(),L"Instalação interrompida",MB_ICONERROR);}return 1;}
}
