#include "common.h"
#include <wrl.h>
#include <memory>

using namespace Microsoft::WRL;
static HMODULE module;
BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) module = dll;
    return TRUE;
}

// Never open files or probe the network while Explorer is building its menu.
static bool selection(IShellItemArray* items, std::wstring* args = nullptr) {
    DWORD count = 0;
    if (!items || FAILED(items->GetCount(&count)) || !count) return false;
    for (DWORD i = 0; i < count; ++i) {
        ComPtr<IShellItem> item;
        SFGAOF flags{};
        if (FAILED(items->GetItemAt(i, &item)) ||
            FAILED(item->GetAttributes(SFGAO_FILESYSTEM | SFGAO_FOLDER | SFGAO_STREAM, &flags))
            || !(flags & SFGAO_FILESYSTEM)
            || ((flags & SFGAO_FOLDER) && !(flags & SFGAO_STREAM))) return false;
        if (args) {
            PWSTR raw{};
            if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw))) return false;
            std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(raw, CoTaskMemFree);
            if (!raw || !*raw || wcschr(raw, L'"')) return false;
            args->append(L" \"").append(raw).append(L"\"");
        }
    }
    return true;
}

class __declspec(uuid("67734e71-49ca-461f-af03-d1f189383b85")) Command final :
    public RuntimeClass<RuntimeClassFlags<ClassicCom>, IExplorerCommand> {
public:
    IFACEMETHODIMP GetTitle(IShellItemArray*, LPWSTR* out) override {
        return SHStrDupW(label, out);
    }
    IFACEMETHODIMP GetIcon(IShellItemArray*, LPWSTR* out) override try {
        return SHStrDupW((telegramPath() + L",0").c_str(), out);
    } catch (...) { return E_OUTOFMEMORY; }
    IFACEMETHODIMP GetToolTip(IShellItemArray*, LPWSTR* out) override {
        return SHStrDupW(L"Открыть предпросмотр вложений в чате «Избранное»", out);
    }
    IFACEMETHODIMP GetCanonicalName(GUID* id) override { *id = commandId; return S_OK; }
    IFACEMETHODIMP GetState(IShellItemArray* items, BOOL, EXPCMDSTATE* state) override {
        *state = selection(items) ? ECS_ENABLED : ECS_HIDDEN;
        return S_OK;
    }
    IFACEMETHODIMP Invoke(IShellItemArray* items, IBindCtx*) override try {
        wchar_t dll[32768]{};
        auto n = GetModuleFileNameW(module, dll, ARRAYSIZE(dll));
        if (!n || n >= ARRAYSIZE(dll)) return E_FAIL;
        std::wstring exe(dll, n);
        exe.resize(exe.find_last_of(L'\\') + 1);
        exe += L"TelegramSaved.exe";
        auto args = L"\"" + exe + L"\"";
        if (!selection(items, &args)) return E_INVALIDARG;
        auto hr = launch(exe, std::move(args));
        if (FAILED(hr)) MessageBoxW(nullptr, hr == HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE)
            ? L"Слишком длинный список путей. Выберите меньше файлов."
            : L"Не удалось запустить TelegramSaved.exe. Проверьте установку команды.",
            label, MB_OK | MB_ICONWARNING);
        return hr;
    } catch (...) { return E_OUTOFMEMORY; }
    IFACEMETHODIMP GetFlags(EXPCMDFLAGS* flags) override { *flags = ECF_DEFAULT; return S_OK; }
    IFACEMETHODIMP EnumSubCommands(IEnumExplorerCommand** result) override { *result = nullptr; return E_NOTIMPL; }
};
CoCreatableClass(Command);
#pragma comment(linker, "/EXPORT:DllGetClassObject,PRIVATE")
#pragma comment(linker, "/EXPORT:DllCanUnloadNow,PRIVATE")
STDAPI DllGetClassObject(REFCLSID id, REFIID iid, void** ptr) {
    return Module<InProc>::GetModule().GetClassObject(id, iid, ptr);
}
STDAPI DllCanUnloadNow() {
    return Module<InProc>::GetModule().Terminate() ? S_OK : S_FALSE;
}
