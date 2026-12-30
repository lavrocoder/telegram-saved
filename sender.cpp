#include "attach.h"
#include <uiautomation.h>
#include <winrt/base.h>

using namespace winrt;
using Automation = com_ptr<IUIAutomation>;

static int warn(const wchar_t* text, int code) {
    MessageBoxW(nullptr,text,label,MB_ICONINFORMATION | MB_SETFOREGROUND);
    return code;
}

static std::wstring title(HWND window) {
    wchar_t text[1024]{};
    int n = GetWindowTextW(window,text,ARRAYSIZE(text));
    return n > 0 && n < 1023 ? std::wstring(text,n) : std::wstring();
}

static bool classIs(HWND window, const wchar_t* expected) {
    wchar_t cls[128]{};
    return GetClassNameW(window,cls,ARRAYSIZE(cls)) && !_wcsicmp(cls,expected);
}

static DWORD processId(HWND hwnd) {
    DWORD pid{};
    GetWindowThreadProcessId(hwnd,&pid);
    return pid;
}

static bool telegram(HWND window, const std::wstring& exe) {
    if (!window || !IsWindowVisible(window) || IsIconic(window)) return false;
    handle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,processId(window))};
    wchar_t path[32768];
    DWORD size = ARRAYSIZE(path);
    return process && QueryFullProcessImageNameW(process.get(),0,path,&size)
        && !_wcsicmp(path,exe.c_str());
}

// Only inspect Qt element identifiers. No screenshot or text recognition.
static bool hasElement(const Automation& api, HWND hwnd, const wchar_t* part) {
    com_ptr<IUIAutomationElement> root, result;
    check_hresult(api->ElementFromHandle(hwnd,root.put()));
    if (!root) throw hresult_error(E_FAIL);
    com_ptr<IUIAutomationCondition> match;
    VARIANT value{};
    value.vt = VT_BSTR;
    value.bstrVal = SysAllocString(part);
    if (!value.bstrVal) throw std::bad_alloc();
    HRESULT hr = api->CreatePropertyConditionEx(UIA_AutomationIdPropertyId,value,
                                               PropertyConditionFlags_MatchSubstring,match.put());
    VariantClear(&value);
    check_hresult(hr);
    check_hresult(root->FindFirst(TreeScope_Descendants,match.get(),result.put()));
    return !!result;
}

static bool foreground(HWND main) {
    return GetForegroundWindow()==main && IsWindowEnabled(main) && !IsIconic(main);
}

static bool shortcut(HWND main, WORD key) {
    auto until = GetTickCount64()+1000;
    while ((GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_SHIFT) | GetAsyncKeyState(VK_MENU)
          | GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN) | GetAsyncKeyState(key)) & 0x8000) {
        if (GetTickCount64()>until || !foreground(main)) return false;
        Sleep(25);
    }
    INPUT keys[4]{};
    for (int i=0; i<4; ++i) {
        keys[i].type = INPUT_KEYBOARD;
        keys[i].ki.wVk = (i==1 || i==2) ? key : VK_CONTROL;
        keys[i].ki.wScan = WORD(MapVirtualKeyW(keys[i].ki.wVk,MAPVK_VK_TO_VSC));
        if (i>=2) keys[i].ki.dwFlags = KEYEVENTF_KEYUP;
    }
    return foreground(main) && SendInput(4,keys,sizeof(INPUT))==4;
}

// Check ownership and dialog identity before addressing any of its controls.
static bool fileDialog(HWND main,HWND dialog,DWORD pid) {
    return dialog && dialog!=main && GetForegroundWindow()==dialog && !IsWindowEnabled(main)
        && processId(main)==pid && processId(dialog)==pid && GetAncestor(dialog,GA_ROOTOWNER)==main
        && classIs(dialog,L"#32770") && attachmentTitle(title(dialog)) && savedTitle(title(main));
}

static HWND fileEdit(HWND dialog) {
    HWND found{};
    EnumChildWindows(dialog,[](HWND child, LPARAM data) -> BOOL {
        if (!IsWindowVisible(child) || !IsWindowEnabled(child) || !classIs(child,L"Edit")) return TRUE;
        // The filename combo/edit has the standard Windows control id cmb13.
        if (GetDlgCtrlID(child)==1148 || GetDlgCtrlID(GetParent(child))==1148) {
            *reinterpret_cast<HWND*>(data) = child;
            return FALSE;
        }
        return TRUE;
    },reinterpret_cast<LPARAM>(&found));
    return found;
}

static bool message(HWND control, UINT id, WPARAM w, LPARAM l, DWORD_PTR& result) {
    return SendMessageTimeoutW(control,id,w,l,SMTO_ABORTIFHUNG|SMTO_ERRORONEXIT,1500,&result)!=0;
}

