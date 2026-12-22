// The test desktop is never switched to or shown to the user. Only the Money
// acceptance, current-file registry value and user's dialog decisions are simulated.
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <filesystem>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static int recoveryAnswer = IDCANCEL;
static int prepareRecoveryAnswer = IDNO, prepareRecoveryQuestions = 0;
static void (*duringRecoveryPreparation)() = nullptr;
static int reviewAnswer = IDOK;
static int reviews = 0;
static int separateDialogs = 0, initialInterval = 0;
static std::vector<int> choices;
using Grid = std::vector<std::array<std::wstring, 3>>;
static std::vector<Grid> previews;
static bool gridValid = true;
static INT_PTR testPurchaseDialog(HINSTANCE module, HWND parent, LPARAM data);
static int uncertainQuestions = 0;
static std::wstring lastReview;
static std::wstring lastAlert;
static std::wstring reportedDatabase, switchFileAfterReview;
static HANDLE databaseFile = INVALID_HANDLE_VALUE;
static bool openTestDatabase(const std::wstring& path) {
    if (databaseFile != INVALID_HANDLE_VALUE) CloseHandle(databaseFile);
    databaseFile = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    reportedDatabase = path;
    return databaseFile != INVALID_HANDLE_VALUE;
}

static LSTATUS WINAPI readCurrentTestFile(HKEY root, LPCWSTR subKey, LPCWSTR name, DWORD flags,
    LPDWORD type, PVOID output, LPDWORD bytes) {
    if (root != HKEY_CURRENT_USER || !subKey || !name || flags != RRF_RT_REG_SZ
        || wcscmp(subKey, L"Software\\Microsoft\\Money\\7.0") != 0
        || wcscmp(name, L"CurrentFile") != 0 || reportedDatabase.empty()) return ERROR_FILE_NOT_FOUND;
    if (!bytes) return ERROR_INVALID_PARAMETER;
    const auto size = static_cast<DWORD>((reportedDatabase.size() + 1) * sizeof(wchar_t));
    const bool fits = *bytes >= size;
    *bytes = size;
    if (type) *type = REG_SZ;
    if (!output) return ERROR_SUCCESS;
    if (!fits) return ERROR_MORE_DATA;
    memcpy(output, reportedDatabase.c_str(), size);
    return ERROR_SUCCESS;
}

static int WINAPI answerMessage(HWND, LPCWSTR message, LPCWSTR, UINT flags) {
    lastAlert = message;
    if ((flags & MB_TYPEMASK) == MB_YESNO) {
        ++prepareRecoveryQuestions;
        if (duringRecoveryPreparation) duringRecoveryPreparation();
        return prepareRecoveryAnswer;
    }
    if ((flags & MB_TYPEMASK) == MB_YESNOCANCEL) {
        ++uncertainQuestions;
        return recoveryAnswer;
    }
    return IDOK;
}

static INT_PTR WINAPI answerDialog(HINSTANCE module, LPCWSTR resource, HWND parent, DLGPROC, LPARAM data) {
    if (resource == MAKEINTRESOURCEW(101)) { ++separateDialogs; return IDCANCEL; }
    if (resource != MAKEINTRESOURCEW(102) && resource != MAKEINTRESOURCEW(103)) return IDCANCEL;
    ++reviews;
    INT_PTR answer = reviewAnswer;
    if (resource == MAKEINTRESOURCEW(103)) answer = testPurchaseDialog(module, parent, data);
    else lastReview = *reinterpret_cast<const std::wstring*>(data);
    if (!switchFileAfterReview.empty()) {
        const bool opened = openTestDatabase(switchFileAfterReview);
        switchFileAfterReview.clear();
        if (!opened) return IDCANCEL;
    }
    return answer;
}

#define MessageBoxW answerMessage
#define DialogBoxParamW answerDialog
#define RegGetValueW readCurrentTestFile
#include "native_field.cpp"
#undef RegGetValueW
#undef DialogBoxParamW
#undef MessageBoxW

namespace fs = std::filesystem;
struct PostedRow {
    std::wstring reference, date, amount, memo, payee, category;
};
static std::vector<PostedRow> posted;
static HWND accountLabel;
static HWND registerForm;
enum class HostResponse { accept, reject, acceptAndLockJournal };
static HostResponse nextResponse = HostResponse::accept;
static HANDLE journalLock = INVALID_HANDLE_VALUE;
static bool durableAttempt = true;

static void require(bool condition, const char* failure) {
    if (!condition) throw std::runtime_error(failure);
}

