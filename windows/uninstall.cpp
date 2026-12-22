// =====================================================================
//  yt-dlp Pro - برنامج إزالة التثبيت (مستقل عن البرنامج الرئيسي)
//  يُدمج داخل YtDlpPro.exe ويُستخرج عند التثبيت باسم Uninstall.exe
//
//  g++ -std=c++17 -O2 -municode -mwindows -static -o Uninstall.exe uninstall.cpp
//      -lshell32 -ladvapi32 -lole32 -luuid -lole32 -luuid
// =====================================================================
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <vector>

#define WM_APP_QUIT (WM_APP + 22)  // يطلب من البرنامج الرئيسي الإغلاق الفعلي

static bool FileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool DirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring SpecialDir(int csidl) {
    wchar_t p[MAX_PATH] = L"";
    SHGetFolderPathW(nullptr, csidl, nullptr, 0, p);
    return p;
}

static bool ReadInstallDir(std::wstring& out) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\YtDlpPro", 0, KEY_READ, &k) != ERROR_SUCCESS) return false;
    wchar_t b[MAX_PATH] = L"";
    DWORD sz = sizeof(b) - sizeof(wchar_t), t = 0;
    bool ok = RegQueryValueExW(k, L"InstallDir", nullptr, &t, (BYTE*)b, &sz) == ERROR_SUCCESS && t == REG_SZ;
    RegCloseKey(k);
    if (ok) out = b;
    return ok;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    // مجلد التثبيت: من السجل، وإلا مجلد هذا البرنامج
    wchar_t me[MAX_PATH];
    GetModuleFileNameW(nullptr, me, MAX_PATH);
    std::wstring exe = me;
    std::wstring exeDir = exe.substr(0, exe.find_last_of(L'\\'));
    std::wstring dir;
    if (!ReadInstallDir(dir)) dir = exeDir;
    while (!dir.empty() && dir.back() == L'\\') dir.pop_back();

    // حماية: لا نحذف إلا مجلدًا يبدو أنه مجلد البرنامج فعلًا
    bool looksRight = dir.size() > 3 && DirExists(dir) &&
                      (FileExists(dir + L"\\YtDlpPro.exe") || DirExists(dir + L"\\bin") || FileExists(dir + L"\\settings.ini"));
    if (!looksRight) {
        MessageBoxW(nullptr, L"لم يتم العثور على مجلد تثبيت yt-dlp Pro، أو أنه تمت إزالته بالفعل.", L"إزالة yt-dlp Pro",
                    MB_OK | MB_ICONINFORMATION);
        return 0;
    }

    std::wstring msg = L"هل تريد إزالة yt-dlp Pro من هذا الجهاز؟\n\nسيُحذف المجلد:\n" + dir +
                       L"\n\nوتُحذف الاختصارات وسجل التثبيت.\nملفاتك المحمّلة (الفيديو والموسيقى) لن تُحذف.";
    if (MessageBoxW(nullptr, msg.c_str(), L"إزالة yt-dlp Pro", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0;

    // اطلب من البرنامج الرئيسي (إن كان يعمل، حتى لو مخفيًا) أن يُغلق
    HWND app = FindWindowW(L"YtDlpProWnd", nullptr);
    if (app) {
        PostMessageW(app, WM_APP_QUIT, 0, 0);
        for (int i = 0; i < 40 && IsWindow(app); i++) Sleep(200);
    }

    // الاختصارات وسجل التثبيت
    DeleteFileW((SpecialDir(CSIDL_DESKTOPDIRECTORY) + L"\\yt-dlp Pro.lnk").c_str());
    DeleteFileW((SpecialDir(CSIDL_PROGRAMS) + L"\\yt-dlp Pro.lnk").c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\YtDlpPro");
    RegDeleteKeyW(HKEY_CURRENT_USER, L"Software\\YtDlpPro");

    // حذف المجلد بعد خروج هذا البرنامج (لأنه يعمل من داخله)
    wchar_t sys[MAX_PATH] = L"";
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring s32 = std::wstring(sys) + L"\\";
    std::wstring cmd = L"\"" + s32 + L"cmd.exe\" /c " + s32 + L"taskkill.exe /f /im YtDlpPro.exe >nul 2>&1 & " + s32 + L"ping.exe 127.0.0.1 -n 3 >nul & rmdir /s /q \"" + dir + L"\"";
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, L"C:\\", &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }

    MessageBoxW(nullptr, L"تمت إزالة yt-dlp Pro بنجاح.", L"إزالة yt-dlp Pro", MB_OK | MB_ICONINFORMATION);
    return 0;
}
