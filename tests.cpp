#include "common.h"
#include "attach.h"
#include <wrl/client.h>
#include <cstdio>

using Microsoft::WRL::ComPtr;
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr, "Failed line %d: %s\n",__LINE__,#x); exit(1); } } while(false)

static ComPtr<IShellItemArray> items(std::initializer_list<const wchar_t*> paths) {
    std::vector<PCIDLIST_ABSOLUTE> pidls;
    for (auto path : paths) {
        PIDLIST_ABSOLUTE pidl{};
        REQUIRE(SUCCEEDED(SHParseDisplayName(path, nullptr, &pidl, 0, nullptr)));
        pidls.push_back(pidl);
    }
    ComPtr<IShellItemArray> result;
    REQUIRE(SUCCEEDED(SHCreateShellItemArrayFromIDLists((UINT)pidls.size(), pidls.data(), &result)));
    for (auto p : pidls) CoTaskMemFree((void*)p);
    return result;
}

int wmain(int argc, wchar_t** argv) {
    if (argc==2 && std::wstring_view(argv[1])==L"--clipboard-sequence") {
        // OS change counter only. Never open or request clipboard data.
        printf("%lu\n", GetClipboardSequenceNumber());
        return 0;
    }
    REQUIRE(argc == 4 || argc == 5);
    REQUIRE(savedTitle(L"\u200eИзбранное @ \u200eUser (1234)"));
    REQUIRE(savedTitle(L"Избранное"));
    REQUIRE(savedTitle(L"Saved Messages (42)"));
    REQUIRE(!savedTitle(L"Code - Избранное"));
    REQUIRE(!savedTitle(L"Избранное 2 @ User"));
    REQUIRE(!savedTitle(L"Избранное (копия)"));
    REQUIRE(!savedTitle(L"Telegram"));
    REQUIRE(!savedTitle(L""));
    REQUIRE(attachmentTitle(L"Выбор файлов") && !attachmentTitle(L"Сохранить как"));
    auto first = std::wstring(L"\"") + argv[1] + L"\"";
    REQUIRE(fileNames(1,argv+1) == first);
    REQUIRE(fileNames(2,argv+1) == first + L" \"" + argv[2] + L"\"");
    REQUIRE(fileNames(3,argv+1).empty());
    REQUIRE(fileNames(0,nullptr).empty());
    puts("PASS: saved title, dialog title, quoted single and multiple paths, folder rejection.");
    REQUIRE(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    ComPtr<IExplorerCommand> cmd;
    if (argc == 5 && std::wstring(argv[4]) == L"registered") {
        REQUIRE(SUCCEEDED(CoCreateInstance(commandId, nullptr, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&cmd))));
    } else {
        HMODULE dll = LoadLibraryW(L"TelegramMenu.dll");
        REQUIRE(dll);
        auto factory = reinterpret_cast<decltype(&DllGetClassObject)>(GetProcAddress(dll,"DllGetClassObject"));
        ComPtr<IClassFactory> f;
        REQUIRE(factory && SUCCEEDED(factory(commandId, IID_PPV_ARGS(&f))));
        REQUIRE(SUCCEEDED(f->CreateInstance(nullptr, IID_PPV_ARGS(&cmd))));
    }
    auto file = items({argv[1]}), multiple = items({argv[1],argv[2]});
    auto dir = items({argv[3]}), mixed = items({argv[1],argv[3]});
    EXPCMDSTATE state{};
    REQUIRE(SUCCEEDED(cmd->GetState(nullptr,FALSE,&state)) && state==ECS_HIDDEN);
    REQUIRE(SUCCEEDED(cmd->GetState(file.Get(),FALSE,&state)) && state==ECS_ENABLED);
    REQUIRE(SUCCEEDED(cmd->GetState(multiple.Get(),FALSE,&state)) && state==ECS_ENABLED);
    REQUIRE(SUCCEEDED(cmd->GetState(mixed.Get(),FALSE,&state)) && state==ECS_HIDDEN);
    REQUIRE(SUCCEEDED(cmd->GetState(dir.Get(),FALSE,&state)) && state==ECS_HIDDEN);
    REQUIRE(cmd->Invoke(dir.Get(), nullptr) == E_INVALIDARG);
    REQUIRE(cmd->Invoke(mixed.Get(), nullptr) == E_INVALIDARG);
    PWSTR title{},icon{};
    REQUIRE(SUCCEEDED(cmd->GetTitle(file.Get(),&title)) && title && label==std::wstring(title));
    REQUIRE(SUCCEEDED(cmd->GetIcon(file.Get(),&icon)) && icon && std::wstring(icon)==telegramPath()+L",0");
    CoTaskMemFree(title); CoTaskMemFree(icon);
    REQUIRE(isFile(telegramPath().c_str()) && isFile(argv[1]) && !isFile(argv[3]));
    REQUIRE(launch(L"",std::wstring(32767,L'a'))==HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE));
    puts("PASS: file, multiple files, folder, mixed, empty, invoke guard, title, icon, paths and length.");
    return 0;
}