static void readPreview(HWND window) {
    HWND list = GetDlgItem(window, 1011);
    const wchar_t* labels[] = {L"Número", L"Data", L"Valor"};
    Grid rows(ListView_GetItemCount(list));
    for (int col = 0; col < 3; ++col) {
        wchar_t buf[256]{};
        LVCOLUMNW header{};
        header.mask = LVCF_TEXT;
        header.pszText = buf;
        header.cchTextMax = 256;
        gridValid = gridValid && ListView_GetColumn(list, col, &header) && std::wstring(buf) == labels[col];
        for (size_t i = 0; i < rows.size(); ++i) {
            ListView_GetItemText(list, static_cast<int>(i), col, buf, 256);
            rows[i][col] = buf;
        }
    }
    gridValid = gridValid && (IsWindowEnabled(GetDlgItem(window, IDOK)) != FALSE) == !rows.empty();
    previews.push_back(std::move(rows));
}
static INT_PTR CALLBACK chooseInterval(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_APP + 1) {
        readPreview(window);
        for (int id : choices) {
            SendDlgItemMessageW(window, id, BM_CLICK, 0, 0);
            readPreview(window);
        }
        SendMessageW(window, WM_COMMAND, reviewAnswer, 0);
        if (reviewAnswer == IDOK && previews.back().empty()) SendMessageW(window, WM_COMMAND, IDCANCEL, 0);
        return TRUE;
    }
    auto result = PurchaseDialog(window, message, wp, lp);
    if (message == WM_INITDIALOG) {
        initialInterval = IsDlgButtonChecked(window, 1002) == BST_CHECKED ? 1002 : 1001;
        PostMessageW(window, WM_APP + 1, 0, 0);
    }
    return result;
}
static INT_PTR testPurchaseDialog(HINSTANCE instance, HWND parent, LPARAM data) {
    return DialogBoxParamW(instance, MAKEINTRESOURCEW(103), parent, chooseInterval, data);
}

static LRESULT CALLBACK hostProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message != WM_COMMAND) return DefWindowProcW(window, message, wp, lp);
    if (window == registerForm && LOWORD(wp) == 52) {
        RegisterButton(reinterpret_cast<HWND>(lp));
        ShowWindow(editor, SW_SHOWNOACTIVATE);
    } else if (window == editor && LOWORD(wp) == 28) {
        ShowWindow(editor, SW_HIDE);
    } else if (window == editor && LOWORD(wp) == 27) {
        if (internalSave) {
            try {
                const auto journal = LoadBatch(AccountKey());
                durableAttempt = durableAttempt && journal.phase == L"attempt"
                    && journal.confirmed == static_cast<int>(posted.size());
                if (nextResponse == HostResponse::acceptAndLockJournal)
                    journalLock = CreateFileW(JournalPath(journal.key).c_str(), GENERIC_READ,
                        FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            } catch (const std::exception&) {durableAttempt = false;}
        }
        if (nextResponse != HostResponse::reject) {
            posted.push_back({Read(GetDlgItem(editor, 0)), Read(GetDlgItem(editor, 1)),
                Read(amount), Read(GetDlgItem(editor, 8)), Read(GetDlgItem(editor, 2)),
                Read(GetDlgItem(editor, 10))});
            ShowWindow(editor, SW_HIDE);
        }
        nextResponse = HostResponse::accept;
    }
    return 0;
}

static void registerClass(const wchar_t* name, WNDPROC handler) {
    WNDCLASSW wc = {};
    wc.hInstance = module;
    wc.lpfnWndProc = handler;
    wc.lpszClassName = name;
    require(RegisterClassW(&wc) != 0, "register private class");
}

static HWND child(HWND parent, const wchar_t* cls, const wchar_t* caption, int id, int y) {
    HWND result = CreateWindowExW(0, cls, caption, WS_CHILD | WS_VISIBLE, 100, y, 280, 22,
        parent, reinterpret_cast<HMENU>(id), module, nullptr);
    require(result != nullptr, "create test control");
    return result;
}

static void createEditor() {
    HWND panel = CreateWindowExW(0, L"ClassRegisterEdit", L"", WS_CHILD | WS_VISIBLE,
        5, 80, 770, 450, registerForm, reinterpret_cast<HMENU>(51), module, nullptr);
    require(panel != nullptr, "create private form");
    int y = 5;
    for (int id : {0, 1, 2, 10, 8, 4}) {
        child(panel, L"EDIT", L"", id, y);
        y += 24;
    }
    SendMessageW(GetDlgItem(panel, 0), EM_SETLIMITTEXT, 12, 0);
    child(panel, L"BUTTON", L"Inserir", 27, 300);
    child(panel, L"BUTTON", L"Cancelar", 28, 330);
    Attach(panel);
}

