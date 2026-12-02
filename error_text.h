#pragma once
#include <windows.h>
#include <exception>
#include <string>

inline std::wstring errorText(const std::exception& error) {
    const char* text = error.what();
    UINT encoding = CP_UTF8;
    int length = MultiByteToWideChar(encoding, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
    if (!length) {
        encoding = CP_ACP;
        length = MultiByteToWideChar(encoding, 0, text, -1, nullptr, 0);
    }
    if (!length) return L"Não foi possível concluir a operação.";
    std::wstring message(length, L'\0');
    MultiByteToWideChar(encoding, 0, text, -1, message.data(), length);
    message.pop_back();
    return message;
}
