#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include "json.hpp"
#include "attr_editor.hpp"
#include <string>
#include <vector>
#include <memory>
#include <fstream>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <algorithm>
#include "site_editor.hpp"

using json = nlohmann::json;

// ============================================================================
// CONFIGURATION FILES & CONTROL IDS
// ============================================================================
const std::string API_CONFIG_FILE     = "api_config.json";
const std::string CUSTOM_SITES_FILE   = "custom_sites.json";
const std::string LISTINGS_FILE       = "listings.json";
const std::string IMAGE_PRESETS_FILE  = "image_presets.json";
const std::string ELDORADO_IMGS_FILE  = "eldorado_images.json";
const std::string ELDORADO_ATTRS_FILE = "eldorado_attributes.json";

// Dark theme palette (black GUI)
static const COLORREF CLR_BG_DARK    = RGB(14, 14, 16);
static const COLORREF CLR_PANEL_DARK = RGB(24, 24, 28);
static const COLORREF CLR_CTRL_DARK  = RGB(32, 32, 38);
static const COLORREF CLR_ACCENT     = RGB(58, 125, 224);
static const COLORREF CLR_BORDER     = RGB(55, 55, 65);
static const COLORREF CLR_TEXT       = RGB(235, 235, 240);
static const COLORREF CLR_MUTED      = RGB(155, 155, 168);

// Login Window IDs
#define ID_LOGIN_SITE_CB  100
#define ID_LOGIN_ID       101
#define ID_LOGIN_SECRET   102
#define ID_LOGIN_BTN      103
#define ID_LOGIN_OPEN_BTN 104
#define ID_LOGIN_RELOAD   105
#define ID_LOGIN_STATUS   106
#define WM_LOGIN_SUCCESS  (WM_USER + 10)
#define WM_LOGIN_FAIL     (WM_USER + 11)

// Listing Window IDs
#define ID_BTN_ADD_TAB       201
#define ID_BTN_DEL_TAB       202
#define ID_CHK_ENABLED       205
#define ID_CB_SITE           206
#define ID_CB_OFFER_TYPE     207
#define ID_CB_COD_PRESET     208
#define ID_EDIT_GAME         209
#define ID_EDIT_TITLE        210
#define ID_EDIT_DESC         211
#define ID_EDIT_PRICE        212
#define ID_EDIT_QTY          213
#define ID_EDIT_DELIVERY     214
#define ID_LIST_IMAGES       215
#define ID_BTN_ADD_IMGS      216
#define ID_BTN_CLR_IMGS      217
#define ID_EDIT_DELAY        218
#define ID_BTN_SAVE_JSON     219
#define ID_BTN_START_LOOP    220
#define ID_BTN_STOP_LOOP     221
#define ID_LBL_TOKEN_TIME    222
#define ID_EDIT_LOG          223
#define ID_BTN_ATTR_EDITOR   224
#define ID_CB_IMG_PRESET     225
#define ID_BTN_SAVE_IMG_CODE 226
#define ID_BTN_APPLY_IMG_PRE 227
#define ID_LBL_SITE_BADGE    228
#define ID_LBL_OFFER_TYPE    229
#define ID_LBL_GAME_ID       230
#define ID_LBL_DELIVERY      231
#define ID_LBL_IMG_CODE      232
#define ID_TAB_BASE          1000
#define WM_UPDATE_LOG        (WM_USER + 20)

// ============================================================================
// UTF-8 <-> UTF-16 CONVERSION HELPERS
// ============================================================================
std::wstring ToWide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, nullptr, 0);
    std::wstring wstr(len > 0 ? len - 1 : 0, L'\0');
    if (len > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wstr[0], len);
    return wstr;
}

std::string ToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string utf8(len > 0 ? len - 1 : 0, '\0');
    if (len > 0) WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &utf8[0], len, nullptr, nullptr);
    return utf8;
}

std::string GetTextUtf8(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return "";
    int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return "";
    std::wstring buf(len + 1, L'\0');
    GetWindowTextW(hwnd, &buf[0], len + 1);
    buf.resize(len);
    return ToUtf8(buf);
}

void SetTextUtf8(HWND hwnd, const std::string& utf8) {
    if (hwnd && IsWindow(hwnd)) {
        SetWindowTextW(hwnd, ToWide(utf8).c_str());
    }
}

// ============================================================================
// SITE UI PROFILES (CUSTOM OPTIONS & LAYOUT PER MARKETPLACE)
// ============================================================================
struct SiteUiProfile {
    bool usesOfferType;          // Eldorado, G2G, Gameflip, etc.
    bool usesJsonImagePresets;   // ONLY true for Eldorado (other sites use direct URLs / files or none)
    bool usesAttrEditor;         // ONLY true for Eldorado attributes JSON
    bool usesCodPresets;         // Show CoD quick presets dropdown
    bool usesImageGallery;       // Show local image gallery box
    std::string gameIdLabel;     // Custom label per site
    std::string deliveryLabel;   // Custom label per site (e.g. "Ship Days:" for Gameflip)
    std::string deliveryDefault; // Default value per site
    std::string badgeText;       // Short hint shown in UI
    std::vector<std::string> offerTypeLabels;
};

static SiteUiProfile GetSiteUiProfile(const std::string& siteId) {
    if (siteId == "eldorado") {
        return {
            true, true, true, true, true,
            "Game ID (e.g. 35):", "Delivery:", "Minute20",
            "Eldorado: uses JSON Image Code + Attributes + Offer Type",
            {"Account Offer", "Item / Camo Offer", "Boosting Offer", "Top-Up / CoD Points"}
        };
    }
    if (siteId == "g2g") {
        return {
            true, false, false, true, true,
            "Category ID:", "Delivery:", "15 mins",
            "G2G: Category ID + direct image URLs/files (no JSON image code)",
            {"Accounts", "Boosting", "Items", "Top-Up / Gift Cards"}
        };
    }
    if (siteId == "gameflip") {
        return {
            true, false, false, true, true,
            "Category:", "Ship Days:", "1",
            "Gameflip: uses integer shipping_within_days + photos (no JSON code)",
            {"IN_GAME_ITEM", "ACCOUNT", "GIFT_CARD", "DIGITAL_GAME"}
        };
    }
    if (siteId == "funpay") {
        return {
            false, false, false, true, false,
            "Node / Lot ID:", "Delivery:", "Instant",
            "FunPay: text-only lot using golden_key (no images / no JSON code)",
            {}
        };
    }
    if (siteId == "playerauctions") {
        return {
            true, false, false, true, true,
            "Game / Server ID:", "Delivery:", "20 mins",
            "PlayerAuctions: Game/Server ID + direct images (no JSON code)",
            {"Account", "Power Leveling", "Items", "Currency"}
        };
    }
    if (siteId == "zeusx") {
        return {
            true, false, false, true, true,
            "Game ID:", "Delivery:", "15 mins",
            "ZeusX: Game ID + direct images (no JSON code)",
            {"Accounts", "Boosting", "Items", "Top-Up"}
        };
    }
    if (siteId == "gameboost") {
        return {
            true, false, false, true, true,
            "Game ID:", "Delivery:", "15 mins",
            "GameBoost: Game ID + direct images (no JSON code)",
            {"Accounts", "Boosting", "Items", "Top-Up"}
        };
    }
    if (siteId == "skycoach") {
        return {
            true, false, false, true, false,
            "Service / Game ID:", "ETA:", "1-2 hours",
            "Skycoach: Boosting/Service ETA (no JSON image code)",
            {"Boosting", "Accounts", "Coaching", "Items"}
        };
    }
    if (siteId == "u7buy") {
        return {
            true, false, false, true, true,
            "Game ID:", "Delivery:", "15 mins",
            "U7Buy: Game ID + direct images (no JSON code)",
            {"Accounts", "Top-Up", "Items", "Boosting"}
        };
    }
    if (siteId == "igvault") {
        return {
            true, false, false, true, true,
            "Game ID:", "Delivery:", "15 mins",
            "IGVault: Game ID + direct images (no JSON code)",
            {"Accounts", "Items", "Currency", "Top-Up"}
        };
    }
    return {
        true, false, false, true, true,
        "Game ID:", "Delivery:", "15 mins",
        "Custom Site: standard fields (no JSON image code)",
        {"Account", "Item", "Boosting", "Top-Up"}
    };
}

// ============================================================================
// ELDORADO OFFER TYPES & 20 CALL OF DUTY PRESETS (GAME ID = 35)
// ============================================================================
struct OfferTypeInfo {
    const char* label;
    const wchar_t* apiPath;
};

const std::vector<OfferTypeInfo> OFFER_TYPES = {
    {"Account Offer", L"/api/v1/account-management/me/offers"},
    {"Item / Camo Offer", L"/api/v1/items/me/offers"},
    {"Boosting Offer", L"/api/v1/boosting/me/offers"},
    {"Top-Up / CoD Points", L"/api/v1/top-ups/me/offers"}
};

struct GamePreset {
    const char* label;
    const char* apiGameId;
    int defaultOfferType;
};

const std::vector<GamePreset> COD_PRESETS = {
    {"-- Custom / Manual Game ID --", "", 0},
    {"CoD: Modern Warfare IV (MW4) - Accounts", "35", 0},
    {"CoD: Modern Warfare IV (MW4) - Bot Lobbies & Boosting", "35", 2},
    {"CoD: Modern Warfare IV (MW4) - Camo Unlocks & Items", "35", 1},
    {"CoD: Modern Warfare IV (MW4) - CoD Points / Top-Up", "35", 3},
    {"CoD: Black Ops 7 (BO7) - Accounts", "35", 0},
    {"CoD: Black Ops 7 (BO7) - Bot Lobbies & Boosting", "35", 2},
    {"CoD: Black Ops 7 (BO7) - Camo Unlocks & Items", "35", 1},
    {"CoD: Black Ops 7 (BO7) - CoD Points / Top-Up", "35", 3},
    {"CoD: Warzone - Accounts", "35", 0},
    {"CoD: Warzone - Bot Lobbies & Nuke Boosting", "35", 2},
    {"CoD: Warzone - Items & Bundles", "35", 1},
    {"CoD: Warzone - CoD Points / Top-Up", "35", 3},
    {"CoD: Black Ops 6 (BO6) - Accounts & Boosting", "35", 0},
    {"CoD: Modern Warfare III (MW3) - Accounts & Boosting", "35", 0},
    {"CoD: Mobile - CP (CoD Points) Top-Up", "35", 3},
    {"CoD: Mobile - Accounts", "35", 0},
    {"CoD: Mobile - Ranked Boosting", "35", 2},
    {"CoD: Warzone Mobile - CP Top-Up", "35", 3},
    {"CoD: Warzone Mobile - Accounts", "35", 0},
    {"CoD: Gift Cards / Battle.net / PSN / Xbox Keys", "35", 1}
};