static void setupForm() {
    module = GetModuleHandleW(nullptr);
    registerClass(L"ParcelasTestHost", hostProc);
    registerClass(L"ClassRegisterEdit", hostProc);
    registerClass(L"ClassMoneyPushbutton", DefWindowProcW);
    registerClass(L"ClassReg", hostProc);
    initialTitle = L"Teste - Money 100";
    mainWindow = CreateWindowExW(WS_EX_NOACTIVATE, L"ParcelasTestHost", L"Teste - Microsoft Money",
        WS_POPUP | WS_VISIBLE, 0, 0, 800, 600, nullptr, nullptr, module, nullptr);
    require(mainWindow != nullptr, "create private Money frame");
    require(MatchesInitialTitle(), "recognize original caption before refresh");
    SetWindowTextW(mainWindow, L"Microsoft Money 2026 - Microsoft Money");
    Tick(nullptr,0,0,0);
    require(WindowText(mainWindow)==L"Microsoft Money 2026 - Money 100" && !MatchesInitialTitle(),
        "caption must preserve the full filename and distinguish a different database");
    SetWindowTextW(mainWindow,L"Teste - Microsoft Money");
    Tick(nullptr,0,0,0);
    require(WindowText(mainWindow)==initialTitle && MatchesInitialTitle(), "refresh the active caption");
    ApplyWindowIcons(mainWindow);
    require(SendMessageW(mainWindow,WM_GETICON,ICON_SMALL,0) && SendMessageW(mainWindow,WM_GETICON,ICON_BIG,0),
        "small and large window icons");
    accountLabel = child(mainWindow, L"STATIC", L"Conta", 2003, 20);
    registerForm = CreateWindowExW(0, L"ClassReg", L"", WS_CHILD | WS_VISIBLE,
        0, 0, 800, 600, mainWindow, nullptr, module, nullptr);
    require(registerForm != nullptr, "create private register form");
    child(registerForm, L"ClassMoneyPushbutton", L"N&ovo", 52, 48);
    createEditor();
    register_display::ready = true;
}

static void prepare(const wchar_t* account, bool card = true) {
    SetWindowTextW(accountLabel, account);
    const auto key = AccountKey(), settings = Settings();
    require(WritePrivateProfileStringW(key.c_str(), L"card", card ? L"1" : L"0",
        settings.c_str()) != FALSE, "write fixture account");
    require(WritePrivateProfileStringW(key.c_str(), L"configured", L"1",
        settings.c_str()) != FALSE, "write fixture setting");
    ShowWindow(editor, SW_SHOWNOACTIVATE);
    RegisterButton(GetDlgItem(registerForm, 52));
    lastCompleted = 0;
    const std::pair<int, const wchar_t*> values[] = {
        {0, L"25/11/2026"}, {1, L"15/12/2026"}, {2, L"Loja"}, {10, L"Alimentação"},
        {8, L"Nota original"}, {4, L"100,00"}
    };
    for (const auto& pair : values) SetDlgItemTextW(editor, pair.first, pair.second);
    SetWindowTextW(number, L"3");
    posted.clear();
    lastAlert.clear();
    lastReview.clear();
    reviews = uncertainQuestions = 0;
    separateDialogs = initialInterval = 0;
    choices.clear();
    previews.clear();
    gridValid = true;
    reviewAnswer = IDOK;
    recoveryAnswer = IDCANCEL;
    prepareRecoveryAnswer = IDNO; prepareRecoveryQuestions = 0;
    duringRecoveryPreparation = nullptr;
}

static void insert() {
    SendMessageW(editor, WM_COMMAND, MAKEWPARAM(27, BN_CLICKED),
        reinterpret_cast<LPARAM>(GetDlgItem(editor, 27)));
}

static void openBlankDebit() {
    ShowWindow(editor, SW_SHOWNOACTIVATE);
    for (int id : {0, 2, 4, 8, 10}) SetDlgItemTextW(editor, id, L"");
    SetWindowTextW(number, L"1");
    RegisterButton(GetDlgItem(registerForm, 52));
}

static void drainBatch() {
    for (int tick = 0; busy && tick < 100; ++tick) BatchTick(nullptr, 0, 0, 0);
    require(!busy && !internalSave && !stepping, "batch did not stop");
}

static void checkKeyboard() {
    prepare(L"Teclado");
    BYTE savedKeys[256] = {}, testKeys[256] = {};
    require(GetKeyboardState(savedKeys) && SetKeyboardState(testKeys), "private keyboard state");
    auto tab = [&]() {
        MSG key = {};
        key.hwnd = GetFocus();
        key.message = WM_KEYDOWN;
        key.wParam = VK_TAB;
        InputHook(HC_ACTION, PM_REMOVE, reinterpret_cast<LPARAM>(&key));
        require(key.message == WM_NULL, "host received custom Tab");
    };
    SetFocus(amount);
    tab();
    require(GetFocus() == number, "Tab did not focus Parcelas");
    DWORD start = 0, end = 0;
    SendMessageW(number, EM_GETSEL, reinterpret_cast<WPARAM>(&start), reinterpret_cast<LPARAM>(&end));
    require(start == 0 && end == 1, "Tab did not select parcel count");
    tab();
    require(GetFocus() == optionsButton, "Tab did not reach account options");
    testKeys[VK_SHIFT] = 0x80;
    require(SetKeyboardState(testKeys) != FALSE, "private Shift key");
    tab();
    require(GetFocus() == number, "backward Tab skipped Parcelas");
    tab();
    require(GetFocus() == amount, "backward Tab skipped Montante");
    require(SetKeyboardState(savedKeys) != FALSE, "restore private thread state");

    SetWindowTextW(number, L"601");
    MSG enter = {};
    enter.hwnd = amount;
    enter.message = WM_KEYDOWN;
    enter.wParam = VK_RETURN;
    InputHook(HC_ACTION, PM_REMOVE, reinterpret_cast<LPARAM>(&enter));
    require(enter.message == WM_NULL, "invalid count let Enter reach native insert");
    MSG queued = {};
    require(PeekMessageW(&queued, editor, SaveMessage, SaveMessage, PM_REMOVE) != FALSE,
        "invalid Enter did not go through validation");
    DispatchMessageW(&queued);
    require(!busy && reviews == 0 && posted.empty(), "invalid count posted a transaction");
}

