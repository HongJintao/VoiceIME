// XuyuanIME-IME-Setup.exe — 注册 / 注销 TSF 文本服务（需要管理员权限）
// 用法：XuyuanIME-IME-Setup.exe register <XuyuanIME-IME.dll 路径>
//       XuyuanIME-IME-Setup.exe unregister
#include <windows.h>
#include <msctf.h>
#include <cstdio>
#include <string>
#include "../ime/guids.h"

using namespace xuyuan;

static bool WriteRegString(HKEY root, const std::wstring& sub, const wchar_t* name, const std::wstring& val) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &hk, nullptr) != ERROR_SUCCESS) return false;
    LONG r = RegSetValueExW(hk, name, 0, REG_SZ, (const BYTE*)val.c_str(), (DWORD)((val.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return r == ERROR_SUCCESS;
}

static std::wstring GuidStr(const GUID& g) {
    wchar_t buf[64] = {0};
    StringFromGUID2(g, buf, 64);
    return buf;
}

static int DoRegister(const std::wstring& dllPath) {
    if (GetFileAttributesW(dllPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wprintf(L"ERROR: DLL 不存在: %s\n", dllPath.c_str());
        return 2;
    }
    std::wstring clsidKey = L"CLSID\\" + GuidStr(CLSID_TextService);
    bool ok = true;
    ok &= WriteRegString(HKEY_CLASSES_ROOT, clsidKey, nullptr, kServiceName);
    ok &= WriteRegString(HKEY_CLASSES_ROOT, clsidKey + L"\\InprocServer32", nullptr, dllPath);
    ok &= WriteRegString(HKEY_CLASSES_ROOT, clsidKey + L"\\InprocServer32", L"ThreadingModel", L"Apartment");
    std::wprintf(L"[1] COM InprocServer32 注册: %s\n", ok ? L"OK" : L"FAIL (需要管理员权限)");
    if (!ok) return 3;

    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    (void)hr;

    // 2) ITfInputProcessorProfiles::Register + AddLanguageProfile
    ITfInputProcessorProfiles* profiles = nullptr;
    hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                          IID_ITfInputProcessorProfiles, (void**)&profiles);
    if (FAILED(hr) || !profiles) {
        std::wprintf(L"[2] CoCreateInstance(ITfInputProcessorProfiles) FAIL hr=0x%08lx\n", (unsigned long)hr);
        CoUninitialize();
        return 4;
    }
    hr = profiles->Register(CLSID_TextService);
    std::wprintf(L"[2] ITfInputProcessorProfiles::Register hr=0x%08lx\n", (unsigned long)hr);
    hr = profiles->AddLanguageProfile(CLSID_TextService, kLangId, GUID_Profile, kServiceName,
                                      (ULONG)wcslen(kServiceName), nullptr, 0, 0);
    std::wprintf(L"[3] AddLanguageProfile hr=0x%08lx\n", (unsigned long)hr);
    hr = profiles->EnableLanguageProfileByDefault(CLSID_TextService, kLangId, GUID_Profile, TRUE);
    std::wprintf(L"[4] EnableLanguageProfileByDefault hr=0x%08lx\n", (unsigned long)hr);
    profiles->Release();

    // 5) 类别注册：TFCAT_TIP_KEYBOARD
    ITfCategoryMgr* cat = nullptr;
    hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&cat);
    if (FAILED(hr) || !cat) {
        std::wprintf(L"[5] CoCreateInstance(ITfCategoryMgr) FAIL hr=0x%08lx\n", (unsigned long)hr);
        CoUninitialize();
        return 5;
    }
    hr = cat->RegisterCategory(CLSID_TextService, GUID_TFCAT_TIP_KEYBOARD, CLSID_TextService);
    std::wprintf(L"[5] RegisterCategory(KEYBOARD) hr=0x%08lx\n", (unsigned long)hr);
    // 声明兼容 UWP / WinUI 宿主（Win11 记事本、触摸键盘等）：mingw 头未定义该 GUID，手写取值
    static const GUID kCatImmersive = {0x13a016df, 0x560b, 0x46cd, {0x94, 0x7a, 0x4c, 0x3a, 0xf1, 0xe0, 0xe3, 0x5d}};
    hr = cat->RegisterCategory(CLSID_TextService, kCatImmersive, CLSID_TextService);
    std::wprintf(L"[6] RegisterCategory(IMMERSIVESUPPORT) hr=0x%08lx\n", (unsigned long)hr);
    cat->Release();
    CoUninitialize();

    std::wprintf(L"REGISTER DONE: %s\n", kServiceName);
    return 0;
}

static int DoUnregister() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ITfCategoryMgr* cat = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&cat)) && cat) {
        cat->UnregisterCategory(CLSID_TextService, GUID_TFCAT_TIP_KEYBOARD, CLSID_TextService);
        static const GUID kCatImmersive = {0x13a016df, 0x560b, 0x46cd, {0x94, 0x7a, 0x4c, 0x3a, 0xf1, 0xe0, 0xe3, 0x5d}};
        cat->UnregisterCategory(CLSID_TextService, kCatImmersive, CLSID_TextService);
        cat->Release();
    }
    ITfInputProcessorProfiles* profiles = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfiles, (void**)&profiles)) && profiles) {
        HRESULT hr = profiles->RemoveLanguageProfile(CLSID_TextService, kLangId, GUID_Profile);
        std::wprintf(L"[1] RemoveLanguageProfile hr=0x%08lx\n", (unsigned long)hr);
        hr = profiles->Unregister(CLSID_TextService);
        std::wprintf(L"[2] Unregister hr=0x%08lx\n", (unsigned long)hr);
        profiles->Release();
    }
    CoUninitialize();
    std::wstring clsidKey = L"CLSID\\" + GuidStr(CLSID_TextService);
    RegDeleteTreeW(HKEY_CLASSES_ROOT, clsidKey.c_str());
    std::wprintf(L"UNREGISTER DONE\n");
    return 0;
}