// ============================================================================
// SAVED IMAGE PRESETS (ELDORADO ONLY - DROPDOWN + "+ Save New Images Code")
// ============================================================================
struct ImageCodePreset {
    std::string name;
    json payload;
};

static std::vector<ImageCodePreset> GetDefaultImagePresets() {
    return {
        {
            "Default MW4 / CoD Pack",
            json{
                {"mainOfferImage", {
                    {"smallImage", "https://files.eldorado.gg/offers/cod-mw4-small.jpg"},
                    {"largeImage", "https://files.eldorado.gg/offers/cod-mw4-large.jpg"},
                    {"originalSizeImage", "https://files.eldorado.gg/offers/cod-mw4-orig.jpg"}
                }},
                {"offerImages", json::array({
                    {
                        {"smallImage", "https://files.eldorado.gg/offers/cod-mw4-small.jpg"},
                        {"largeImage", "https://files.eldorado.gg/offers/cod-mw4-large.jpg"},
                        {"originalSizeImage", "https://files.eldorado.gg/offers/cod-mw4-orig.jpg"}
                    }
                })}
            }
        },
        {
            "Camo / Bot Lobby Pack",
            json{
                {"mainOfferImage", {
                    {"smallImage", "https://files.eldorado.gg/offers/camo-lobby-small.jpg"},
                    {"largeImage", "https://files.eldorado.gg/offers/camo-lobby-large.jpg"},
                    {"originalSizeImage", "https://files.eldorado.gg/offers/camo-lobby-orig.jpg"}
                }},
                {"offerImages", json::array()}
            }
        },
        {
            "CP Top-Up Pack",
            json{
                {"mainOfferImage", {
                    {"smallImage", "https://files.eldorado.gg/offers/cp-topup-small.jpg"},
                    {"largeImage", "https://files.eldorado.gg/offers/cp-topup-large.jpg"},
                    {"originalSizeImage", "https://files.eldorado.gg/offers/cp-topup-orig.jpg"}
                }},
                {"offerImages", json::array()}
            }
        }
    };
}

static std::vector<ImageCodePreset> LoadImagePresets() {
    std::vector<ImageCodePreset> list = GetDefaultImagePresets();
    std::ifstream in(IMAGE_PRESETS_FILE);
    if (!in.is_open()) {
        json arr = json::array();
        for (const auto& p : list) arr.push_back({{"name", p.name}, {"payload", p.payload}});
        std::ofstream out(IMAGE_PRESETS_FILE);
        out << arr.dump(4);
        return list;
    }

    try {
        json arr;
        in >> arr;
        if (arr.is_array()) {
            list.clear();
            for (const auto& item : arr) {
                if (!item.is_object()) continue;
                ImageCodePreset p;
                p.name = item.value("name", "Saved Preset");
                p.payload = (item.contains("payload") && item["payload"].is_object()) ? item["payload"] : json::object();
                list.push_back(p);
            }
        }
    } catch (...) {}

    if (list.empty()) list = GetDefaultImagePresets();
    return list;
}

static void SaveImagePresets(const std::vector<ImageCodePreset>& list) {
    json arr = json::array();
    for (const auto& p : list) arr.push_back({{"name", p.name}, {"payload", p.payload}});
    std::ofstream out(IMAGE_PRESETS_FILE);
    out << arr.dump(4);
}

static void ApplyImagePresetToEldoradoFile(const ImageCodePreset& preset) {
    std::ofstream out(ELDORADO_IMGS_FILE);
    out << preset.payload.dump(4);
}

// Auto-create ALL required JSON files on startup if missing
static void EnsureAllConfigFilesExist() {
    auto writeIfMissing = [](const std::string& path, const json& content) {
        std::ifstream test(path);
        if (!test.is_open()) {
            std::ofstream out(path);
            out << content.dump(4);
        }
    };

    writeIfMissing(API_CONFIG_FILE, json{
        {"eldorado",       {{"clientId", ""}, {"clientSecret", ""}}},
        {"g2g",            {{"clientId", ""}, {"clientSecret", ""}}},
        {"playerauctions", {{"clientId", ""}, {"clientSecret", ""}}},
        {"zeusx",          {{"clientId", ""}, {"clientSecret", ""}}},
        {"gameboost",      {{"clientId", ""}, {"clientSecret", ""}}},
        {"skycoach",       {{"clientId", ""}, {"clientSecret", ""}}},
        {"u7buy",          {{"clientId", ""}, {"clientSecret", ""}}},
        {"funpay",         {{"clientId", ""}, {"clientSecret", "unused"}}},
        {"igvault",        {{"clientId", ""}, {"clientSecret", ""}}},
        {"gameflip",       {{"clientId", ""}, {"clientSecret", ""}}}
    });

    auto defPresets = GetDefaultImagePresets();
    json presetArr = json::array();
    for (const auto& p : defPresets) presetArr.push_back({{"name", p.name}, {"payload", p.payload}});
    writeIfMissing(IMAGE_PRESETS_FILE, presetArr);
    writeIfMissing(ELDORADO_IMGS_FILE, defPresets[0].payload);

    writeIfMissing(ELDORADO_ATTRS_FILE, json{
        {"35/Account", json{
            {"platform", "CrossPlatform"},
            {"offerAttributes", json::array()}
        }},
        {"35/Boosting", json{
            {"offerAttributes", json::array()}
        }},
        {"35/CustomItem", json{
            {"offerAttributes", json::array()}
        }},
        {"35/TopUp", json{
            {"offerAttributes", json::array()}
        }}
    });

    writeIfMissing(LISTINGS_FILE, json{
        {"delaySeconds", 10},
        {"listings", json::array({
            {
                {"tabIndex", 1},
                {"enabled", true},
                {"siteId", "eldorado"},
                {"offerTypeIndex", 0},
                {"presetIndex", 1},
                {"gameId", "35"},
                {"title", ""},
                {"description", ""},
                {"price", "1.00"},
                {"quantity", "1"},
                {"deliveryTime", "Minute20"},
                {"images", json::array()}
            }
        })}
    });
}

// Prompt dialog for "+ Save New Images Code"
struct SaveImageCodeDlgState {
    std::string name;
    std::string jsonCode;
    bool accepted = false;
};