static void verifyRows(bool card) {
    const auto b = LoadBatch(AccountKey());
    require(b.version == 4 && b.confirmed == 3 && b.phase == L"done", "wrong checkpoint at end");
    require(posted.size() == 3 && durableAttempt, "duplicate/missing transaction or checkpoint");
    const wchar_t* dates[] = {L"15/12/2026", card ? L"15/01/2027" : L"14/01/2027",
        card ? L"15/02/2027" : L"13/02/2027"};
    for (size_t i = 0; i < posted.size(); ++i) {
        const auto& row = posted[i];
        const auto memo = L"Nota original [P99:" + b.id + L":R:" + std::to_wstring(i + 1) + L"/3]";
        require(row.memo == memo && row.reference == L"25/11/2026", "Memo or reference changed");
        require(row.amount == (i == 2 ? L"33,34" : L"33,33") && row.date == dates[i],
            "wrong amount or due date");
        require(row.payee == L"Loja" && row.category == L"Alimentação", "fields changed");
    }
}

static void checkFullReview() {
    Batch batch;
    batch.id = L"0123456789ab";
    batch.account = L"Cartão";
    batch.numberPrefix = L"25/11/2026";
    batch.payee = L"Loja";
    batch.category = L"Alimentação";
    batch.rows = installments::planFromFirst(99999999999LL, 600, {2026, 12, 15}, true);
    batch.confirmed = 599;
    batch.phase = L"confirmed";
    const auto summary = installments::batchSummary(batch);
    require(summary.size() > 32767, "review fixture too short");
    HWND panel = child(mainWindow, L"STATIC", L"", 450, 40);
    HWND text = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY,
        0, 0, 200, 100, panel, reinterpret_cast<HMENU>(1007), module, nullptr);
    require(text != nullptr, "create private review control");
    SendMessageW(text, EM_SETLIMITTEXT, 32767, 0);
    require(Review(panel, WM_INITDIALOG, 0, reinterpret_cast<LPARAM>(&summary)) == TRUE, "open review");
    const auto length = GetWindowTextLengthW(text);
    require(length == static_cast<int>(summary.size()), "600-row review was truncated");
    std::wstring actual(summary.size() + 1, L'\0');
    require(GetWindowTextW(text, actual.data(), length + 1) == length, "read full review");
    actual.resize(static_cast<size_t>(length));
    require(actual == summary, "600-row review differs from the reviewed plan");
    DestroyWindow(panel);
}

static RECT boundsIn(HWND window, HWND parent) {
    RECT result = {};
    require(GetWindowRect(window, &result) != FALSE, "read window bounds");
    MapWindowPoints(nullptr, parent, reinterpret_cast<POINT*>(&result), 2);
    return result;
}