static bool fillNames(HWND edit,const std::wstring& names) {
    DWORD_PTR count{};
    if (!message(edit,WM_GETTEXTLENGTH,0,0,count) || count) return false;
    if (!message(edit,WM_SETTEXT,0,reinterpret_cast<LPARAM>(names.c_str()),count) || !count) return false;
    // Refuse to confirm a truncated or auto-completed path.
    std::wstring readback(names.size()+2,L'\0');
    if (!message(edit,WM_GETTEXT,readback.size(),reinterpret_cast<LPARAM>(readback.data()),count)) return false;
    return count==names.size() && std::wstring_view(readback.data(),count)==names;
}

static int attach(const std::wstring& exe,const std::wstring& names) {
    init_apartment(apartment_type::multi_threaded);
    auto api = create_instance<IUIAutomation>(CLSID_CUIAutomation8);
    // Launch with no paths to activate the installed client and its existing account.
    if (!telegram(GetForegroundWindow(),exe) && FAILED(launch(exe,L"\"" + exe + L"\"")))
        return warn(L"Не удалось запустить Telegram Desktop.",5);
    HWND main{};
    auto until = GetTickCount64()+12000;
    do {
        Sleep(80);
        auto active=GetForegroundWindow();
        if (telegram(active,exe)) { main=active; break; }
    } while (GetTickCount64()<until);
    if (!main) return warn(L"Откройте Telegram Desktop и повторите команду.",6);
    auto pid=processId(main);
    if (!foreground(main) || GetWindow(main,GW_OWNER) || classIs(main,L"#32770")
        || !hasElement(api,main,L"class MainWindow")
        || hasElement(api,main,L"class Ui::BoxLayerWidget"))
        return warn(L"Закройте открытый диалог Telegram и повторите команду.",7);
    if (!shortcut(main,'0')) return 8;
    until=GetTickCount64()+4000;
    do {
        Sleep(80);
        if (!foreground(main)) return 8;
        if (savedTitle(title(main))) break;
    } while (GetTickCount64()<until);
    // Wait for Telegram to finish switching chats, then check the target again.
    Sleep(200);
    if (!foreground(main) || !telegram(main,exe) || processId(main)!=pid
        || !savedTitle(title(main)) || hasElement(api,main,L"class Ui::BoxLayerWidget"))
        return warn(L"Не удалось подтвердить «Избранное» по заголовку Telegram. Файлы не прикреплены.",9);
    if (!savedTitle(title(main)) || !shortcut(main,'O')) return 8;

    until=GetTickCount64()+6000;
    HWND dialog{},edit{},open{};
    do {
        Sleep(60);
        dialog=GetForegroundWindow();
        if (dialog==main) continue;
        if (!dialog) continue; // Windows can briefly have no foreground window.
        if (processId(dialog)!=pid) return 8;
        if (!fileDialog(main,dialog,pid)) continue;
        edit=fileEdit(dialog);
        open=GetDlgItem(dialog,IDOK);
        if (edit && open && classIs(open,L"Button")) break;
    } while (GetTickCount64()<until);
    if (!edit || !open || !classIs(open,L"Button") || !fileDialog(main,dialog,pid))
        return warn(L"Не удалось подтвердить окно выбора файлов Telegram. Проверьте Ctrl+O.",10);
    if (edit!=fileEdit(dialog) || !fillNames(edit,names))
        return warn(L"Поле «Имя файла» занято или список путей не поместился. Открытие отменено.",11);
    if (!fileDialog(main,dialog,pid) || !IsWindowEnabled(open) || GetDlgItem(dialog,IDOK)!=open
        || !classIs(open,L"Button") || !IsChild(dialog,open)
        || !PostMessageW(open,BM_CLICK,0,0)) return 12;

    // The only button this program operates is Open in the Windows file dialog.
    // Send and Cancel are exclusively under the user's control.
    until=GetTickCount64()+5000;
    do {
        Sleep(100);
        // The native dialog temporarily releases focus before Qt regains it.
        // All input is finished. Only inspect the original Telegram window.
        if (processId(main)!=pid) return 8;
        if (!IsWindowEnabled(main) || !savedTitle(title(main))) continue;
        if (hasElement(api,main,L"class SendFilesBox")) return 0;
    } while (GetTickCount64()<until);
    return 13;
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) try {
    int argc{};
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if (!argv || argc<2) return 1;
    auto names=fileNames(argc-1,argv+1);
    LocalFree(argv);
    if (names.empty()) return warn(L"Выберите только существующие файлы.",2);
    auto exe=telegramPath();
    if (!isFile(exe.c_str())) return warn(L"Не найден Telegram Desktop в папке профиля.",3);
    handle mutex{CreateMutexW(nullptr,FALSE,L"Local\\Lavro.TelegramSaved.Chooser")};
    if (!mutex || GetLastError()==ERROR_ALREADY_EXISTS) return 4;
    return attach(exe,names);
} catch (...) {
    return warn(L"Не удалось проверить окно Telegram. Автоматическая обработка остановлена.",14);
}