static LRESULT CALLBACK SaveImageCodeDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    static SaveImageCodeDlgState* state = nullptr;
    static HWND hName, hCode;
    static HFONT hFont;

    switch (uMsg) {
        case WM_CREATE: {
            CREATESTRUCTW* cs = (CREATESTRUCTW*)lParam;
            state = (SaveImageCodeDlgState*)cs->lpCreateParams;
            hFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

            auto mk = [&](const wchar_t* cls, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id) {
                HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | style,
                                         x, y, w, h, hwnd, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
                SendMessageW(c, WM_SETFONT, (WPARAM)hFont, TRUE);
                return c;
            };

            mk(L"STATIC", L"Preset Name:", 0, 14, 14, 140, 20, 0);
            hName = mk(L"EDIT", L"Custom Pack", WS_BORDER | ES_AUTOHSCROLL, 14, 36, 470, 26, 501);

            mk(L"STATIC", L"Images JSON Code (Eldorado format):", 0, 14, 70, 470, 20, 0);
            std::wstring sample =
                L"{\r\n"
                L"  \"mainOfferImage\": {\r\n"
                L"    \"smallImage\": \"https://...\",\r\n"
                L"    \"largeImage\": \"https://...\",\r\n"
                L"    \"originalSizeImage\": \"https://...\"\r\n"
                L"  },\r\n"
                L"  \"offerImages\": []\r\n"
                L"}";
            hCode = mk(L"EDIT", sample.c_str(), WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL, 14, 92, 470, 210, 502);

            mk(L"BUTTON", L"Save Preset", BS_PUSHBUTTON, 284, 314, 95, 32, IDOK);
            mk(L"BUTTON", L"Cancel", BS_PUSHBUTTON, 389, 314, 95, 32, IDCANCEL);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, CLR_TEXT);
            SetBkColor(hdc, CLR_PANEL_DARK);
            static HBRUSH br = CreateSolidBrush(CLR_PANEL_DARK);
            return (LRESULT)br;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, CLR_TEXT);
            SetBkColor(hdc, CLR_CTRL_DARK);
            static HBRUSH br = CreateSolidBrush(CLR_CTRL_DARK);
            return (LRESULT)br;
        }
        case WM_COMMAND: {
            if (LOWORD(wParam) == IDOK) {
                std::string n = GetTextUtf8(hName);
                std::string c = GetTextUtf8(hCode);
                auto parsed = json::parse(c, nullptr, false);
                if (parsed.is_discarded() || !parsed.is_object()) {
                    MessageBoxW(hwnd, L"Invalid JSON object. Please check your syntax.", L"JSON Error", MB_ICONERROR);
                    return 0;
                }
                if (n.empty()) n = "Custom Pack";
                state->name = n;
                state->jsonCode = parsed.dump(4);
                state->accepted = true;
                DestroyWindow(hwnd);
            } else if (LOWORD(wParam) == IDCANCEL) {
                state->accepted = false;
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_DESTROY:
            DeleteObject(hFont);
            return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

static bool PromptSaveNewImageCode(HWND owner, SaveImageCodeDlgState& outState) {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = SaveImageCodeDlgProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"DarkSaveImgCodeDlg";
    wc.hbrBackground = CreateSolidBrush(CLR_PANEL_DARK);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    EnableWindow(owner, FALSE);
    HWND dlg = CreateWindowExW(0, L"DarkSaveImgCodeDlg", L"+ Save New Images Code",
                               WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                               CW_USEDEFAULT, CW_USEDEFAULT, 514, 395,
                               owner, nullptr, GetModuleHandleW(nullptr), &outState);
    ShowWindow(dlg, SW_SHOW);

    MSG msg;
    while (IsWindow(dlg) && GetMessage(&msg, nullptr, 0, 0)) {
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    return outState.accepted;
}

// ============================================================================
// WINHTTP NETWORKING HELPER
// ============================================================================
std::string SendHttpsRequest(const std::wstring& host, const std::wstring& path,
                             const std::wstring& method, const std::string& jsonBody = "",
                             const std::string& bearerToken = "",
                             const std::wstring& contentType = L"application/json; charset=utf-8",
                             const std::wstring& authHeader = L"Authorization",
                             const std::wstring& authPrefix = L"Bearer ") {
    // ...
    std::string response;
    HINTERNET hSession = WinHttpOpen(L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) MultiMarketplaceBot/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) return "{\"error\":\"WinHttpOpen failed\"}";
        HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (!hConnect) {
            WinHttpCloseHandle(hSession);
            return "{\"error\":\"WinHttpConnect failed\"}";
        }
        
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, method.c_str(), path.c_str(),
        nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
        if (hRequest) {
            std::wstring headers = L"Content-Type: " + contentType +
            L"\r\nAccept: application/json\r\nswagger: Swager request\r\n";
            if (!bearerToken.empty()) {
                headers += authHeader + L": " + authPrefix + ToWide(bearerToken) + L"\r\n";
            }
            
            BOOL sent = WinHttpSendRequest(hRequest,
                headers.c_str(), (DWORD)-1L,
                jsonBody.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)jsonBody.c_str(),
                (DWORD)jsonBody.size(),
                (DWORD)jsonBody.size(), 0);
                
                if (sent && WinHttpReceiveResponse(hRequest, nullptr)) {
            DWORD statusCode = 0;
            DWORD statusSize = sizeof(statusCode);
            WinHttpQueryHeaders(hRequest,
                                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX,
                                &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

            DWORD bytesAvailable = 0;
            while (WinHttpQueryDataAvailable(hRequest, &bytesAvailable) && bytesAvailable > 0) {
                std::string buffer(bytesAvailable, '\0');
                DWORD bytesRead = 0;
                if (WinHttpReadData(hRequest, &buffer[0], bytesAvailable, &bytesRead)) {
                    response.append(buffer, 0, bytesRead);
                }
            }

            if (response.empty()) response = "HTTP " + std::to_string(statusCode) + " (empty body)";
            else if (statusCode >= 400) response = "HTTP " + std::to_string(statusCode) + ": " + response;
        } else {
            response = "{\"error\":\"HTTPS failed code " + std::to_string(GetLastError()) + "\"}";
        }
        WinHttpCloseHandle(hRequest);
    }

    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return response;
}

// ============================================================================
// MARKETPLACE ADAPTERS
// ============================================================================
struct GenericListing {
    int offerTypeIndex = 0;
    std::string gameId;
    std::string title;
    std::string description;
    double price = 1.0;
    int quantity = 1;
    std::string deliveryTime;
    std::vector<std::string> images;
};

class MarketplaceProvider {
public:
    std::string accessToken = "";
    std::chrono::steady_clock::time_point tokenExpiry;
    bool isDemo = false;

    virtual ~MarketplaceProvider() = default;
    virtual std::string GetId() const = 0;
    virtual std::string GetDisplayName() const = 0;
    virtual bool Authenticate(const std::string& clientId, const std::string& clientSecret, std::string& errOut) = 0;
    virtual std::string PostListing(const GenericListing& item) = 0;

    bool NeedsTokenRefresh() const {
        if (accessToken.empty()) return true;
        auto secs = std::chrono::duration_cast<std::chrono::seconds>(
            tokenExpiry - std::chrono::steady_clock::now()
        ).count();
        return secs < 60;
    }

    long SecondsUntilExpiry() const {
        if (accessToken.empty()) return 0;
        auto secs = std::chrono::duration_cast<std::chrono::seconds>(
            tokenExpiry - std::chrono::steady_clock::now()
        ).count();
        return secs > 0 ? secs : 0;
    }
};

class EldoradoProvider : public MarketplaceProvider {
public:
    std::string GetId() const override { return "eldorado"; }
    std::string GetDisplayName() const override { return "Eldorado.gg"; }

    bool Authenticate(const std::string& clientId, const std::string& clientSecret, std::string& errOut) override {
        if (clientId == "admin" && clientSecret == "admin") {
            isDemo = true;
            accessToken = "DEMO_ELDORADO_TOKEN";
            tokenExpiry = std::chrono::steady_clock::now() + std::chrono::minutes(15);
            return true;
        }
        isDemo = false;

        json payload = {{"clientId", clientId}, {"clientSecret", clientSecret}};
        std::string res = SendHttpsRequest(L"www.eldorado.gg", L"/api/authentication/seller/token",
                                           L"POST", payload.dump());
        auto j = json::parse(res, nullptr, false);
        if (!j.is_discarded()) {
            if (j.contains("accessToken")) {
                accessToken = j["accessToken"];
                tokenExpiry = std::chrono::steady_clock::now() + std::chrono::minutes(15);
                return true;
            }
            if (j.contains("access_token")) {
                accessToken = j["access_token"];
                tokenExpiry = std::chrono::steady_clock::now() + std::chrono::minutes(15);
                return true;
            }
        }
        errOut = res;
        return false;
    }

    std::string PostListing(const GenericListing& item) override {
        int typeIdx = std::clamp(item.offerTypeIndex, 0, (int)OFFER_TYPES.size() - 1);
        std::wstring endpointPath = OFFER_TYPES[typeIdx].apiPath;

        const char* categoryEnums[] = { "Account", "CustomItem", "Boosting", "TopUp" };
        std::string categoryStr = categoryEnums[typeIdx];

        std::string deliveryEnum = item.deliveryTime;
        if (deliveryEnum.find("min") != std::string::npos || deliveryEnum.empty()) {
            deliveryEnum = "Minute20";
        }

        json detailsObj = {
            {"offerTitle", item.title},
            {"description", item.description},
            {"guaranteedDeliveryTime", deliveryEnum},
            {"pricing", {
                {"quantity", std::max(1, item.quantity)},
                {"minQuantity", 1},
                {"volumeDiscounts", json::array()},
                {"pricePerUnit", {{"amount", item.price}, {"currency", "USD"}}}
            }}
        };
        if (categoryStr == "Account") detailsObj["hasOriginalEmail"] = true;

        json webImages = json::array();
        for (const auto& img : item.images) {
            if (img.rfind("http://", 0) == 0 || img.rfind("https://", 0) == 0) {
                webImages.push_back({{"smallImage", img}, {"largeImage", img}, {"originalSizeImage", img}});
            }
        }
        if (!webImages.empty()) {
            detailsObj["mainOfferImage"] = webImages[0];
            detailsObj["offerImages"] = webImages;
        }

        std::ifstream imgIn(ELDORADO_IMGS_FILE);
        if (imgIn.is_open()) {
            json imgs = json::parse(imgIn, nullptr, false);
            if (imgs.is_object() && imgs.contains("mainOfferImage")) {
                detailsObj.update(imgs);
            }
        }

        json augmentedGameObj = {
            {"gameId", item.gameId},
            {"category", categoryStr},
            {"offerAttributes", json::array()}
        };
        std::ifstream extraIn(ELDORADO_ATTRS_FILE);
        if (extraIn.is_open()) {
            json all = json::parse(extraIn, nullptr, false);
            std::string key = item.gameId + "/" + categoryStr;
            if (all.is_object() && all.contains(key) && all[key].is_object()) {
                augmentedGameObj.update(all[key]);
            }
        }

        json payload = {{"details", detailsObj}, {"augmentedGame", augmentedGameObj}};
        if (isDemo) {
            payload["_endpoint"] = ToUtf8(endpointPath);
            return "[DEMO ELDORADO] " + payload.dump();
        }
        return SendHttpsRequest(L"www.eldorado.gg", endpointPath, L"POST", payload.dump(), accessToken);
    }
};

struct CustomSiteConfig {
    std::string id, name, host, authMode, authPath, authHeader, authPrefix;
    std::string idField, secretField, tokenResponseField;
    std::string listPath, gameField, titleField, descField, priceField, qtyField, deliveryField, imagesField;
};

static std::vector<CustomSiteConfig> GetDefaultMarketplaces() {
    return {
        {"g2g", "G2G", "sls.g2g.com", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/offers", "category_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"playerauctions", "PlayerAuctions", "api.playerauctions.com", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/offers", "game_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"zeusx", "ZeusX", "api.zeusx.com", "/v1/auth/token", "client_id", "client_secret", "access_token",
         "/v1/offers", "game_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"gameboost", "GameBoost", "api.gameboost.com", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/offers", "game_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"skycoach", "Skycoach", "api.skycoach.gg", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/offers", "game_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"u7buy", "U7Buy", "api.u7buy.com", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/offers", "game_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"funpay", "FunPay", "funpay.com", "", "golden_key", "", "access_token",
         "/v1/offers", "node_id", "title", "description", "price", "quantity", "delivery_time", ""},
        {"igvault", "IGVault", "api.igvault.com", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/offers", "game_id", "title", "description", "price", "quantity", "delivery_time", "images"},
        {"gameflip", "Gameflip", "production-api.gameflip.com", "/v1/auth/token", "api_key", "api_secret", "access_token",
         "/v1/listing", "category", "name", "description", "price", "quantity", "shipping_within_days", "photos"}
    };
}

class DynamicJsonProvider : public MarketplaceProvider {
    CustomSiteConfig cfg;
public:
    explicit DynamicJsonProvider(CustomSiteConfig c) : cfg(std::move(c)) {}

    std::string GetId() const override { return cfg.id; }
    std::string GetDisplayName() const override { return cfg.name; }

    bool Authenticate(const std::string& clientId, const std::string& clientSecret, std::string& errOut) override {
        if (clientId == "admin" && clientSecret == "admin") {
            isDemo = true;
            accessToken = "DEMO_" + cfg.id + "_TOKEN";
            tokenExpiry = std::chrono::steady_clock::now() + std::chrono::minutes(15);
            return true;
        }
        isDemo = false;
        if (cfg.authMode == "token_only" || cfg.authMode == "cookie_key" || cfg.authPath.empty()) {
            accessToken = clientId;
            tokenExpiry = std::chrono::steady_clock::now() + std::chrono::hours(24);
            return true;
        }

        json payload = {{cfg.idField, clientId}, {cfg.secretField, clientSecret}};
        std::string res = SendHttpsRequest(ToWide(cfg.host), ToWide(cfg.authPath), L"POST", payload.dump());
        auto j = json::parse(res, nullptr, false);
        if (!j.is_discarded() && j.contains(cfg.tokenResponseField)) {
            accessToken = j[cfg.tokenResponseField];
            tokenExpiry = std::chrono::steady_clock::now() + std::chrono::minutes(15);
            return true;
        }


        errOut = res;
        return false;
    }

    std::string PostListing(const GenericListing& item) override {
        json payload = {
            {cfg.gameField, item.gameId},
            {cfg.titleField, item.title},
            {cfg.descField, item.description},
            {cfg.priceField, item.price},
            {cfg.qtyField, item.quantity}
        };
        if (cfg.id == "gameflip") {
            int days = 1;
            try { days = std::max(1, std::stoi(item.deliveryTime)); } catch (...) { days = 1; }
            payload[cfg.deliveryField] = days;
        } else {
            payload[cfg.deliveryField] = item.deliveryTime;
        }
        if (!cfg.imagesField.empty() && !item.images.empty()) {
            payload[cfg.imagesField] = item.images;
        }
        if (isDemo) return "[DEMO " + cfg.name + "] " + payload.dump();
        return SendHttpsRequest(ToWide(cfg.host), ToWide(cfg.listPath), L"POST",
                        payload.dump(), accessToken,
                        L"application/json; charset=utf-8",
                        ToWide(cfg.authHeader), ToWide(cfg.authPrefix));

    }
};

// ============================================================================
// APPLICATION STATE & CONFIG PERSISTENCE
// ============================================================================
struct ListingTab {
    bool enabled = true;
    int providerIndex = 0;
    int offerTypeIndex = 0;
    int presetIndex = 1;
    std::string gameId = "35";
    std::string title = "";
    std::string description = "";
    std::string price = "1.00";
    std::string quantity = "1";
    std::string deliveryTime = "Minute20";
    std::vector<std::string> images;
};

struct SharedApp {
    std::mutex mtx;
    std::vector<std::unique_ptr<MarketplaceProvider>> providers;
    std::string logText = "Ready (Dark GUI). Site-specific options enabled and JSON files initialized.\r\n";
    std::atomic<bool> isRunning{false};
    std::atomic<bool> appClosing{false};
    int currentTab = 0;
    int delaySeconds = 10;
    std::vector<ListingTab> tabs;
} g_app;

HINSTANCE g_hInst = nullptr;
HWND g_hLoginWnd = nullptr;
HWND g_hMainWnd = nullptr;

static CustomSiteConfig ParseCustomSiteConfig(const json& entry) {
    CustomSiteConfig cfg;
    cfg.id                 = entry.value("id", "");
    cfg.name               = entry.value("name", cfg.id);
    cfg.host               = entry.value("host", "");
    cfg.authPath           = entry.value("authPath", "/v1/auth");
    cfg.idField            = entry.value("idField", "clientId");
    cfg.secretField        = entry.value("secretField", "clientSecret");
    cfg.tokenResponseField = entry.value("tokenResponseField", "accessToken");
    cfg.listPath           = entry.value("listPath", "/v1/offers");
    cfg.gameField          = entry.value("gameField", "gameId");
    cfg.titleField         = entry.value("titleField", "title");
    cfg.descField          = entry.value("descField", "description");
    cfg.priceField         = entry.value("priceField", "price");
    cfg.qtyField           = entry.value("qtyField", "quantity");
    cfg.deliveryField      = entry.value("deliveryField", "deliveryTime");
    cfg.imagesField        = entry.value("imagesField", "images");
    cfg.authMode           = entry.value("authMode", cfg.authPath.empty() ? "token_only" : "oauth_secret");
    cfg.authHeader         = entry.value("authHeader", "Authorization");
    cfg.authPrefix         = entry.value("authPrefix", "Bearer ");
    return cfg;
}

void ReloadAllProviders() {
    std::lock_guard<std::mutex> lock(g_app.mtx);
    g_app.providers.clear();
    g_app.providers.push_back(std::make_unique<EldoradoProvider>());

    std::vector<CustomSiteConfig> merged = GetDefaultMarketplaces();
    std::ifstream in(CUSTOM_SITES_FILE);
    if (!in.is_open()) {
        json templateJson = json::array();
        for (const auto& s : merged) {
            templateJson.push_back({
                {"id", s.id}, {"name", s.name}, {"host", s.host},
                {"authPath", s.authPath}, {"idField", s.idField}, {"secretField", s.secretField},
                {"tokenResponseField", s.tokenResponseField}, {"listPath", s.listPath},
                {"gameField", s.gameField}, {"titleField", s.titleField}, {"descField", s.descField},
                {"priceField", s.priceField}, {"qtyField", s.qtyField}, {"deliveryField", s.deliveryField},
                {"imagesField", s.imagesField}
            });
        }
        std::ofstream out(CUSTOM_SITES_FILE);
        out << templateJson.dump(4);
    } else {
        try {
            json arr;
            in >> arr;
            if (arr.is_array()) {
                for (const auto& entry : arr) {
                    CustomSiteConfig cfg = ParseCustomSiteConfig(entry);
                    if (cfg.id.empty() || cfg.host.empty() || cfg.id == "eldorado") continue;
                    bool replaced = false;
                    for (auto& existing : merged) {
                        if (existing.id == cfg.id) { existing = cfg; replaced = true; break; }
                    }
                    if (!replaced) merged.push_back(cfg);
                }
            }
        } catch (...) {}
    }

    for (const auto& cfg : merged) {
        g_app.providers.push_back(std::make_unique<DynamicJsonProvider>(cfg));
    }
}

void AppendLog(HWND hwnd, const std::string& msg) {
    {
        std::lock_guard<std::mutex> lock(g_app.mtx);
        g_app.logText += msg + "\r\n";
        if (g_app.logText.size() > 8000) g_app.logText.erase(0, g_app.logText.size() - 6000);
    }
    if (hwnd && IsWindow(hwnd)) PostMessage(hwnd, WM_UPDATE_LOG, 0, 0);
}

void SaveSiteCredentials(const std::string& siteId, const std::string& clientId, const std::string& clientSecret) {
    json root = json::object();
    std::ifstream in(API_CONFIG_FILE);
    if (in.is_open()) { try { in >> root; } catch (...) {} in.close(); }
    root[siteId] = {{"clientId", clientId}, {"clientSecret", clientSecret}};
    std::ofstream out(API_CONFIG_FILE);
    out << root.dump(4);
}

bool LoadSiteCredentials(const std::string& siteId, std::string& clientId, std::string& clientSecret) {
    std::ifstream in(API_CONFIG_FILE);
    if (!in.is_open()) return false;
    try {
        json root;
        in >> root;
        if (root.contains(siteId) && root[siteId].is_object()) {
            clientId = root[siteId].value("clientId", "");
            clientSecret = root[siteId].value("clientSecret", "");
            return !clientId.empty();
        }
    } catch (...) {}
    return false;
}

bool RefreshProviderToken(int providerIdx, std::string& errOut) {
    std::string siteId = g_app.providers[providerIdx]->GetId();
    std::string id, secret;
    if (!LoadSiteCredentials(siteId, id, secret)) {
        errOut = "No credentials saved for " + g_app.providers[providerIdx]->GetDisplayName() + " in " + API_CONFIG_FILE;
        return false;
    }
    std::lock_guard<std::mutex> lock(g_app.mtx);
    return g_app.providers[providerIdx]->Authenticate(id, secret, errOut);
}

void SaveListingsToJson() {
    std::lock_guard<std::mutex> lock(g_app.mtx);
    json root;
    root["delaySeconds"] = g_app.delaySeconds;
    root["listings"] = json::array();
    for (size_t i = 0; i < g_app.tabs.size(); ++i) {
        int pIdx = std::clamp(g_app.tabs[i].providerIndex, 0, (int)g_app.providers.size() - 1);
        root["listings"].push_back({
            {"tabIndex", (int)i + 1},
            {"enabled", g_app.tabs[i].enabled},
            {"siteId", g_app.providers[pIdx]->GetId()},
            {"offerTypeIndex", g_app.tabs[i].offerTypeIndex},
            {"presetIndex", g_app.tabs[i].presetIndex},
            {"gameId", g_app.tabs[i].gameId},
            {"title", g_app.tabs[i].title},
            {"description", g_app.tabs[i].description},
            {"price", g_app.tabs[i].price},
            {"quantity", g_app.tabs[i].quantity},
            {"deliveryTime", g_app.tabs[i].deliveryTime},
            {"images", g_app.tabs[i].images}
        });
    }
    std::ofstream out(LISTINGS_FILE);
    out << root.dump(4);
}

void LoadListingsFromJson() {
    std::ifstream in(LISTINGS_FILE);
    std::lock_guard<std::mutex> lock(g_app.mtx);
    g_app.tabs.clear();
    if (in.is_open()) {
        try {
            json root;
            in >> root;
            g_app.delaySeconds = root.value("delaySeconds", 10);
            if (root.contains("listings") && root["listings"].is_array()) {
                for (const auto& item : root["listings"]) {
                    ListingTab tab;
                    tab.enabled = item.value("enabled", true);
                    std::string savedSite = item.value("siteId", "eldorado");
                    tab.providerIndex = 0;
                    for (size_t p = 0; p < g_app.providers.size(); ++p) {
                        if (g_app.providers[p]->GetId() == savedSite) { tab.providerIndex = (int)p; break; }
                    }
                    tab.offerTypeIndex = std::clamp(item.value("offerTypeIndex", 0), 0, 3);
                    tab.presetIndex    = std::clamp(item.value("presetIndex", 1), 0, (int)COD_PRESETS.size() - 1);
                    tab.gameId         = item.value("gameId", "35");
                    tab.title          = item.value("title", "");
                    tab.description    = item.value("description", "");
                    tab.price          = item.value("price", "1.00");
                    tab.quantity       = item.value("quantity", "1");
                    tab.deliveryTime   = item.value("deliveryTime", "Minute20");
                    if (item.contains("images") && item["images"].is_array()) {
                        for (const auto& imgPath : item["images"]) {
                            if (imgPath.is_string()) tab.images.push_back(imgPath.get<std::string>());
                        }
                    }
                    g_app.tabs.push_back(tab);
                }
            }
        } catch (...) {}
    }
    if (g_app.tabs.empty()) g_app.tabs.push_back(ListingTab{});
}

// ============================================================================
// BACKGROUND WORKER
// ============================================================================
void AutoListingWorker(HWND hMainWnd) {
    AppendLog(hMainWnd, "[Loop] Multi-site auto-listing worker started.");
    while (g_app.isRunning && !g_app.appClosing) {
        std::vector<ListingTab> tabsCopy;
        int currentDelay = 10;
        {
            std::lock_guard<std::mutex> lock(g_app.mtx);
            tabsCopy = g_app.tabs;
            currentDelay = g_app.delaySeconds > 0 ? g_app.delaySeconds : 1;
        }
        bool anyEnabled = false;
        for (size_t i = 0; i < tabsCopy.size(); ++i) {
            if (!g_app.isRunning || g_app.appClosing) break;
            if (!tabsCopy[i].enabled) continue;
            anyEnabled = true;

            int pIdx = std::clamp(tabsCopy[i].providerIndex, 0, (int)g_app.providers.size() - 1);
            std::string siteName = g_app.providers[pIdx]->GetDisplayName();
            bool needsAuth = false;
            { std::lock_guard<std::mutex> lock(g_app.mtx); needsAuth = g_app.providers[pIdx]->NeedsTokenRefresh(); }
            if (needsAuth) {
                AppendLog(hMainWnd, "[Auth - " + siteName + "] Refreshing token...");
                std::string authErr;
                if (RefreshProviderToken(pIdx, authErr)) AppendLog(hMainWnd, "[Auth - " + siteName + "] Token active!");
                else { AppendLog(hMainWnd, "[Auth Error - " + siteName + "] " + authErr); continue; }
            }

            GenericListing item;
            item.offerTypeIndex = tabsCopy[i].offerTypeIndex;
            item.gameId = tabsCopy[i].gameId;
            item.title = tabsCopy[i].title;
            item.description = tabsCopy[i].description;
            try { item.price = std::stod(tabsCopy[i].price); } catch (...) { item.price = 1.0; }
            try { item.quantity = std::stoi(tabsCopy[i].quantity); } catch (...) { item.quantity = 1; }
            item.deliveryTime = tabsCopy[i].deliveryTime;
            item.images = tabsCopy[i].images;

            AppendLog(hMainWnd, "[Tab " + std::to_string(i + 1) + " -> " + siteName + "] Posting: " +
                      (item.title.empty() ? "(Untitled)" : item.title));
            std::string reply;
            { std::lock_guard<std::mutex> lock(g_app.mtx); reply = g_app.providers[pIdx]->PostListing(item); }
            AppendLog(hMainWnd, "[Tab " + std::to_string(i + 1) + " -> " + siteName + "] Reply: " + reply);
            for (int s = 0; s < currentDelay && g_app.isRunning && !g_app.appClosing; ++s) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
        if (!anyEnabled) {
            AppendLog(hMainWnd, "[Warning] No tabs enabled!");
            for (int s = 0; s < 3 && g_app.isRunning && !g_app.appClosing; ++s) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
    }
    AppendLog(hMainWnd, "[Loop] Stopped.");
}

// ============================================================================
// WINDOW 2: DARK GUI LISTING MANAGER WITH CUSTOM UI PER SITE
// ============================================================================
LRESULT CALLBACK ListingWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    static std::vector<HWND> hTabBtns;
    static HWND hBtnAddTab, hBtnDelTab, hChkEnabled, hCbSite, hLblOfferType, hCbOfferType;
    static HWND hCbCodPreset, hLblGameId, hGame, hTitle, hDesc;
    static HWND hPrice, hQty, hLblDelivery, hDelivery, hListImages, hBtnAddImgs, hBtnClrImgs, hDelay;
    static HWND hLblImgCode, hCbImgPreset, hBtnSaveImgCode, hBtnApplyImgPre, hBtnAttr;
    static HWND hBtnStart, hBtnStop, hLblToken, hLblSiteBadge, hLog;
    static HFONT hFont, hEmojiFont;
    static HBRUSH hBrBg, hBrPanel, hBrCtrl;
    static std::vector<Gdiplus::Image*> previewImages;
    static std::vector<ImageCodePreset> imagePresets;
    static bool showGalleryForCurrentSite = true;

    const RECT rcGallery = { 625, 95, 815, 245 };

    auto reloadImgPresetDropdown = [&](int selectIdx = 0) {
        SendMessageW(hCbImgPreset, CB_RESETCONTENT, 0, 0);
        for (const auto& p : imagePresets) {
            SendMessageW(hCbImgPreset, CB_ADDSTRING, 0, (LPARAM)ToWide(p.name).c_str());
        }
        if (!imagePresets.empty()) {
            SendMessageW(hCbImgPreset, CB_SETCURSEL, std::clamp(selectIdx, 0, (int)imagePresets.size() - 1), 0);
        }
    };

    auto applySiteUiProfile = [&](int providerIdx, int offerTypeIdxToSelect) {
        int pIdx = std::clamp(providerIdx, 0, (int)g_app.providers.size() - 1);
        std::string siteId = g_app.providers[pIdx]->GetId();
        SiteUiProfile prof = GetSiteUiProfile(siteId);

        showGalleryForCurrentSite = prof.usesImageGallery;

        // Offer type dropdown customized per site
        ShowWindow(hLblOfferType, prof.usesOfferType ? SW_SHOW : SW_HIDE);
        ShowWindow(hCbOfferType,  prof.usesOfferType ? SW_SHOW : SW_HIDE);
        if (prof.usesOfferType) {
            SendMessageW(hCbOfferType, CB_RESETCONTENT, 0, 0);
            for (const auto& lbl : prof.offerTypeLabels) {
                SendMessageW(hCbOfferType, CB_ADDSTRING, 0, (LPARAM)ToWide(lbl).c_str());
            }
            int sel = std::clamp(offerTypeIdxToSelect, 0, (int)prof.offerTypeLabels.size() - 1);
            SendMessageW(hCbOfferType, CB_SETCURSEL, sel, 0);
        }

        // Eldorado JSON Image Presets (hidden on sites that don't use JSON image files!)
        int showJsonImg = prof.usesJsonImagePresets ? SW_SHOW : SW_HIDE;
        ShowWindow(hLblImgCode,     showJsonImg);
        ShowWindow(hCbImgPreset,    showJsonImg);
        ShowWindow(hBtnApplyImgPre, showJsonImg);
        ShowWindow(hBtnSaveImgCode, showJsonImg);

        // Attributes button (Eldorado only)
        ShowWindow(hBtnAttr, prof.usesAttrEditor ? SW_SHOW : SW_HIDE);

        // Local image gallery controls (hidden on text-only sites like FunPay)
        int showGal = prof.usesImageGallery ? SW_SHOW : SW_HIDE;
        ShowWindow(hListImages, showGal);
        ShowWindow(hBtnAddImgs, showGal);
        ShowWindow(hBtnClrImgs, showGal);

        // Dynamic field labels per site
        SetTextUtf8(hLblGameId, prof.gameIdLabel);
        SetTextUtf8(hLblDelivery, prof.deliveryLabel);
        SetTextUtf8(hLblSiteBadge, prof.badgeText);

        InvalidateRect(hwnd, &rcGallery, TRUE);
    };

    auto reloadGalleryImages = [&](const std::vector<std::string>& paths) {
        for (auto* img : previewImages) delete img;
        previewImages.clear();
        SendMessageW(hListImages, LB_RESETCONTENT, 0, 0);
        for (const auto& p : paths) {
            size_t slash = p.find_last_of("\\/");
            std::string fileName = (slash == std::string::npos) ? p : p.substr(slash + 1);
            SendMessageW(hListImages, LB_ADDSTRING, 0, (LPARAM)ToWide(fileName).c_str());
            if (previewImages.size() < 4) {
                Gdiplus::Image* img = new Gdiplus::Image(ToWide(p).c_str());
                if (img->GetLastStatus() == Gdiplus::Ok) previewImages.push_back(img);
                else delete img;
            }
        }
        InvalidateRect(hwnd, &rcGallery, TRUE);
    };

    auto rebuildTabBar = [&]() {
        for (HWND btn : hTabBtns) if (btn && IsWindow(btn)) DestroyWindow(btn);
        hTabBtns.clear();

        int count = (int)g_app.tabs.size();
        int maxBarWidth = 515;
        int plusWidth = 34, minusWidth = 34;
        int tabWidth = std::clamp((maxBarWidth - plusWidth - minusWidth - 10) / std::max(1, count), 38, 105);

        int xPos = 20;
        for (int i = 0; i < count; ++i) {
            std::wstring label = (tabWidth < 68) ? (L"T" + std::to_wstring(i + 1)) : (L"Tab " + std::to_wstring(i + 1));
            HWND btn = CreateWindowExW(0, L"BUTTON", label.c_str(), WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                       xPos, 15, tabWidth - 3, 32, hwnd,
                                       (HMENU)(INT_PTR)(ID_TAB_BASE + i), g_hInst, nullptr);
            SendMessageW(btn, WM_SETFONT, (WPARAM)hFont, TRUE);
            EnableWindow(btn, i != g_app.currentTab);
            hTabBtns.push_back(btn);
            xPos += tabWidth;
        }
        SetWindowPos(hBtnAddTab, nullptr, xPos + 2, 15, plusWidth, 32, SWP_NOZORDER);
        SetWindowPos(hBtnDelTab, nullptr, xPos + plusWidth + 5, 15, minusWidth, 32, SWP_NOZORDER);
        EnableWindow(hBtnDelTab, count > 1);
    };

    auto syncUIToCurrentTab = [&]() {
        std::lock_guard<std::mutex> lock(g_app.mtx);
        if (g_app.tabs.empty()) return;
        int idx = std::clamp(g_app.currentTab, 0, (int)g_app.tabs.size() - 1);
        g_app.tabs[idx].enabled        = (SendMessageW(hChkEnabled, BM_GETCHECK, 0, 0) == BST_CHECKED);
        int selSite = (int)SendMessageW(hCbSite, CB_GETCURSEL, 0, 0);
        g_app.tabs[idx].providerIndex  = (selSite >= 0 && selSite < (int)g_app.providers.size()) ? selSite : 0;
        int selType = (int)SendMessageW(hCbOfferType, CB_GETCURSEL, 0, 0);
        g_app.tabs[idx].offerTypeIndex = (selType >= 0) ? selType : 0;
        int selPreset = (int)SendMessageW(hCbCodPreset, CB_GETCURSEL, 0, 0);
        g_app.tabs[idx].presetIndex    = (selPreset >= 0 && selPreset < (int)COD_PRESETS.size()) ? selPreset : 0;
        g_app.tabs[idx].gameId         = GetTextUtf8(hGame);
        g_app.tabs[idx].title          = GetTextUtf8(hTitle);
        g_app.tabs[idx].description    = GetTextUtf8(hDesc);
        g_app.tabs[idx].price          = GetTextUtf8(hPrice);
        g_app.tabs[idx].quantity       = GetTextUtf8(hQty);
        g_app.tabs[idx].deliveryTime   = GetTextUtf8(hDelivery);
        try { g_app.delaySeconds = std::max(1, std::stoi(GetTextUtf8(hDelay))); } catch (...) { g_app.delaySeconds = 10; }
    };

    auto loadTabToUI = [&](int newTab) {
        std::vector<std::string> imgsToLoad;
        int pIdx = 0, otIdx = 0;
        {
            std::lock_guard<std::mutex> lock(g_app.mtx);
            if (g_app.tabs.empty()) g_app.tabs.push_back(ListingTab{});
            g_app.currentTab = std::clamp(newTab, 0, (int)g_app.tabs.size() - 1);
            int idx = g_app.currentTab;
            pIdx  = g_app.tabs[idx].providerIndex;
            otIdx = g_app.tabs[idx].offerTypeIndex;

            SendMessageW(hChkEnabled, BM_SETCHECK, g_app.tabs[idx].enabled ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(hCbSite, CB_SETCURSEL, pIdx, 0);
            SendMessageW(hCbCodPreset, CB_SETCURSEL, g_app.tabs[idx].presetIndex, 0);
            SetTextUtf8(hGame, g_app.tabs[idx].gameId);
            SetTextUtf8(hTitle, g_app.tabs[idx].title);
            SetTextUtf8(hDesc, g_app.tabs[idx].description);
            SetTextUtf8(hPrice, g_app.tabs[idx].price);
            SetTextUtf8(hQty, g_app.tabs[idx].quantity);
            SetTextUtf8(hDelivery, g_app.tabs[idx].deliveryTime);
            SetTextUtf8(hDelay, std::to_string(g_app.delaySeconds));
            imgsToLoad = g_app.tabs[idx].images;
        }
        applySiteUiProfile(pIdx, otIdx);
        reloadGalleryImages(imgsToLoad);
        rebuildTabBar();
    };

    switch (uMsg) {
        case WM_CREATE: {
            LoadListingsFromJson();
            imagePresets = LoadImagePresets();

            hBrBg    = CreateSolidBrush(CLR_BG_DARK);
            hBrPanel = CreateSolidBrush(CLR_PANEL_DARK);
            hBrCtrl  = CreateSolidBrush(CLR_CTRL_DARK);

            hFont = CreateFontW(17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
            hEmojiFont = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                     DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                     CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Emoji");

            auto mk = [&](const wchar_t* cls, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id) {
                HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | style,
                                         x, y, w, h, hwnd, (HMENU)(INT_PTR)id, g_hInst, nullptr);
                SendMessageW(c, WM_SETFONT, (WPARAM)hFont, TRUE);
                return c;
            };

            hBtnAddTab = mk(L"BUTTON", L"+", BS_PUSHBUTTON, 130, 15, 34, 32, ID_BTN_ADD_TAB);
            hBtnDelTab = mk(L"BUTTON", L"-", BS_PUSHBUTTON, 168, 15, 34, 32, ID_BTN_DEL_TAB);
            hLblToken  = mk(L"STATIC", L"Token: --:--", 0, 565, 22, 250, 24, ID_LBL_TOKEN_TIME);

            hChkEnabled = mk(L"BUTTON", L"Enable tab", BS_AUTOCHECKBOX, 20, 60, 110, 24, ID_CHK_ENABLED);

            mk(L"STATIC", L"Site:", 0, 145, 62, 40, 22, 0);
            hCbSite = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 190, 58, 220, 220, ID_CB_SITE);
            for (const auto& p : g_app.providers) {
                SendMessageW(hCbSite, CB_ADDSTRING, 0, (LPARAM)ToWide(p->GetDisplayName()).c_str());
            }

            hLblOfferType = mk(L"STATIC", L"Offer Type:", 0, 425, 62, 90, 22, ID_LBL_OFFER_TYPE);
            hCbOfferType  = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 520, 58, 295, 160, ID_CB_OFFER_TYPE);

            mk(L"STATIC", L"CoD Preset (20):", 0, 20, 98, 155, 22, 0);
            hCbCodPreset = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 180, 95, 430, 260, ID_CB_COD_PRESET);
            for (const auto& preset : COD_PRESETS) {
                SendMessageW(hCbCodPreset, CB_ADDSTRING, 0, (LPARAM)ToWide(preset.label).c_str());
            }

            hLblGameId = mk(L"STATIC", L"Game ID:", 0, 20, 133, 155, 22, ID_LBL_GAME_ID);
            hGame = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 180, 130, 430, 26, ID_EDIT_GAME);

            mk(L"STATIC", L"Offer Title:", 0, 20, 168, 155, 22, 0);
            hTitle = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 180, 165, 430, 28, ID_EDIT_TITLE);
            SendMessageW(hTitle, WM_SETFONT, (WPARAM)hEmojiFont, TRUE);

            mk(L"STATIC", L"Description:", 0, 20, 205, 155, 22, 0);
            hDesc = mk(L"EDIT", L"", WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL, 180, 202, 430, 95, ID_EDIT_DESC);
            SendMessageW(hDesc, WM_SETFONT, (WPARAM)hEmojiFont, TRUE);

            // Right column: Eldorado-only JSON image preset dropdown + Save button
            hLblImgCode     = mk(L"STATIC", L"Image Code:", 0, 625, 250, 90, 20, ID_LBL_IMG_CODE);
            hCbImgPreset    = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 625, 270, 190, 160, ID_CB_IMG_PRESET);
            reloadImgPresetDropdown(0);
            hBtnApplyImgPre = mk(L"BUTTON", L"Use Preset", BS_PUSHBUTTON, 625, 298, 72, 26, ID_BTN_APPLY_IMG_PRE);
            hBtnSaveImgCode = mk(L"BUTTON", L"+ Save New Images Code", BS_PUSHBUTTON, 701, 298, 114, 26, ID_BTN_SAVE_IMG_CODE);

            hListImages = mk(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, 625, 328, 190, 24, ID_LIST_IMAGES);
            hBtnAddImgs = mk(L"BUTTON", L"Add Images...", BS_PUSHBUTTON, 625, 355, 118, 26, ID_BTN_ADD_IMGS);
            hBtnClrImgs = mk(L"BUTTON", L"Clear", BS_PUSHBUTTON, 748, 355, 67, 26, ID_BTN_CLR_IMGS);

            mk(L"STATIC", L"Price ($):", 0, 20, 312, 75, 22, 0);
            hPrice = mk(L"EDIT", L"1.00", WS_BORDER | ES_AUTOHSCROLL, 100, 309, 100, 26, ID_EDIT_PRICE);

            mk(L"STATIC", L"Quantity:", 0, 215, 312, 75, 22, 0);
            hQty = mk(L"EDIT", L"1", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 290, 309, 90, 26, ID_EDIT_QTY);

            hLblDelivery = mk(L"STATIC", L"Delivery:", 0, 395, 312, 75, 22, ID_LBL_DELIVERY);
            hDelivery = mk(L"EDIT", L"Minute20", WS_BORDER | ES_AUTOHSCROLL, 470, 309, 140, 26, ID_EDIT_DELIVERY);

            mk(L"STATIC", L"Delay (sec):", 0, 20, 350, 85, 22, 0);
            hDelay = mk(L"EDIT", L"10", WS_BORDER | ES_AUTOHSCROLL | ES_NUMBER, 110, 347, 70, 26, ID_EDIT_DELAY);
            hLblSiteBadge = mk(L"STATIC", L"", 0, 195, 350, 420, 22, ID_LBL_SITE_BADGE);

            mk(L"BUTTON", L"Save All to JSON", BS_PUSHBUTTON, 20, 386, 150, 34, ID_BTN_SAVE_JSON);
            hBtnStart = mk(L"BUTTON", L"Start Loop", BS_PUSHBUTTON, 185, 386, 145, 34, ID_BTN_START_LOOP);
            hBtnStop  = mk(L"BUTTON", L"Stop Loop", BS_PUSHBUTTON, 345, 386, 145, 34, ID_BTN_STOP_LOOP);
            EnableWindow(hBtnStop, FALSE);
            hBtnAttr  = mk(L"BUTTON", L"Attributes...", BS_PUSHBUTTON, 505, 386, 150, 34, ID_BTN_ATTR_EDITOR);

            hLog = mk(L"EDIT", L"", WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, 20, 430, 795, 180, ID_EDIT_LOG);
            SendMessageW(hLog, WM_SETFONT, (WPARAM)hEmojiFont, TRUE);

            loadTabToUI(0);
            SetTimer(hwnd, 1, 1000, nullptr);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, (HWND)lParam == hLblSiteBadge ? CLR_MUTED : CLR_TEXT);
            SetBkColor(hdc, CLR_BG_DARK);
            return (LRESULT)hBrBg;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, CLR_TEXT);
            SetBkColor(hdc, CLR_CTRL_DARK);
            return (LRESULT)hBrCtrl;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            FillRect(hdc, &ps.rcPaint, hBrBg);

            if (showGalleryForCurrentSite) {
                HBRUSH bgBrush = CreateSolidBrush(RGB(22, 22, 26));
                FillRect(hdc, &rcGallery, bgBrush);
                DeleteObject(bgBrush);
                HPEN pen = CreatePen(PS_SOLID, 1, CLR_BORDER);
                HPEN oldPen = (HPEN)SelectObject(hdc, pen);
                SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, rcGallery.left, rcGallery.top, rcGallery.right, rcGallery.bottom);
                SelectObject(hdc, oldPen);
                DeleteObject(pen);

                if (!previewImages.empty()) {
                    Gdiplus::Graphics graphics(hdc);
                    graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                    int totalW = rcGallery.right - rcGallery.left;
                    int totalH = rcGallery.bottom - rcGallery.top;
                    if (previewImages.size() == 1) {
                        graphics.DrawImage(previewImages[0], (INT)(rcGallery.left + 2), (INT)(rcGallery.top + 2),
                                           (INT)(totalW - 4), (INT)(totalH - 4));
                    } else {
                        int cellW = (totalW - 6) / 2, cellH = (totalH - 6) / 2;
                        for (size_t idx = 0; idx < previewImages.size() && idx < 4; ++idx) {
                            int x = rcGallery.left + 2 + (int)(idx % 2) * (cellW + 2);
                            int y = rcGallery.top + 2 + (int)(idx / 2) * (cellH + 2);
                            graphics.DrawImage(previewImages[idx], (INT)x, (INT)y, (INT)cellW, (INT)cellH);
                        }
                    }
                } else {
                    SetBkMode(hdc, TRANSPARENT);
                    SetTextColor(hdc, CLR_MUTED);
                    SelectObject(hdc, hFont);
                    RECT textRc = rcGallery;
                    DrawTextW(hdc, L"No Images\n(Click Add Images)", -1, &textRc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
                }
            } else {
                HBRUSH bgBrush = CreateSolidBrush(RGB(20, 20, 24));
                FillRect(hdc, &rcGallery, bgBrush);
                DeleteObject(bgBrush);
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, CLR_MUTED);
                SelectObject(hdc, hFont);
                RECT textRc = rcGallery;
                DrawTextW(hdc, L"This site does\nnot use images", -1, &textRc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
            }

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id >= ID_TAB_BASE && id < ID_TAB_BASE + (int)g_app.tabs.size()) {
                syncUIToCurrentTab();
                loadTabToUI(id - ID_TAB_BASE);
            } else if (id == ID_BTN_ADD_TAB && code == BN_CLICKED) {
                syncUIToCurrentTab();
                int newIdx = 0;
                { std::lock_guard<std::mutex> lock(g_app.mtx); g_app.tabs.push_back(ListingTab{}); newIdx = (int)g_app.tabs.size() - 1; }
                loadTabToUI(newIdx);
                AppendLog(hwnd, "[Tabs] Added Tab " + std::to_string(newIdx + 1) + ".");
            } else if (id == ID_BTN_DEL_TAB && code == BN_CLICKED) {
                if (g_app.tabs.size() > 1) {
                    int nextIdx = 0;
                    {
                        std::lock_guard<std::mutex> lock(g_app.mtx);
                        g_app.tabs.erase(g_app.tabs.begin() + g_app.currentTab);
                        nextIdx = std::min(g_app.currentTab, (int)g_app.tabs.size() - 1);
                    }
                    loadTabToUI(nextIdx);
                    AppendLog(hwnd, "[Tabs] Closed tab.");
                }
            } else if (id == ID_CB_SITE && code == CBN_SELCHANGE) {
                int selSite = (int)SendMessageW(hCbSite, CB_GETCURSEL, 0, 0);
                if (selSite >= 0 && selSite < (int)g_app.providers.size()) {
                    SiteUiProfile prof = GetSiteUiProfile(g_app.providers[selSite]->GetId());
                    if (!prof.deliveryDefault.empty()) SetTextUtf8(hDelivery, prof.deliveryDefault);
                    applySiteUiProfile(selSite, 0);
                }
                syncUIToCurrentTab();
            } else if (id == ID_CB_COD_PRESET && code == CBN_SELCHANGE) {
                int sel = (int)SendMessageW(hCbCodPreset, CB_GETCURSEL, 0, 0);
                if (sel > 0 && sel < (int)COD_PRESETS.size()) {
                    SetTextUtf8(hGame, COD_PRESETS[sel].apiGameId);
                    SendMessageW(hCbOfferType, CB_SETCURSEL, COD_PRESETS[sel].defaultOfferType, 0);
                }
                syncUIToCurrentTab();
            } else if (id == ID_CB_IMG_PRESET && code == CBN_SELCHANGE) {
                int sel = (int)SendMessageW(hCbImgPreset, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < (int)imagePresets.size()) {
                    ApplyImagePresetToEldoradoFile(imagePresets[sel]);
                    AppendLog(hwnd, "[Images] Selected Eldorado preset: " + imagePresets[sel].name);
                }
            } else if (id == ID_BTN_APPLY_IMG_PRE && code == BN_CLICKED) {
                int sel = (int)SendMessageW(hCbImgPreset, CB_GETCURSEL, 0, 0);
                if (sel >= 0 && sel < (int)imagePresets.size()) {
                    ApplyImagePresetToEldoradoFile(imagePresets[sel]);
                    AppendLog(hwnd, "[Images] Applied '" + imagePresets[sel].name + "' -> " + ELDORADO_IMGS_FILE);
                }
            } else if (id == ID_BTN_SAVE_IMG_CODE && code == BN_CLICKED) {
                SaveImageCodeDlgState st;
                if (PromptSaveNewImageCode(hwnd, st)) {
                    ImageCodePreset newPreset{st.name, json::parse(st.jsonCode)};
                    imagePresets.push_back(newPreset);
                    SaveImagePresets(imagePresets);
                    ApplyImagePresetToEldoradoFile(newPreset);
                    reloadImgPresetDropdown((int)imagePresets.size() - 1);
                    AppendLog(hwnd, "[Images] Saved new preset '" + newPreset.name + "' to " + IMAGE_PRESETS_FILE);
                }
            } else if (id == ID_BTN_ADD_IMGS && code == BN_CLICKED) {
                std::vector<wchar_t> fileBuf(32768, L'\0');
                OPENFILENAMEW ofn = {};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = L"Image Files (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = fileBuf.data();
                ofn.nMaxFile = (DWORD)fileBuf.size();
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_NOCHANGEDIR;
                if (GetOpenFileNameW(&ofn)) {
                    std::vector<std::string> addedPaths;
                    const wchar_t* ptr = fileBuf.data();
                    std::wstring dirOrSingle = ptr;
                    ptr += dirOrSingle.size() + 1;
                    if (*ptr == L'\0') addedPaths.push_back(ToUtf8(dirOrSingle));
                    else {
                        while (*ptr != L'\0') {
                            std::wstring fileName = ptr;
                            addedPaths.push_back(ToUtf8(dirOrSingle + L"\\" + fileName));
                            ptr += fileName.size() + 1;
                        }
                    }
                    std::vector<std::string> updatedList;
                    {
                        std::lock_guard<std::mutex> lock(g_app.mtx);
                        int idx = std::clamp(g_app.currentTab, 0, (int)g_app.tabs.size() - 1);
                        for (const auto& p : addedPaths) g_app.tabs[idx].images.push_back(p);
                        updatedList = g_app.tabs[idx].images;
                    }
                    reloadGalleryImages(updatedList);
                    AppendLog(hwnd, "[Images] Added " + std::to_string(addedPaths.size()) + " image(s).");
                }
            } else if (id == ID_BTN_CLR_IMGS && code == BN_CLICKED) {
                {
                    std::lock_guard<std::mutex> lock(g_app.mtx);
                    int idx = std::clamp(g_app.currentTab, 0, (int)g_app.tabs.size() - 1);
                    g_app.tabs[idx].images.clear();
                }
                reloadGalleryImages({});
                AppendLog(hwnd, "[Images] Cleared images on current tab.");
            } else if (id == ID_CB_OFFER_TYPE && code == CBN_SELCHANGE) {
                syncUIToCurrentTab();
            } else if (id == ID_BTN_ATTR_EDITOR && code == BN_CLICKED) {
                OpenAttributeEditor(hwnd, g_hInst, GetTextUtf8(hGame));
            } else if (id == ID_BTN_SAVE_JSON && code == BN_CLICKED) {
                syncUIToCurrentTab();
                SaveListingsToJson();
                AppendLog(hwnd, "[File] Saved " + std::to_string(g_app.tabs.size()) + " tab(s) to " + LISTINGS_FILE);
            } else if (id == ID_BTN_START_LOOP && code == BN_CLICKED) {
                if (!g_app.isRunning) {
                    syncUIToCurrentTab();
                    SaveListingsToJson();
                    g_app.isRunning = true;
                    EnableWindow(hBtnStart, FALSE);
                    EnableWindow(hBtnStop, TRUE);
                    std::thread(AutoListingWorker, hwnd).detach();
                }
            } else if (id == ID_BTN_STOP_LOOP && code == BN_CLICKED) {
                g_app.isRunning = false;
                EnableWindow(hBtnStart, TRUE);
                EnableWindow(hBtnStop, FALSE);
                AppendLog(hwnd, "[Loop] Stopping after current wait...");
            }
            return 0;
        }

        case WM_TIMER: {
            std::lock_guard<std::mutex> lock(g_app.mtx);
            if (!g_app.tabs.empty() && !g_app.providers.empty()) {
                int idx = std::clamp(g_app.currentTab, 0, (int)g_app.tabs.size() - 1);
                int pIdx = std::clamp(g_app.tabs[idx].providerIndex, 0, (int)g_app.providers.size() - 1);
                long secs = g_app.providers[pIdx]->SecondsUntilExpiry();
                wchar_t buf[100];
                std::wstring siteW = ToWide(g_app.providers[pIdx]->GetDisplayName());
                if (secs > 0) swprintf(buf, 100, L"%s Token: %02ld:%02ld", siteW.c_str(), secs / 60, secs % 60);
                else swprintf(buf, 100, L"%s Token: Auto-auth on start", siteW.c_str());
                SetWindowTextW(hLblToken, buf);
            }
            return 0;
        }

        case WM_UPDATE_LOG: {
            std::string copy;
            { std::lock_guard<std::mutex> lock(g_app.mtx); copy = g_app.logText; }
            SetTextUtf8(hLog, copy);
            SendMessageW(hLog, EM_SETSEL, copy.size(), copy.size());
            SendMessageW(hLog, EM_SCROLLCARET, 0, 0);
            return 0;
        }

        case WM_DESTROY:
            g_app.appClosing = true;
            g_app.isRunning = false;
            for (auto* img : previewImages) delete img;
            previewImages.clear();
            hTabBtns.clear();
            DeleteObject(hFont);
            DeleteObject(hEmojiFont);
            DeleteObject(hBrBg);
            DeleteObject(hBrPanel);
            DeleteObject(hBrCtrl);
            g_hMainWnd = nullptr;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