static void checkNarrowPreview() {
    prepare(L"Janela estreita");
    const auto previousEditor = boundsIn(editor, mainWindow);
    const auto previousAmount = boundsIn(amount, editor);
    MoveWindow(editor, 5, 80, 315, 188, FALSE);
    MoveWindow(amount, 130, 120, 180, 22, FALSE);
    Layout();
    const auto text = Read(preview);
    require(IsWindowVisible(preview) && text == L"2 × R$ 33,33; última R$ 33,34",
        "incomplete preview text");
    RECT editorRect = {}, available = {};
    GetClientRect(editor, &editorRect);
    GetClientRect(preview, &available);
    const auto previewRect = boundsIn(preview, editor);
    require(previewRect.left >= 0 && previewRect.top >= 0 && previewRect.right <= editorRect.right
        && previewRect.bottom <= editorRect.bottom, "preview clipped by narrow form");
    HDC dc = GetDC(preview);
    require(dc != nullptr, "obtain preview device context");
    auto font = reinterpret_cast<HFONT>(SendMessageW(preview, WM_GETFONT, 0, 0));
    const auto previousFont = font ? SelectObject(dc, font) : nullptr;
    RECT required = {0, 0, available.right, 0};
    const int measured = DrawTextW(dc, text.c_str(), -1, &required, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    if (previousFont) SelectObject(dc, previousFont);
    ReleaseDC(preview, dc);
    require(measured > 0 && required.right <= available.right && required.bottom <= available.bottom,
        "full R$ 100/3 preview does not fit its control at 180 pixels");
    for (HWND control : {number, optionsButton, label, notice}) {
        if (!IsWindowVisible(control)) continue;
        const auto otherRect = boundsIn(control, editor);
        RECT overlap = {};
        require(!IntersectRect(&overlap, &previewRect, &otherRect), "preview covered another field");
    }
    MoveWindow(editor, previousEditor.left, previousEditor.top, previousEditor.right - previousEditor.left,
        previousEditor.bottom - previousEditor.top, FALSE);
    MoveWindow(amount, previousAmount.left, previousAmount.top, previousAmount.right - previousAmount.left,
        previousAmount.bottom - previousAmount.top, FALSE);
    Layout();
}

static void checkRecurringPrompt() {
    prepare(L"Aviso de recorrência");
    insert();
    for (int i = 0; i < 7; ++i) BatchTick(nullptr, 0, 0, 0);
    require(busy && posted.empty(), "reach first row before recurring prompt");
    const auto expectedMemo = Read(GetDlgItem(editor, 8));
    require(expectedMemo == installments::rowMemo(activeBatch, 0), "wrong fixture row");
    HWND prompt = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"Transação recorrente detectada",
        WS_POPUP | WS_VISIBLE, 0, 0, 500, 250, mainWindow, nullptr, module, nullptr);
    require(prompt != nullptr, "create private recurring prompt");
    HWND body = child(prompt, L"STATIC", L"", 3144, 5);
    child(prompt, L"BUTTON", L"Parar de procurar pagamentos recorrentes", 3151, 60);
    child(prompt, L"BUTTON", L"Sim", 1, 90);
    HWND no = child(prompt, L"BUTTON", L"Não", 2, 120);
    auto check = [&](const wchar_t* payee, const wchar_t* amountText, bool expected) {
        const auto question = std::wstring(L"Transações semelhantes a esta já foram inseridas anteriormente. ")
            + L"Elas aparentemente ocorrem com freqüência Mensal. Deseja adicionar " + payee
            + L" para R$ " + amountText + L" ao local 'Contas a pagar e depósitos', como uma transação recorrente?";
        SetWindowTextW(body, question.c_str());
        DismissBatchRecurrence(prompt, 0);
        MSG reply = {};
        const bool received = PeekMessageW(&reply, prompt, WM_COMMAND, WM_COMMAND, PM_REMOVE) != FALSE;
        require(received == expected, "incorrect automatic response to recurring prompt");
        if (received) require(LOWORD(reply.wParam) == 2 && HIWORD(reply.wParam) == BN_CLICKED
            && reinterpret_cast<HWND>(reply.lParam) == no, "recurring prompt did not receive No");
    };
    check(L"Loja", L"33,33", false); // A matching message outside a save requires human input.
    internalSave = true;
    const auto priorPhase = activeBatch.phase;
    check(L"Loja", L"33,33", false); // A row which has not been verified yet.
    activeBatch.phase = L"attempt";
    check(L"Lojaria", L"33,33", false);
    check(L"Loja", L"33,34", false);
    SetDlgItemTextW(editor, 8, L"Memo de outro lançamento");
    check(L"Loja", L"33,33", false);
    SetDlgItemTextW(editor, 8, expectedMemo.c_str());
    check(L"Loja", L"33,33", true);
    // The real Money register switches to its read-only view before this
    // dialog. Hidden edit controls can be empty or contain another row.
    ShowWindow(editor, SW_HIDE);
    SetDlgItemTextW(editor, 8, L"");
    SetDlgItemTextW(editor, 2, L"");
    check(L"Loja", L"33,33", true);
    check(L"Loja", L"\u00a033,33", true);
    check(L"Loja", L"\u202f33,33", true);
    check(L"Lojaria", L"33,33", false);
    check(L"Loja", L"33,34", false);
    activeBatch.phase = priorPhase;
    check(L"Loja", L"33,33", false);
    internalSave = false;
    DestroyWindow(prompt);
    ShowWindow(editor, SW_SHOWNOACTIVATE);
    SetDlgItemTextW(editor, 2, activeBatch.payee.c_str());
    SetDlgItemTextW(editor, 8, expectedMemo.c_str());
    drainBatch();
    verifyRows(true);
}

static void checkDatabaseSwitches() {
    const auto other = fs::path(folder) / L"outra" / L"Teste.mny";
    require(fs::create_directory(other.parent_path()), "create other fixture folder");
    prepare(L"Conta homônima");
    switchFileAfterReview = other.wstring();
    insert();
    require(reviews == 1 && posted.empty() && !busy && !fs::exists(JournalPath(AccountKey())),
        "a different file with the same name was accepted after review");
    reportedDatabase = basePath;  // Simulate stale Money registry state after switching.
    prepare(L"Registro desatualizado");
    insert();
    require(!busy && posted.empty() && !fs::exists(JournalPath(AccountKey())),
        "an obsolete registry path authorized a batch");
    require(openTestDatabase(basePath), "restore original fixture");

    prepare(L"Arquivo trocado entre parcelas");
    insert();
    require(busy, "original fixture not accepted");
    for (int step = 0; step < 8; ++step) BatchTick(nullptr, 0, 0, 0);
    require(busy && posted.size() == 1, "first row not written to original fixture");
    require(openTestDatabase(other.wstring()), "switch to second fixture");
    reportedDatabase = basePath;  // The old path outlives the actual file switch.
    drainBatch();
    require(posted.size() == 1 && LoadBatch(AccountKey()).confirmed == 1,
        "sent a row to a different file sharing title and account");
    openBlankDebit();
    const int previousReviews = reviews;
    OpenOptions();
    require(!busy && reviews == previousReviews && posted.size() == 1,
        "recovery reused original checkpoint on different same-name file");
    require(openTestDatabase(basePath), "restore original fixture");
    OpenOptions();
    drainBatch();
    verifyRows(true);
}

