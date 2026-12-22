#pragma once
#include <shellapi.h>
#include "journal_store.h"
#include "purchase_review.h"
#include "reference_number.h"
#include "purchase_memo.h"

static bool busy=false,internalSave=false,saveQueued=false;
static std::wstring initialTitle;
static ULONGLONG lastCompleted=0;
static const UINT SaveMessage=WM_APP+0x639;
static HWND optionsButton=nullptr;
struct Options{bool card=false;bool exists=false;};
using Batch=installments::Batch;
static std::wstring Read(HWND w){return IsWindow(w)?WindowText(w):L"";}
static bool MatchesInitialTitle(){return Money100Title(Read(mainWindow))==initialTitle;}
static bool OnScreen(HWND w){if(!IsWindow(w) || !IsWindowVisible(w))return false;RECT r,c;if(!GetWindowRect(w,&r)||IsRectEmpty(&r))return false;MapWindowPoints(nullptr,mainWindow,(POINT*)&r,2);GetClientRect(mainWindow,&c);return r.left>=0 && r.top>=0 && r.left<c.right && r.top<c.bottom;}
static BOOL CALLBACK AccountControl(HWND w,LPARAM lp){if(GetDlgCtrlID(w)==2003 && IsWindowVisible(w) && !Read(w).empty()){*(HWND*)lp=w;return FALSE;}return TRUE;}
static std::wstring AccountName(){HWND w=nullptr;EnumChildWindows(mainWindow,AccountControl,(LPARAM)&w);return Read(w);}
static std::wstring Account(){auto text=AccountName();if(text.empty())throw std::runtime_error("Não foi possível identificar a conta.");return text;}
// Novo belongs to the register form. Money can replace its editor child while
// opening a transaction. A recycled window handle must not inherit permission.
static HWND draftForm=nullptr;
static std::wstring draftAccount;
static bool openingDraft=false;
static constexpr wchar_t draftMark[]=L"MoneyParcelas.NewDebit";
static void EndDraft(){
    if(draftForm && GetPropW(draftForm,draftMark)==&draftForm)RemovePropW(draftForm,draftMark);
    draftForm=nullptr;draftAccount.clear();openingDraft=false;
}
static void BeginDraft(HWND form){
    EndDraft();
    if(!form || !IsChild(mainWindow,form))return;
    auto account=AccountName();
    if(account.empty() || !SetPropW(form,draftMark,&draftForm))return;
    draftForm=form;draftAccount=account;openingDraft=true;
}
static std::wstring Settings(){return folder+L"\\parcelas-settings.ini";}
static std::wstring AccountKey(){return installments::journalKey(basePath,Account());}
// Older fixed-closing settings are intentionally ignored for new purchases.
// Pending journals keep their already reviewed dates and original version.
static Options LoadOptions(const installments::AccountJournals& journals){
    auto path=Settings();
    auto read=[&](const std::wstring& key){
        Options o;
        o.exists=GetPrivateProfileIntW(key.c_str(),L"configured",0,path.c_str())==1;
        o.card=GetPrivateProfileIntW(key.c_str(),L"card",0,path.c_str())==1;
        return o;
    };
    auto current=read(journals.stableKey);
    if(current.exists)return current;
    for(const auto& key:journals.settingsKeys){
        auto legacy=read(key);
        if(!legacy.exists)continue;
        if(current.exists && current.card!=legacy.card)return {};
        current=legacy;
    }
    return current;
}
static INT_PTR CALLBACK OptionsDialog(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto o=(Options*)GetWindowLongPtrW(w,DWLP_USER);
    if(m==WM_INITDIALOG){
        o=(Options*)lp;SetWindowLongPtrW(w,DWLP_USER,lp);
        CheckRadioButton(w,1001,1002,o->card?1002:1001);return TRUE;
    }
    if(m==WM_COMMAND && LOWORD(wp)==IDOK){o->card=IsDlgButtonChecked(w,1002)==BST_CHECKED;EndDialog(w,IDOK);return TRUE;}
    if(m==WM_COMMAND && LOWORD(wp)==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}return FALSE;
}
static bool Configure(const installments::AccountJournals& journals){
    if(busy)return false;inputActive=false;
    auto o=LoadOptions(journals);if(DialogBoxParamW(module,MAKEINTRESOURCEW(101),mainWindow,OptionsDialog,(LPARAM)&o)!=IDOK)return false;
    auto key=AccountKey(),path=Settings();
    auto put=[&](const wchar_t* name,int value){if(!WritePrivateProfileStringW(key.c_str(),name,std::to_wstring(value).c_str(),path.c_str()))throw std::runtime_error("Falha ao salvar opções.");};
    put(L"card",o.card);put(L"configured",1);return true;
}
static std::wstring JournalPath(const std::wstring& key){return folder+L"\\lote-"+key+L".ini";}
static void Checkpoint(const Batch& b){
    const auto value=installments::journalText(b,basePath);
    auto path=JournalPath(b.key),tmp=path+L".tmp";
    HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_FLAG_WRITE_THROUGH,nullptr);
    if(f==INVALID_HANDLE_VALUE)throw std::runtime_error("Não foi possível reservar o lote em disco. Nenhuma parcela seguinte foi enviada.");
    WORD bom=0xfeff;DWORD n=0;bool ok=WriteFile(f,&bom,2,&n,nullptr)&&n==2;
    DWORD bytes=(DWORD)(value.size()*2);ok=ok&&WriteFile(f,value.data(),bytes,&n,nullptr)&&n==bytes&&FlushFileBuffers(f);CloseHandle(f);
    if(!ok || !MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Falha ao persistir andamento. Confira os lançamentos antes de continuar.");
}
static Batch LoadBatch(const std::wstring& key){
    auto path=JournalPath(key);
    auto read=[&](const wchar_t* name){return installments::journalValue(path,name);};
    return installments::readBatch(read,basePath,Account(),key);
}
static std::wstring PendingDraftInstructions(const Batch& b){
    return L"Existe um lote interrompido nesta conta.\n\nFavorecido: "+b.payee+
        L"\nParcelas confirmadas pelo controle: "+std::to_wstring(b.confirmed)+L" de "+std::to_wstring(b.rows.size())+
        (b.phase==L"attempt"?L"\nA próxima parcela exige conferência na movimentação.":L"")+
        L"\n\nPara conferir e retomar com segurança:\n"
        L"1. Feche este aviso e clique em Cancelar no formulário do lançamento atual.\n"
        L"2. Na aba de débito, clique em Novo.\n"
        L"3. Deixe Número, Favorecido, Categoria, Memo e Montante vazios. A Data pode permanecer.\n"
        L"4. Clique em ... ao lado de Parcelas e confira o lote antes de retomar.\n\n"
        L"Se apenas Número estiver preenchido, o botão ... pedirá confirmação antes de limpar esse campo.\n\n"
        L"Não lance a compra inteira novamente e não apague o registro do lote. Nenhum lançamento foi alterado por este aviso.";
}
static BOOL CALLBACK FindNew(HWND w,LPARAM p){wchar_t cls[100];GetClassNameW(w,cls,100);if(wcscmp(cls,L"ClassMoneyPushbutton")==0 && IsWindowVisible(w) && IsWindowEnabled(w) && (Read(w)==L"N&ovo" || Read(w)==L"Novo")){*(HWND*)p=w;return FALSE;}return TRUE;}
static bool NewDebit(){
    if(!draftForm || GetParent(editor)!=draftForm || GetPropW(draftForm,draftMark)!=&draftForm ||
       !OnScreen(editor) || OnScreen(GetDlgItem(editor,7)) || OnScreen(GetDlgItem(editor,3)))return false;
    for(int id:{2,4,8,10,27})if(!OnScreen(GetDlgItem(editor,id)))return false;
    return AccountName()==draftAccount;
}
static bool RecoveryDraftFieldsEmpty(){
    if(!NewDebit())return false;
    for(int id:{2,8,10})if(!Read(GetDlgItem(editor,id)).empty())return false;
    auto value=Read(GetDlgItem(editor,4));
    return value.empty() || value==L"0" || value==L"0,0" || value==L"0,00";
}
static bool BlankRecoveryDraft(){
    return RecoveryDraftFieldsEmpty() && Read(GetDlgItem(editor,0)).empty();
}
static void NewEditor(){
    if(!OnScreen(editor)){
        HWND button=nullptr;EnumChildWindows(mainWindow,FindNew,(LPARAM)&button);
        if(!button)throw std::runtime_error("O Money não disponibilizou Novo. Confira a conta antes de retomar.");
        SendMessageW(GetParent(button),WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(button),0),(LPARAM)button);
    }
    if(!NewDebit())throw std::runtime_error("Abra um NOVO débito simples. Linhas existentes, créditos e transferências não podem receber um lote.");
}
static void Field(int id,const std::wstring& value){
    HWND w=GetDlgItem(editor,id);if(!w)throw std::runtime_error("Controle nativo indisponível.");
    SetFocus(w);
    HWND child=GetDlgItem(w,1001);
    if(child){
        SetFocus(child);SendMessageW(child,EM_SETSEL,0,-1);
        SendMessageW(child,WM_CHAR,VK_BACK,1);
        for(wchar_t c:value)SendMessageW(child,WM_CHAR,c,1);
    }else SetWindowTextW(w,value.c_str());
    if(id==0?!installments::sameReference(value,Read(w)):Read(w)!=value)
        throw std::runtime_error("O Money não aceitou o texto no campo nativo.");

}
static void NativeCommit(){
    HWND insert=GetDlgItem(editor,27);SetFocus(insert);internalSave=true;
    SendMessageW(editor,WM_COMMAND,MAKEWPARAM(27,0),(LPARAM)insert);
    internalSave=false;
    if(!IsWindow(mainWindow) || OnScreen(editor))throw std::runtime_error("O Money não concluiu a gravação. O lote foi interrompido para conferência.");
}
static INT_PTR CALLBACK Review(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_INITDIALOG){
        const auto* summary=(const std::wstring*)lp;
        HWND text=GetDlgItem(w,1007);
        SendMessageW(text,EM_SETLIMITTEXT,summary->size()+1,0);
        if(!SetWindowTextW(text,summary->c_str()) || (size_t)GetWindowTextLengthW(text)!=summary->size()){
            EndDialog(w,IDCANCEL);
            MessageBoxW(mainWindow,L"O Money não conseguiu exibir a conferência completa.",L"Conferir parcelamento",MB_ICONWARNING);
        }
        return TRUE;
    }
    if(m==WM_COMMAND && (LOWORD(wp)==IDOK || LOWORD(wp)==IDCANCEL)){EndDialog(w,LOWORD(wp));return TRUE;}
    return FALSE;
}
static bool Approved(const std::wstring& summary){
    return DialogBoxParamW(module,MAKEINTRESOURCEW(102),mainWindow,Review,(LPARAM)&summary)==IDOK;
}
static Batch activeBatch;
static int batchStep=0;
static bool stepping=false;
static bool batchRunning=false;
static HANDLE runningReservation=INVALID_HANDLE_VALUE;
static void ReleaseReservation(){
    if(runningReservation!=INVALID_HANDLE_VALUE){CloseHandle(runningReservation);runningReservation=INVALID_HANDLE_VALUE;}
}
static BOOL CALLBACK DismissBatchRecurrence(HWND w,LPARAM){
    // Decline only Money's recurring-payment suggestion for the purchase being
    // committed. Do not change its global preference or dismiss other alerts.
    if(!internalSave || !busy || !IsWindowVisible(w) || GetWindow(w,GW_OWNER)!=mainWindow)return TRUE;
    // v3 deliberately shares the purchase reference across installments. Accept
    // only this exact warning while committing the verified current batch row.
    const auto index=(size_t)activeBatch.confirmed;
    if(activeBatch.version>=3 && index<activeBatch.rows.size() && Read(w)==L"Microsoft Money" &&
       !activeBatch.numberPrefix.empty() &&
       Read(GetDlgItem(w,3171))==L"'"+Read(GetDlgItem(editor,0))+L"' já foi usado como um número de pagamento nesta conta. Deseja usá-lo novamente?" &&
       installments::sameReference(installments::storedRowNumber(activeBatch,index),Read(GetDlgItem(editor,0))) &&
       Read(GetDlgItem(editor,8))==installments::rowMemo(activeBatch,index) && GetDlgItem(w,3170) && GetDlgItem(w,1) && GetDlgItem(w,2)){
        PostMessageW(w,WM_COMMAND,MAKEWPARAM(1,BN_CLICKED),(LPARAM)GetDlgItem(w,1));return TRUE;
    }
    if(Read(w)!=L"Transação recorrente detectada" || index>=activeBatch.rows.size() ||
       activeBatch.phase!=L"attempt" || activeBatch.payee.empty() ||
       !GetDlgItem(w,3151) || !GetDlgItem(w,1) || !GetDlgItem(w,2))return TRUE;
    // NativeCommit is synchronous. Money can close the editor before asking
    // about the row already verified and checkpointed in this call.
    if(OnScreen(GetDlgItem(editor,8)) &&
       (Read(GetDlgItem(editor,2))!=activeBatch.payee ||
        Read(GetDlgItem(editor,8))!=installments::rowMemo(activeBatch,index)))return TRUE;
    const auto text=Read(GetDlgItem(w,3144));
    const std::wstring question=L"Deseja adicionar ";
    const auto start=text.find(question);
    if(start==std::wstring::npos)return TRUE;
    const auto payeeStart=start+question.size();
    const auto expected=activeBatch.payee+L" para R$";
    if(text.compare(payeeStart,expected.size(),expected)!=0)return TRUE;
    const auto valueStart=text.find_first_not_of(L" \t\u00a0\u202f",payeeStart+expected.size());
    if(valueStart==std::wstring::npos)return TRUE;
    const auto end=text.find(L" ao local 'Contas a pagar e depósitos', como uma transação recorrente",valueStart);
    long long cents=0;
    if(end!=std::wstring::npos && installments::money(text.substr(valueStart,end-valueStart),cents) &&
       cents==activeBatch.rows[index].cents){
        PostMessageW(w,WM_COMMAND,MAKEWPARAM(2,BN_CLICKED),(LPARAM)GetDlgItem(w,2));
    }
    return TRUE;
}
static void CALLBACK BatchTick(HWND,UINT,UINT_PTR,DWORD){
    if(!batchRunning || !busy)return;
    if(internalSave)EnumThreadWindows(GetCurrentThreadId(),DismissBatchRecurrence,0);
    if(stepping)return;
    stepping=true;
    auto& b=activeBatch;size_t i=b.confirmed;
    try{
        if(Account()!=b.account || !MatchesInitialTitle())throw std::runtime_error("A conta ou a base foi alterada durante o lote.");
        if(i>=b.rows.size()){
            batchRunning=false;KillTimer(mainWindow,0x4D393951);b.phase=L"done";Checkpoint(b);ReleaseReservation();
            TextIfChanged(number,L"1");lastCompleted=GetTickCount64();busy=false;EndDraft();stepping=false;
            MessageBoxW(mainWindow,(std::to_wstring(b.confirmed)+L" parcelas gravadas na conta "+b.account+L".\nConfira a movimentação e os vencimentos.").c_str(),L"Parcelamento concluído",MB_ICONINFORMATION);return;
        }
        if(batchStep>0 && !NewDebit())throw std::runtime_error("O lançamento aberto mudou. Confira a conta antes de retomar.");
        switch(batchStep){
        case 0:
            NewEditor();
            if(b.version>=2){
                HWND nativeNumber=GetDlgItem(editor,0);
                auto limit=(size_t)SendMessageW(nativeNumber,EM_GETLIMITTEXT,0,0);
                if(!IsWindow(nativeNumber) || installments::storedRowNumber(b,b.rows.size()-1).size()>limit)
                    throw std::runtime_error("O Número com a parcela ultrapassa o limite nativo do Money. Nenhuma parcela seguinte foi enviada.");
            }
            break;
        case 1:Field(2,b.payee);break;
        case 2:Field(10,b.category);break;
        case 3:Field(8,installments::rowMemo(b,i));break;
        case 4:Field(1,installments::dateText(b.rows[i].date));break;
        case 5:if(b.version>=2)Field(0,installments::storedRowNumber(b,i));break;
        case 6:Field(4,installments::currency(b.rows[i].cents).substr(3));SetFocus(GetDlgItem(editor,27));break;
        case 7:{
            if(b.version>=2 && !installments::sameReference(installments::storedRowNumber(b,i),Read(GetDlgItem(editor,0))))throw std::runtime_error("O Money alterou o Número; parcela não enviada.");
            if(Read(GetDlgItem(editor,2))!=b.payee)throw std::runtime_error("O Money alterou o favorecido; parcela não enviada.");
            if(Read(GetDlgItem(editor,10))!=b.category)throw std::runtime_error("O Money alterou a categoria; parcela não enviada.");
            if(Read(GetDlgItem(editor,8))!=installments::rowMemo(b,i) || !installments::equal(installments::parseDate(Read(GetDlgItem(editor,1))),b.rows[i].date))throw std::runtime_error("O Money alterou memo ou data; parcela não enviada.");
            long long actual=0;if(!installments::money(Read(amount),actual)||actual!=b.rows[i].cents)throw std::runtime_error("O montante nativo divergiu da parcela.");
            if(!CurrentDatabaseMatches())throw std::runtime_error("O arquivo aberto mudou. Reabra a base correta antes de retomar o lote.");
            b.phase=L"attempt";Checkpoint(b);NativeCommit();
            b.confirmed=(int)i+1;b.phase=L"confirmed";Checkpoint(b);batchStep=-1;break;
        }}
        ++batchStep;stepping=false;
    }catch(const std::exception& error){
        batchRunning=false;KillTimer(mainWindow,0x4D393951);internalSave=false;ReleaseReservation();
        if(batchStep>0 && NewDebit() && MatchesInitialTitle() && CurrentDatabaseMatches()){
            HWND accountControl=nullptr;EnumChildWindows(mainWindow,AccountControl,(LPARAM)&accountControl);
            if(Read(accountControl)==b.account){
                HWND cancel=GetDlgItem(editor,28);SendMessageW(editor,WM_COMMAND,MAKEWPARAM(28,0),(LPARAM)cancel);
            }
        }
        EndDraft();busy=false;stepping=false;
        auto message=errorText(error);MessageBoxW(mainWindow,message.c_str(),L"Parcelamento interrompido",MB_ICONWARNING);
    }
}
static void RunBatch(const Batch& b,installments::JournalReservation& reservation){
    activeBatch=b;batchStep=0;busy=true;inputActive=false;
    if(!SetTimer(mainWindow,0x4D393951,100,BatchTick)){busy=false;throw std::runtime_error("Não foi possível iniciar a gravação.");}
    runningReservation=reservation.release();batchRunning=true;
}
static void SaveInstallments(){
    saveQueued=false;if(busy || GetTickCount64()-lastCompleted<1500)return;
    try{
        if(!MatchesInitialTitle() || !CurrentDatabaseMatches())throw std::runtime_error("Reabra o Money pelo lançador para esta base antes de parcelar.");
        if(!NewDebit())throw std::runtime_error("Abra um NOVO débito simples antes de parcelar. Linhas existentes, créditos e transferências não podem receber um lote.");
        auto account=Account();
        installments::JournalReservation reservation(folder,basePath,account);
        const auto journals=installments::findAccountJournals(folder,basePath,account);
        if(!journals.pendingKey.empty()){
            auto b=LoadBatch(journals.pendingKey);
            MessageBoxW(mainWindow,PendingDraftInstructions(b).c_str(),L"Parcelamento interrompido",MB_ICONWARNING);
            return;
        }
        int count=0;long long total=0;
        if(!installments::count(Read(number),count)||count<2||!installments::money(Read(amount),total)||total<count)throw std::runtime_error("Informe de 2 a 600 parcelas e um montante de pelo menos um centavo por parcela.");
        Batch b;b.key=journals.stableKey;b.account=account;b.payee=Read(GetDlgItem(editor,2));b.category=Read(GetDlgItem(editor,10));b.memo=installments::newPurchaseMemo(Read(GetDlgItem(editor,8)));b.numberPrefix=Read(GetDlgItem(editor,0));
        b.fileIdentity=installments::journalFileObject(basePath);
        if(!register_display::ready)throw std::runtime_error("A exibição das parcelas ainda não está ativa nesta versão de teste. Nenhuma parcela foi enviada.");
        if(b.memo.find(L"[P99:")!=std::wstring::npos)throw std::runtime_error("Este Memo já contém uma identificação de parcela. Confira o lançamento antes de criar outro lote.");
        if(b.payee.empty() || b.category.empty() || b.category[0]==L'[' || b.category.rfind(L"Transfer",0)==0)throw std::runtime_error("Preencha favorecido e uma categoria de despesa existente. Transferências não devem ser parceladas por este fluxo.");
        auto entered=installments::parseDate(Read(GetDlgItem(editor,1)));
        HWND nativeNumber=GetDlgItem(editor,0);
        if(!IsWindow(nativeNumber))throw std::runtime_error("Campo Número indisponível no Money.");
        const auto limit=(size_t)SendMessageW(nativeNumber,EM_GETLIMITTEXT,0,0);
        if(b.numberPrefix.size()>limit)throw std::runtime_error("O texto ultrapassa o limite do campo Número do Money.");
        GUID guid;if(FAILED(CoCreateGuid(&guid)))throw std::runtime_error("Não foi possível criar identificador do lote.");wchar_t id[48];StringFromGUID2(guid,id,48);b.id=installments::journalHash(id).substr(0,12);
        INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_LISTVIEW_CLASSES};
        if(!InitCommonControlsEx(&controls))throw std::runtime_error("Não foi possível abrir a lista de parcelas.");
        PurchaseReview review{b,total,count,entered,LoadOptions(journals).card};
        inputActive=false;busy=true;
        auto answer=DialogBoxParamW(module,MAKEINTRESOURCEW(103),mainWindow,PurchaseDialog,reinterpret_cast<LPARAM>(&review));
        busy=false;
        if(answer==-1)throw std::runtime_error("Não foi possível abrir a conferência das parcelas.");
        if(answer!=IDOK)return;
        if(!CurrentDatabaseMatches() || Account()!=b.account || !NewDebit())throw std::runtime_error("A base, conta ou lançamento aberto mudou durante a conferência. Nenhuma parcela foi enviada.");
        if(!installments::findAccountJournals(folder,basePath,b.account).pendingKey.empty())
            throw std::runtime_error("Surgiu um lote pendente durante a conferência. Confira o andamento antes de continuar.");
        Checkpoint(b);RunBatch(b,reservation);
    }catch(const std::exception& error){busy=false;internalSave=false;auto message=errorText(error);MessageBoxW(mainWindow,message.c_str(),L"Parcelamento interrompido",MB_ICONWARNING);}
}
static void OpenOptions(){
    if(busy)return;try{
        if(!MatchesInitialTitle() || !CurrentDatabaseMatches())throw std::runtime_error("Reabra o Money pelo lançador para esta base antes de configurar ou retomar parcelas.");
        auto account=Account();
        installments::JournalReservation reservation(folder,basePath,account);
        const auto journals=installments::findAccountJournals(folder,basePath,account);
        if(!journals.pendingKey.empty()){
            auto b=LoadBatch(journals.pendingKey);
                if(RecoveryDraftFieldsEmpty() && !Read(GetDlgItem(editor,0)).empty()){
                    const HWND recoveryEditor=editor;
                    const auto reference=Read(GetDlgItem(editor,0));
                    auto message=L"O novo débito está vazio, mas o campo Número contém: "+reference+
                        L"\n\nA recuperação usa os números já conferidos do lote pendente. Deseja limpar somente o Número deste novo rascunho e continuar?\n\n"
                        L"Nenhuma transação já gravada será alterada. Se escolher Não, o rascunho será preservado.";
                    if(MessageBoxW(mainWindow,message.c_str(),L"Preparar recuperação",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
                    if(editor!=recoveryEditor || !CurrentDatabaseMatches() || Account()!=b.account ||
                       !RecoveryDraftFieldsEmpty() || Read(GetDlgItem(editor,0))!=reference)
                        throw std::runtime_error("O novo rascunho, a conta ou a base mudou. Nenhum campo foi limpo e o lote continua pendente.");
                    Field(0,L"");
                }
                if(!BlankRecoveryDraft()){
                    MessageBoxW(mainWindow,PendingDraftInstructions(b).c_str(),L"Opções de parcelamento",MB_ICONWARNING);
                    return;
                }
                inputActive=false;
                if(b.phase==L"attempt"){
                    const auto& row=b.rows[b.confirmed];
                    auto message=L"Confira se esta parcela já consta na movimentação de "+b.account+L".\n\n"+b.payee+L"   "+installments::rowNumber(b,b.confirmed)+L"\n"+installments::dateText(row.date)+L"   "+installments::currency(row.cents)+L"\nMemo: "+installments::rowMemo(b,b.confirmed)+L"\n\nSim: está gravada exatamente uma vez.\nNão: conferi e ela está ausente.\nCancelar: voltar para conferir.";
                    int choice=MessageBoxW(mainWindow,message.c_str(),L"Conferência obrigatória da parcela",MB_YESNOCANCEL|MB_ICONWARNING|MB_DEFBUTTON3);
                    if(choice!=IDYES && choice!=IDNO)return;
                    if(!CurrentDatabaseMatches() || Account()!=b.account)throw std::runtime_error("A base ou a conta mudou durante a conferência. O lote continua pendente.");
                    if(choice==IDYES)++b.confirmed;
                    b.phase=L"confirmed";Checkpoint(b);
                }
                auto summary=installments::batchSummary(b)+L"\r\nConfirme que as parcelas indicadas como já aceitas continuam presentes. Só as restantes serão enviadas.";
                if(Approved(summary)){
                    if(!CurrentDatabaseMatches() || Account()!=b.account || !BlankRecoveryDraft())throw std::runtime_error("A base, conta ou lançamento aberto mudou durante a conferência. O lote continua pendente.");
                    RunBatch(b,reservation);
                }
                return;
        }
        Configure(journals);
    }catch(const std::exception& e){busy=false;auto text=errorText(e);MessageBoxW(mainWindow,text.c_str(),L"Opções de parcelamento",MB_ICONWARNING);}
}
