#pragma once

#include <windows.h>
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <string_view>
#include "../core/layout.hpp"

inline std::wstring wide(std::string_view text) {
    const int count = static_cast<int>(text.size());
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), count, nullptr, 0);
    std::wstring out(size, L'\0');
    if (size) MultiByteToWideChar(CP_UTF8, 0, text.data(), count, out.data(), size);
    return out;
}

inline std::string utf8(std::wstring_view text) {
    const int count = static_cast<int>(text.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), count, nullptr, 0, nullptr, nullptr);
    std::string out(size, '\0');
    if (size) WideCharToMultiByte(CP_UTF8, 0, text.data(), count, out.data(), size, nullptr, nullptr);
    return out;
}

inline pd::Rect bounds(RECT r) {
    return {r.left, r.top, r.right - r.left, r.bottom - r.top};
}

inline int displayDpi(HMONITOR monitor) {
    UINT x = 96, y = 96;
    return SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &x, &y)) ? static_cast<int>(x) : 96;
}
