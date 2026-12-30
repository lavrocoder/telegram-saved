#pragma once
#include "common.h"
#include <string_view>

inline bool savedTitle(std::wstring_view title) {
    // Telegram can add direction marks, an account name and an unread counter.
    while (!title.empty() && (title.front() == L'\u200e' || title.front() == L'\u200f'))
        title.remove_prefix(1);
    for (std::wstring_view name : {L"Избранное", L"Saved Messages"}) {
        if (!title.starts_with(name)) continue;
        auto rest = title.substr(name.size());
        if (rest.empty() || (rest.starts_with(L" @ ") && rest.size() > 3)) return true;
        if (rest.starts_with(L" (") && rest.ends_with(L")") && rest.size() > 3)
            return rest.substr(2,rest.size()-3).find_first_not_of(L"0123456789") == rest.npos;
    }
    return false;
}

inline bool attachmentTitle(std::wstring_view title) {
    return title == L"Выбор файлов" || title == L"Choose Files" || title == L"Choose files"
        || title == L"Select Files" || title == L"Select files";
}

// Use the native multi-select syntax of the Windows Open dialog.
inline std::wstring fileNames(int count, wchar_t* const* paths) {
    std::wstring result;
    for (int i=0; i<count; ++i) {
        const auto path = paths[i];
        if (!path || PathIsRelativeW(path) || wcschr(path,L'"') || !isFile(path)) return {};
        if (i) result += L' ';
        result.append(L"\"").append(path).append(L"\"");
    }
    return result;
}