static void checkDraftLifetime() {
    prepare(L"Novo com troca de formulário");
    DestroyWindow(editor); // Money replaces the old child while handling Novo.
    createEditor();
    require(NewDebit(), "lost explicit Novo when the editor was recreated");
    Tick(nullptr, 0, 0, 0);
    require(!openingDraft, "new editor was not bound");
    MSG doubleClick = {};
    doubleClick.message = WM_LBUTTONDBLCLK;
    doubleClick.hwnd = accountLabel;
    InputHook(HC_ACTION, PM_REMOVE, reinterpret_cast<LPARAM>(&doubleClick));
    require(NewDebit(), "an unrelated double-click canceled the new debit");
    SetWindowTextW(accountLabel, L"Outra conta");
    require(!NewDebit(), "Novo authorized a different account");
    SetWindowTextW(accountLabel, L"Novo com troca de formulário");
    doubleClick.hwnd = registerForm;
    InputHook(HC_ACTION, PM_REMOVE, reinterpret_cast<LPARAM>(&doubleClick));
    require(!NewDebit(), "opening a register row retained Novo");
    RegisterButton(GetDlgItem(registerForm, 52));
    Tick(nullptr, 0, 0, 0);
    DestroyWindow(editor);
    createEditor();
    require(!NewDebit(), "replacement outside Novo inherited the prior edit");
}

static void checkIntervalForEachPurchase() {
    prepare(L"Mesma conta", true);
    choices = {1001, 1002};
    reviewAnswer = IDCANCEL;
    insert();
    require(gridValid && separateDialogs == 0 && initialInterval == 1002 && reviews == 1 &&
        posted.empty() && !busy && !fs::exists(JournalPath(AccountKey())) &&
        Read(number) == L"3" && Read(amount) == L"100,00" && NewDebit(),
        "canceling the date choice lost the draft or created a purchase");
    require(previews.size() == 3 && previews[0] == previews[2] && previews[0] != previews[1],
        "switching back did not restore the original preview");
    reviewAnswer = IDOK;
    choices = {1001};
    insert();
    drainBatch();
    require(separateDialogs == 0 && reviews == 2, "expected one dialog per purchase attempt");
    verifyRows(false);
    const auto shown = previews.back();
    require(shown.size() == posted.size(), "missing installments in grid");
    for (size_t i = 0; i < shown.size(); ++i) {
        require(shown[i][0] == posted[i].reference + L" " + std::to_wstring(i + 1) + L"/3" &&
            shown[i][1] == posted[i].date && shown[i][2] == L"R$ " + posted[i].amount,
            "posted row differs from the accepted grid");
    }
    require(GetPrivateProfileIntW(AccountKey().c_str(), L"card", 0, Settings().c_str()) == 1,
        "purchase changed account default");
    prepare(L"Mesma conta", true);
    choices = {1001, 1002};
    insert();
    drainBatch();
    require(separateDialogs == 0 && reviews == 1 && gridValid, "second purchase skipped its review");
    verifyRows(true);

    prepare(L"Fim de mês");
    SetDlgItemTextW(editor, 1, L"31/01/2027");
    choices = {1001, 1002};
    insert();
    drainBatch();
    require(gridValid && previews.size() == 3 && previews[0].size() == 3 &&
        previews[0][1][1] == L"28/02/2027" && previews[0][2][1] == L"31/03/2027" &&
        previews[1][1][1] == L"02/03/2027" && previews[1][2][1] == L"01/04/2027" &&
        previews[2] == previews[0] && posted.size() == 3 && posted[2].date == previews[2][2][1],
        "month-end preview or committed dates differ");

    prepare(L"Fim do período");
    SetDlgItemTextW(editor, 1, L"01/12/2099");
    SetWindowTextW(number, L"2");
    choices = {1001, 1002};
    insert();
    require(gridValid && previews.size() == 3 && previews[0].empty() && previews[1].size() == 2 &&
        previews[2].empty() && !busy && posted.empty() && !fs::exists(JournalPath(AccountKey())),
        "invalid interval showed or saved a stale plan");
    choices = {1001};
    insert();
    drainBatch();
    require(posted.size() == 2 && posted[1].date == L"31/12/2099", "valid alternate blocked");

    prepare(L"Compra longa");
    SetWindowTextW(number, L"600");
    reviewAnswer = IDCANCEL;
    choices = {1001};
    insert();
    require(gridValid && previews.size() == 2 && previews.back().size() == 600 &&
        previews.back().back()[0] == L"25/11/2026 600/600" && posted.empty(), "long preview truncated");
}