// 把 XuyuanIME 激活为当前输入法（切换系统输入法到自研 TIP）
static int DoActivate() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ITfInputProcessorProfiles* profiles = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfiles, (void**)&profiles);
    if (FAILED(hr) || !profiles) {
        std::wprintf(L"CoCreateInstance FAIL hr=0x%08lx\n", (unsigned long)hr);
        CoUninitialize();
        return 4;
    }
    hr = profiles->EnableLanguageProfile(CLSID_TextService, kLangId, GUID_Profile, TRUE);
    std::wprintf(L"[1] EnableLanguageProfile hr=0x%08lx\n", (unsigned long)hr);
    hr = profiles->SetDefaultLanguageProfile(kLangId, CLSID_TextService, GUID_Profile);
    std::wprintf(L"[2] SetDefaultLanguageProfile hr=0x%08lx\n", (unsigned long)hr);
    hr = profiles->ActivateLanguageProfile(CLSID_TextService, kLangId, GUID_Profile);
    std::wprintf(L"[3] ActivateLanguageProfile hr=0x%08lx\n", (unsigned long)hr);
    profiles->Release();
    CoUninitialize();
    std::wprintf(L"ACTIVATE DONE\n");
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    if (argc >= 2 && _wcsicmp(argv[1], L"register") == 0 && argc >= 3) {
        wchar_t full[MAX_PATH * 4];
        DWORD n = GetFullPathNameW(argv[2], MAX_PATH * 4, full, nullptr);
        std::wstring path = (n > 0 && n < MAX_PATH * 4) ? std::wstring(full, n) : argv[2];
        return DoRegister(path);
    }
    if (argc >= 2 && _wcsicmp(argv[1], L"unregister") == 0) return DoUnregister();
    if (argc >= 2 && _wcsicmp(argv[1], L"activate") == 0) return DoActivate();
    std::wprintf(L"XuyuanIME-IME-Setup\n  用法:\n    XuyuanIME-IME-Setup.exe register <XuyuanIME-IME.dll 路径>\n    XuyuanIME-IME-Setup.exe unregister\n    XuyuanIME-IME-Setup.exe activate\n");
    return 1;
}