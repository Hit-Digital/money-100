#pragma once
#include "error_text.h"

struct PurchaseReview {
    installments::Batch& batch;
    long long total;
    int count;
    installments::Date first;
    bool monthly;
};

static bool AddReviewColumns(HWND list) {
    const wchar_t* titles[] = {L"Número", L"Data", L"Valor"};
    int formats[] = {LVCFMT_LEFT, LVCFMT_CENTER, LVCFMT_RIGHT};
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    for (int i = 0; i < 3; ++i) {
        LVCOLUMNW column{};
        column.mask = LVCF_TEXT | LVCF_FMT;
        column.pszText = const_cast<wchar_t*>(titles[i]);
        column.fmt = formats[i];
        if (ListView_InsertColumn(list, i, &column) != i) return false;
    }
    return true;
}

static void RefreshPurchaseReview(HWND dialog, PurchaseReview& review) {
    HWND list = GetDlgItem(dialog, 1011);
    HWND save = GetDlgItem(dialog, IDOK);
    EnableWindow(save, FALSE);
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);
    try {
        const bool monthly = IsDlgButtonChecked(dialog, 1002) == BST_CHECKED;
        auto& batch = review.batch;
        batch.rows = installments::planFromFirst(review.total, review.count, review.first, monthly);
        installments::validateBatch(batch);
        for (int i = 0; i < review.count; ++i) {
            const auto& row = batch.rows[i];
            std::wstring values[] = {installments::rowNumber(batch, i),
                installments::dateText(row.date), installments::currency(row.cents)};
            LVITEMW item{};
            item.iItem = i;
            item.mask = LVIF_TEXT;
            item.pszText = values[0].data();
            if (ListView_InsertItem(list, &item) != i)
                throw std::runtime_error("Falha ao exibir as parcelas.");
            for (int col = 1; col < 3; ++col) {
                item.iSubItem = col;
                item.pszText = values[col].data();
                if (!SendMessageW(list, LVM_SETITEMTEXTW, i, reinterpret_cast<LPARAM>(&item)))
                    throw std::runtime_error("Falha ao exibir as parcelas.");
            }
        }
        RECT rect{};
        GetClientRect(list, &rect);
        int width = rect.right;
        int dateWidth = width * 27 / 100;
        int valueWidth = width * 31 / 100;
        ListView_SetColumnWidth(list, 0, width - dateWidth - valueWidth);
        ListView_SetColumnWidth(list, 1, dateWidth);
        ListView_SetColumnWidth(list, 2, valueWidth);
        auto total = std::to_wstring(review.count) + L" parcelas    •    Total " + installments::currency(review.total);
        SetDlgItemTextW(dialog, 1012, total.c_str());
        review.monthly = monthly;
        EnableWindow(save, TRUE);
    } catch (const std::exception& error) {
        review.batch.rows.clear();
        ListView_DeleteAllItems(list);
        SetDlgItemTextW(dialog, 1012, errorText(error).c_str());
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, TRUE);
}

static INT_PTR CALLBACK PurchaseDialog(HWND dialog, UINT message, WPARAM wp, LPARAM lp) {
    auto* review = reinterpret_cast<PurchaseReview*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (message == WM_INITDIALOG) {
        review = reinterpret_cast<PurchaseReview*>(lp);
        SetWindowLongPtrW(dialog, DWLP_USER, lp);
        const auto& batch = review->batch;
        auto details = L"Conta: " + batch.account + L"\r\nFavorecido: " + batch.payee + L"\r\nCategoria: " + batch.category;
        if (!SetDlgItemTextW(dialog, 1010, details.c_str()) || !AddReviewColumns(GetDlgItem(dialog, 1011))) {
            EndDialog(dialog, -1);
            return TRUE;
        }
        CheckRadioButton(dialog, 1001, 1002, review->monthly ? 1002 : 1001);
        RefreshPurchaseReview(dialog, *review);
        SetFocus(GetDlgItem(dialog, review->monthly ? 1002 : 1001));
        return FALSE;
    }
    if (message != WM_COMMAND || !review) return FALSE;
    switch (LOWORD(wp)) {
    case 1001: case 1002:
        if (HIWORD(wp) == BN_CLICKED) RefreshPurchaseReview(dialog, *review);
        return TRUE;
    case IDOK:
        if (IsWindowEnabled(GetDlgItem(dialog, IDOK)) &&
            review->monthly == (IsDlgButtonChecked(dialog, 1002) == BST_CHECKED) &&
            ListView_GetItemCount(GetDlgItem(dialog, 1011)) == review->count)
            EndDialog(dialog, IDOK);
        return TRUE;
    case IDCANCEL:
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}