void OpenListingManagerWindow() {
    if (g_hMainWnd && IsWindow(g_hMainWnd)) { SetForegroundWindow(g_hMainWnd); return; }
    WNDCLASSW wc = {};
    wc.lpfnWndProc = ListingWindowProc;
    wc.hInstance = g_hInst;
    wc.lpszClassName = L"MultiSiteListingWindow";
    wc.hbrBackground = CreateSolidBrush(CLR_BG_DARK);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    g_hMainWnd = CreateWindowExW(0, L"MultiSiteListingWindow", L"Multi-Site Auto-Listing Manager (Dark)",
                                 WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
                                 CW_USEDEFAULT, CW_USEDEFAULT, 850, 665,
                                 nullptr, nullptr, g_hInst, nullptr);
    ShowWindow(g_hMainWnd, SW_SHOW);
}

// ============================================================================
// WINDOW 1: DARK GUI API CREDENTIALS SETUP WINDOW
// ============================================================================
LRESULT CALLBACK LoginWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    static HWND hCbSite, hIdEdit, hSecretEdit, hBtnConnect, hLblStatus;
    static HFONT hFont;
    static HBRUSH hBrBg, hBrCtrl;
    static std::string lastMsg;

    auto populateSiteDropdown = [&]() {
        SendMessageW(hCbSite, CB_RESETCONTENT, 0, 0);
        for (const auto& p : g_app.providers) {
            SendMessageW(hCbSite, CB_ADDSTRING, 0, (LPARAM)ToWide(p->GetDisplayName()).c_str());
        }
        SendMessageW(hCbSite, CB_SETCURSEL, 0, 0);
    };

    auto loadSelectedSiteToFields = [&]() {
        int idx = (int)SendMessageW(hCbSite, CB_GETCURSEL, 0, 0);
        if (idx < 0 || idx >= (int)g_app.providers.size()) idx = 0;
        std::string id, secret;
        LoadSiteCredentials(g_app.providers[idx]->GetId(), id, secret);
        SetTextUtf8(hIdEdit, id);
        SetTextUtf8(hSecretEdit, secret);
    };

    switch (uMsg) {
        case WM_CREATE: {
            hBrBg   = CreateSolidBrush(CLR_BG_DARK);
            hBrCtrl = CreateSolidBrush(CLR_CTRL_DARK);
            hFont = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

            auto mk = [&](const wchar_t* cls, const wchar_t* txt, DWORD style, int x, int y, int w, int h, int id) {
                HWND c = CreateWindowExW(0, cls, txt, WS_CHILD | WS_VISIBLE | style,
                                         x, y, w, h, hwnd, (HMENU)(INT_PTR)id, g_hInst, nullptr);
                SendMessageW(c, WM_SETFONT, (WPARAM)hFont, TRUE);
                return c;
            };

            mk(L"STATIC", L"Marketplace:", 0, 25, 18, 110, 22, 0);
            hCbSite = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 140, 15, 225, 220, ID_LOGIN_SITE_CB);
            mk(L"BUTTON", L"Reload", BS_PUSHBUTTON, 370, 14, 95, 28, ID_LOGIN_RELOAD);

            mk(L"STATIC", L"Client ID / API Key / golden_key (or 'admin'):", 0, 25, 58, 380, 22, 0);
            hIdEdit = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 25, 83, 440, 28, ID_LOGIN_ID);

            mk(L"STATIC", L"Client Secret (or 'admin' / unused for FunPay):", 0, 25, 123, 380, 22, 0);
            hSecretEdit = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL | ES_PASSWORD, 25, 148, 440, 28, ID_LOGIN_SECRET);

            hBtnConnect = mk(L"BUTTON", L"Save & Connect", BS_PUSHBUTTON, 25, 192, 190, 34, ID_LOGIN_BTN);
            mk(L"BUTTON", L"Open Listings ->", BS_PUSHBUTTON, 230, 192, 235, 34, ID_LOGIN_OPEN_BTN);
            hLblStatus  = mk(L"STATIC", L"All 10 marketplaces + JSON config files auto-created.", 0, 25, 236, 440, 45, ID_LOGIN_STATUS);

            populateSiteDropdown();
            loadSelectedSiteToFields();
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, CLR_TEXT);
            SetBkColor(hdc, CLR_BG_DARK);
            return (LRESULT)hBrBg;
        }
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, CLR_TEXT);
            SetBkColor(hdc, CLR_CTRL_DARK);
            return (LRESULT)hBrCtrl;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == ID_LOGIN_SITE_CB && HIWORD(wParam) == CBN_SELCHANGE) loadSelectedSiteToFields();
            else if (id == ID_LOGIN_RELOAD && HIWORD(wParam) == BN_CLICKED) {
                ReloadAllProviders();
                populateSiteDropdown();
                loadSelectedSiteToFields();
                SetTextUtf8(hLblStatus, "Reloaded all marketplaces!");
            } else if (id == ID_LOGIN_BTN && HIWORD(wParam) == BN_CLICKED) {
                int siteIdx = (int)SendMessageW(hCbSite, CB_GETCURSEL, 0, 0);
                std::string cid = GetTextUtf8(hIdEdit);
                std::string sec = GetTextUtf8(hSecretEdit);
                if (cid.empty()) {
                    SetTextUtf8(hLblStatus, "Please enter your API Key / Client ID.");
                    return 0;
                }

                std::string siteId = g_app.providers[siteIdx]->GetId();
                SaveSiteCredentials(siteId, cid, sec);
                EnableWindow(hBtnConnect, FALSE);
                SetTextUtf8(hLblStatus, "Saved to api_config.json. Verifying credentials...");
                std::thread([hwnd, siteIdx]() {
                    std::string err;
                    if (RefreshProviderToken(siteIdx, err)) {
                        lastMsg = g_app.providers[siteIdx]->GetDisplayName() + " connected!";
                        PostMessage(hwnd, WM_LOGIN_SUCCESS, 0, 0);
                    } else {
                        lastMsg = "Auth failed: " + err;
                        PostMessage(hwnd, WM_LOGIN_FAIL, 0, 0);
                    }
                }).detach();
            } else if (id == ID_LOGIN_OPEN_BTN && HIWORD(wParam) == BN_CLICKED) {
                OpenListingManagerWindow();
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_LOGIN_SUCCESS:
            OpenListingManagerWindow();
            DestroyWindow(hwnd);
            return 0;
        case WM_LOGIN_FAIL:
            EnableWindow(hBtnConnect, TRUE);
            SetTextUtf8(hLblStatus, lastMsg);
            return 0;
        case WM_DESTROY:
            DeleteObject(hFont);
            DeleteObject(hBrBg);
            DeleteObject(hBrCtrl);
            g_hLoginWnd = nullptr;
            if (!g_hMainWnd) PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    g_hInst = hInstance;
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);

    EnsureAllConfigFilesExist();
    ReloadAllProviders();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = LoginWindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"MultiSiteLoginWindow";
    wc.hbrBackground = CreateSolidBrush(CLR_BG_DARK);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    g_hLoginWnd = CreateWindowExW(0, L"MultiSiteLoginWindow", L"Marketplace API Setup (Dark)",
                                 WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
                                 CW_USEDEFAULT, CW_USEDEFAULT, 505, 325,
                                 nullptr, nullptr, hInstance, nullptr);
    ShowWindow(g_hLoginWnd, nCmdShow);

    MSG msg = {};
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    Gdiplus::GdiplusShutdown(gdiplusToken);
    return 0;
}