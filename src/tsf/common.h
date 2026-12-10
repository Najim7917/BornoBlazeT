#pragma once
// BornoBlazeT - Windows Bangla phonetic IME (TSF).  Author: Najim Hossain
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <msctf.h>
#include <ctffunc.h>
#include <olectl.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

#define BORNO_NAME      L"BornoBlazeT"
#define BORNO_AUTHOR    L"Najim Hossain"

// {B7A3C2E1-5D4F-4A86-9C1E-3F2D8A6B7C10}  text service CLSID
static const GUID CLSID_BornoBlazeT =
    {0xb7a3c2e1, 0x5d4f, 0x4a86, {0x9c, 0x1e, 0x3f, 0x2d, 0x8a, 0x6b, 0x7c, 0x10}};
// {4C0E7F52-91AB-4B7D-8E35-6A1D2C9B0F41}  profile: Bangla (Bangladesh)
static const GUID GUID_ProfileBD =
    {0x4c0e7f52, 0x91ab, 0x4b7d, {0x8e, 0x35, 0x6a, 0x1d, 0x2c, 0x9b, 0x0f, 0x41}};
// {9E21D6A8-3B50-4F19-A7C4-0D58E1B3F6A2}  profile: Bangla (India)
static const GUID GUID_ProfileIN =
    {0x9e21d6a8, 0x3b50, 0x4f19, {0xa7, 0xc4, 0x0d, 0x58, 0xe1, 0xb3, 0xf6, 0xa2}};
// {D3F8A1C7-62E4-4C0B-95AD-7B14E0C25F63}  display attribute: composing text
static const GUID GUID_BornoDisplayInput =
    {0xd3f8a1c7, 0x62e4, 0x4c0b, {0x95, 0xad, 0x7b, 0x14, 0xe0, 0xc2, 0x5f, 0x63}};

#define LANGID_BN_BD 0x0845
#define LANGID_BN_IN 0x0445

#define IDI_APPICON   101
#define IDR_FONT      201

extern HINSTANCE g_hInst;
void DllAddRef();
void DllRelease();
