#pragma once

#include <windows.h>
#include <string>
#include <vector>

// Control ID for the Repeat Count edit box
#define IDC_EDIT_REPEAT_COUNT 1045

// ---------------------------------------------------------------------------
// 1. Pre-populated Sites Dropdown (G2G, Eldorado, PlayerAuctions, etc.)
// ---------------------------------------------------------------------------
static const wchar_t* kDefaultSites[] = {
    L"Eldorado",
    L"G2G",
    L"PlayerAuctions",
    L"ZeusX",
    L"FunPay",
    L"Skycoach",
    L"IGVault",
    L"Gameflip"
};

inline void PopulateSiteDropdown(HWND hSiteCombo, const std::vector<std::wstring>& customSites = {}) {
    SendMessageW(hSiteCombo, CB_RESETCONTENT, 0, 0);

    auto addUnique = [&](const std::wstring& name) {
        if (SendMessageW(hSiteCombo, CB_FINDSTRINGEXACT, -1, reinterpret_cast<LPARAM>(name.c_str())) == CB_ERR) {
            SendMessageW(hSiteCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
        }
    };

    for (const wchar_t* site : kDefaultSites) {
        addUnique(site);
    }
    for (const std::wstring& custom : customSites) {
        addUnique(custom);
    }

    if (SendMessageW(hSiteCombo, CB_GETCOUNT, 0, 0) > 0) {
        SendMessageW(hSiteCombo, CB_SETCURSEL, 0, 0);
    }
}

// ---------------------------------------------------------------------------
// 2. Repeat Count UI Control & Reader
// ---------------------------------------------------------------------------
inline HWND CreateRepeatCountControls(HWND hwndParent, HINSTANCE hInst, int x, int y) {
    CreateWindowW(L"STATIC", L"Count:",
        WS_CHILD | WS_VISIBLE,
        x, y + 4, 48, 20, hwndParent, nullptr, hInst, nullptr);

    return CreateWindowW(L"EDIT", L"1",
        WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER | ES_CENTER,
        x + 50, y, 50, 24, hwndParent, reinterpret_cast<HMENU>(IDC_EDIT_REPEAT_COUNT), hInst, nullptr);
}

inline int GetRepeatCount(HWND hwndParent) {
    wchar_t buf[16] = {};
    GetDlgItemTextW(hwndParent, IDC_EDIT_REPEAT_COUNT, buf, 16);
    int count = _wtoi(buf);
    return (count < 1) ? 1 : count;
}

// ---------------------------------------------------------------------------
// 3. "All Platforms" Fallback & Repeat Publish Loop
// ---------------------------------------------------------------------------
struct SitePlatformInfo {
    bool supportsAllPlatforms;
    std::vector<std::wstring> platforms;
};

inline SitePlatformInfo GetSitePlatforms(const std::wstring& siteName) {
    if (siteName == L"Eldorado") {
        return { true, { L"PC", L"PlayStation", L"Xbox", L"Nintendo Switch", L"Mobile" } };
    }
    if (siteName == L"G2G") {
        // Site does not have an "All Platforms" option
        return { false, { L"PC", L"PS4", L"PS5", L"Xbox One", L"Xbox Series X|S", L"Mobile" } };
    }
    if (siteName == L"PlayerAuctions" || siteName == L"ZeusX" || siteName == L"FunPay") {
        return { false, { L"PC", L"PlayStation", L"Xbox", L"Mobile" } };
    }
    return { true, { L"All Platforms" } };
}

inline std::vector<std::wstring> ResolveTargetPlatforms(const std::wstring& siteName,
                                                        const std::wstring& selectedPlatform) {
    if (selectedPlatform != L"All Platforms") {
        return { selectedPlatform };
    }

    SitePlatformInfo info = GetSitePlatforms(siteName);
    if (info.supportsAllPlatforms) {
        return { L"All Platforms" };
    }

    // Site doesn't have "All Platforms" -> post the same account on every platform it has
    return info.platforms;
}

template <typename AccountPayload, typename PostFn>
inline void PublishWithCountAndPlatforms(HWND hwndParent,
                                         const std::wstring& siteName,
                                         const std::wstring& selectedPlatform,
                                         const AccountPayload& baseAccount,
                                         PostFn postListingToSite) {
    int repeatCount = GetRepeatCount(hwndParent);
    std::vector<std::wstring> targetPlatforms = ResolveTargetPlatforms(siteName, selectedPlatform);

    for (int i = 0; i < repeatCount; ++i) {
        for (const std::wstring& platform : targetPlatforms) {
            AccountPayload payload = baseAccount;
            payload.platform = platform;
            postListingToSite(siteName, payload);
        }
    }
}
