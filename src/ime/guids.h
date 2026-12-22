// VoiceIME TSF 文本服务的 CLSID / 语言配置 GUID（DLL 与注册工具共用）
#pragma once
#include <guiddef.h>

namespace voiceime {

// {7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}
inline const GUID CLSID_TextService = {
    0x7c3e9a21, 0x5b41, 0x4f0d, {0x9e, 0x62, 0x1a, 0x2b, 0x3c, 0x4d, 0x5e, 0x6f}};

// {7C3E9A22-5B41-4F0D-9E62-1A2B3C4D5E70}
inline const GUID GUID_Profile = {
    0x7c3e9a22, 0x5b41, 0x4f0d, {0x9e, 0x62, 0x1a, 0x2b, 0x3c, 0x4d, 0x5e, 0x70}};

inline constexpr wchar_t kServiceName[] = L"VoiceIME 自研拼音";
inline constexpr LANGID kLangId = 0x0804;  // zh-CN

} // namespace voiceime