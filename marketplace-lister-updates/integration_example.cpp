// integration_example.cpp
// Drop these snippets into your existing WM_CREATE and WM_COMMAND handlers in main.cpp.

#include "marketplace_lister_helpers.hpp"

struct AccountPayload {
    std::wstring title;
    std::wstring description;
    std::wstring platform;
    double price = 0.0;
};

// Example posting stub — replace with your existing API/HTTP posting logic
void PostListingToSite(const std::wstring& siteName, const AccountPayload& payload) {
    // e.g., send HTTP request for `siteName` with `payload.platform`
    (void)siteName;
    (void)payload;
}

// Inside WM_CREATE:
void OnCreateExample(HWND hwnd, HINSTANCE hInst, HWND hSiteCombo,
                     const std::vector<std::wstring>& customSites) {
    // 1. Pre-populate site dropdown with Eldorado, G2G, PlayerAuctions, ZeusX, FunPay, etc.
    PopulateSiteDropdown(hSiteCombo, customSites);

    // 2. Create "Count: [ 1 ]" control next to your Publish/Post button (adjust x, y)
    CreateRepeatCountControls(hwnd, hInst, 320, 420);
}

// Inside WM_COMMAND when the Publish button is clicked:
void OnPublishClickedExample(HWND hwnd,
                             const std::wstring& selectedSite,
                             const std::wstring& selectedPlatform,
                             const AccountPayload& baseAccount) {
    // 3. Repeat back-to-back `repeatCount` times, expanding "All Platforms" when unsupported
    PublishWithCountAndPlatforms(hwnd, selectedSite, selectedPlatform, baseAccount, PostListingToSite);
}