static void runScenarios() {
    checkDraftLifetime();
    checkIntervalForEachPurchase();
    checkKeyboard();
    checkFullReview();
    checkNarrowPreview();
    checkRecurringPrompt();
    checkDatabaseSwitches();
    prepare(L"À vista");
    SetWindowTextW(number, L"1");
    insert();
    require(posted.size() == 1 && posted[0].memo == L"Nota original" && reviews == 0 && separateDialogs == 0
        && !fs::exists(JournalPath(AccountKey())), "single entry intercepted");

    prepare(L"Cancelar revisão");
    reviewAnswer = IDCANCEL;
    insert();
    require(reviews == 1 && posted.empty() && !busy && !fs::exists(JournalPath(AccountKey())),
        "canceled review wrote data");

    prepare(L"Alteração existente");
    EndDraft();
    insert();
    require(!busy && posted.empty() && reviews == 0 && !fs::exists(JournalPath(AccountKey())),
        "existing transaction was used to start a batch");
    require(lastAlert.find(L"débito simples") != std::wstring::npos &&
        lastAlert.find(L"transferências não podem") != std::wstring::npos,
        "Portuguese accents were lost in the displayed message");

    prepare(L"Transferência");
    HWND transfer = child(editor, L"EDIT", L"Outra conta", 7, 380);
    insert();
    require(!busy && posted.empty() && reviews == 0 && !fs::exists(JournalPath(AccountKey())),
        "transfer was used to start a batch");
    DestroyWindow(transfer);

    prepare(L"Campo alterado");
    insert();
    for (int step = 0; step < 7; ++step) BatchTick(nullptr, 0, 0, 0);
    require(busy && posted.empty(), "could not reach precommit validation");
    SetWindowTextW(amount, L"0,50");
    drainBatch();
    require(posted.empty() && LoadBatch(AccountKey()).phase == L"prepared",
        "amount changed by host was committed");

    prepare(L"Troca de conta");
    insert();
    SetWindowTextW(accountLabel, L"Outra conta");
    drainBatch();
    SetWindowTextW(accountLabel, L"Troca de conta");
    require(posted.empty() && LoadBatch(AccountKey()).phase == L"prepared",
        "transaction was posted after switching accounts");

    for (bool card : {false, true}) {
        prepare(card ? L"Cartão" : L"Corrente", card);
        insert();
        require(busy && reviews == 1 && posted.empty(), "transactions started before review");
        insert();
        require(busy && reviews == 1, "double click opened second batch");
        drainBatch();
        verifyRows(card);
        require(gridValid && previews.size() == 1 && previews[0].size() == 3 &&
            previews[0][1][0] == L"25/11/2026 2/3", "wrong preview");
    }

    // Crash after the last accepted checkpoint but before finalization: the
    // pending journal must be completed without posting any row a second time.
    prepare(L"Todas aceitas, finalização pendente");
    insert();
    for(int tick=0;busy && activeBatch.confirmed<3 && tick<100;++tick)BatchTick(nullptr,0,0,0);
    require(posted.size()==3 && LoadBatch(AccountKey()).phase==L"confirmed" &&
        LoadBatch(AccountKey()).confirmed==3, "did not reach final checkpoint boundary");
    KillTimer(mainWindow,0x4D393951);batchRunning=false;busy=false;ReleaseReservation();EndDraft();
    openBlankDebit();OpenOptions();drainBatch();verifyRows(true);

    // A NEW purchase can inherit the previous installment's technical suffix
    // through Money's payee autocomplete. Preserve the user's text and create
    // a fresh identifier; malformed or ambiguous suffixes remain blocked.
    prepare(L"Autocompletar fornecedor");
    const std::wstring inherited=L"Nota original [P99:abcdef012345:R:3/3]";
    SetDlgItemTextW(editor,8,inherited.c_str());
    insert();drainBatch();verifyRows(true);
    require(activeBatch.id!=L"abcdef012345" && activeBatch.memo==L"Nota original",
        "new purchase reused inherited batch identity");
    prepare(L"Identificador ambíguo");
    SetDlgItemTextW(editor,8,L"Nota [P99:abcdef012345:R:3/3] [P99:abcdef012345:R:2/3]");
    insert();require(posted.empty() && !fs::exists(JournalPath(AccountKey())),
        "ambiguous inherited metadata was silently discarded");

    // Trigger a real filesystem failure at the boundary immediately AFTER
    // Money accepts a row. The last durable state must still be uncertain.
    prepare(L"Disco ocupado");
    nextResponse = HostResponse::acceptAndLockJournal;
    insert();
    drainBatch();
    require(journalLock != INVALID_HANDLE_VALUE && posted.size() == 1, "disk failure not exercised");
    CloseHandle(journalLock);
    journalLock = INVALID_HANDLE_VALUE;
    const auto uncertain = LoadBatch(AccountKey());
    require(uncertain.phase == L"attempt" && uncertain.confirmed == 0, "ambiguous write lost");
    openBlankDebit();
    SetDlgItemTextW(editor, 2, L"Compra não relacionada");
    OpenOptions();
    require(uncertainQuestions == 0 && Read(GetDlgItem(editor, 2)) == L"Compra não relacionada"
        && !busy, "recovery overwrote an unrelated draft");
    SetDlgItemTextW(editor, 2, L"");
    for (int id : {0, 4, 10}) {
        SetDlgItemTextW(editor, id, id == 4 ? L"13,50" : L"Reserva");
        OpenOptions();
        require(uncertainQuestions == 0 && !busy && !Read(GetDlgItem(editor, id)).empty(),
            "recovery treated a partially populated draft as empty");
        SetDlgItemTextW(editor, id, L"");
    }
    OpenOptions();
    require(uncertainQuestions == 1 && !busy && posted.size() == 1
        && LoadBatch(AccountKey()).phase == L"attempt", "cancel retried uncertain row");
    recoveryAnswer = 0; // Dialog creation failure is not an explicit decision.
    OpenOptions();
    require(!busy && posted.size() == 1 && LoadBatch(AccountKey()).phase == L"attempt",
        "dialog failure treated as authorization to resend");
    recoveryAnswer = IDYES;
    OpenOptions();
    drainBatch();
    verifyRows(true);

    prepare(L"Money recusou");
    nextResponse = HostResponse::reject;
    insert();
    drainBatch();
    require(posted.empty() && LoadBatch(AccountKey()).phase == L"attempt", "refusal was accepted");
    BatchTick(nullptr, 0, 0, 0);  // A timer callback already queued when the timer stopped.
    require(!busy && posted.empty() && LoadBatch(AccountKey()).phase == L"attempt",
        "stale timer modified a stopped batch");
    openBlankDebit();
    SaveInstallments();
    require(!busy && posted.empty() && reviews == 1, "opened new batch over interrupted one");
    require(lastAlert.find(L"Cancelar no formulário")!=std::wstring::npos &&
        lastAlert.find(L"Número, Favorecido, Categoria, Memo e Montante")!=std::wstring::npos,
        "pending warning did not explain how to prepare recovery safely");
    SetDlgItemTextW(editor,2,L"Outro fornecedor");
    SetDlgItemTextW(editor,8,inherited.c_str());
    SaveInstallments();
    require(!busy && posted.empty() && LoadBatch(AccountKey()).phase==L"attempt" &&
        LoadBatch(AccountKey()).confirmed==0 && Read(GetDlgItem(editor,8))==inherited,
        "autocomplete normalization bypassed a pending journal or changed the draft");
    OpenOptions();
    require(!busy && uncertainQuestions==0 && Read(GetDlgItem(editor,8))==inherited,
        "recovery overwrote an autocomplete draft");
    openBlankDebit();
    SetDlgItemTextW(editor,0,L"25/11/2027");
    OpenOptions();
    require(!busy && prepareRecoveryQuestions==1 && uncertainQuestions==0 &&
        Read(GetDlgItem(editor,0))==L"25/11/2027" && LoadBatch(AccountKey()).phase==L"attempt",
        "declining Number cleanup changed the new draft or resumed the batch");
    prepareRecoveryAnswer = IDYES;
    duringRecoveryPreparation = [](){SetDlgItemTextW(editor,0,L"Número mudou");};
    OpenOptions();
    require(!busy && uncertainQuestions==0 && Read(GetDlgItem(editor,0))==L"Número mudou" &&
        LoadBatch(AccountKey()).phase==L"attempt", "changed draft was cleared after confirmation");
    duringRecoveryPreparation = nullptr;
    SetDlgItemTextW(editor,0,L"25/11/2027");
    recoveryAnswer = IDNO;
    OpenOptions();
    drainBatch();
    verifyRows(true);
}

int main() {
    const auto id = std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64());
    const auto name = L"MoneyParcelasQA-" + id;
    HDESK previous = GetThreadDesktop(GetCurrentThreadId());
    HDESK desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop || !SetThreadDesktop(desktop)) {
        std::cerr << "Could not enter private test desktop; no windows were created.\n";
        if (desktop) CloseDesktop(desktop);
        return 1;
    }
    int status = 1;
    fs::path dir;
    bool created = false;
    try {
        dir = fs::temp_directory_path() / name;
        created = fs::create_directory(dir);
        require(created, "test folder already exists");
        folder = dir.wstring();
        basePath = (dir / L"Teste.mny").wstring();  // Empty temporary file, exclusively opened here.
        require(openTestDatabase(basePath), "open original fixture");
        setupForm();
        runScenarios();
        std::cout << "OK: private Win32 editor and real journals; single entry, cancel review, "
            "double submit, card/bank rows, failure after acceptance, canceled recovery, "
            "resume accepted/rejected rows without duplication. Money was simulated.\n";
        status = 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << "\n";
        std::wcerr << L"Last application message: " << lastAlert << L"\n";
    }
    if (journalLock != INVALID_HANDLE_VALUE) CloseHandle(journalLock);
    if (databaseFile != INVALID_HANDLE_VALUE) CloseHandle(databaseFile);
    if (IsWindow(mainWindow)) DestroyWindow(mainWindow);
    SetThreadDesktop(previous);
    CloseDesktop(desktop);
    if (created) {
        fs::remove(dir / L"outra" / L"Teste.mny");
        fs::remove(dir / L"outra");
        for (const auto& item : fs::directory_iterator(dir)) fs::remove(item.path());
        fs::remove(dir);
    }
    return status;
}
