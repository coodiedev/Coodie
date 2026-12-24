#pragma once
// "Add Site" window. Saves a site to custom_sites.json.
#include <windows.h>
#include <fstream>
#include <string>
#include "json.hpp"

namespace sited {

using json = nlohmann::json;

struct Field { const wchar_t* label; const char* key; const wchar_t* preset; };

static const Field FIELDS[] = {
    {L"Site ID (short, e.g. mysite)", "id", L""},
    {L"Site name", "name", L""},
    {L"API host (e.g. api.site.com)", "host", L""},
    {L"Login path (empty = API key)", "authPath", L"/v1/auth/token"},
    {L"Login: ID field", "idField", L"api_key"},
    {L"Login: secret field", "secretField", L"api_secret"},
    {L"Token field in reply", "tokenResponseField", L"access_token"},
    {L"Create-listing path", "listPath", L"/v1/offers"},
    {L"Game field", "gameField", L"game_id"},
    {L"Title field", "titleField", L"title"},
    {L"Description field", "descField", L"description"},
    {L"Price field", "priceField", L"price"},
    {L"Quantity field", "qtyField", L"quantity"},
    {L"Delivery field", "deliveryField", L"delivery_time"},
    {L"Images field", "imagesField", L"images"},
};
static const int FIELD_COUNT = 15;
static const int SAVE_ID = 100;
static const char* FILE_NAME = "custom_sites.json";

static HWND g_wnd = nullptr;
static int g_reloadId = 0;

static std::string Text(HWND hwnd, int id) {
    wchar_t wide[512] = {};
    GetDlgItemTextW(hwnd, id, wide, 512);
    char utf8[2048] = {};
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof(utf8), nullptr, nullptr);
    return utf8;
}

static void Warn(HWND hwnd, const wchar_t* message) {
    MessageBoxW(hwnd, message, L"Add Site", MB_ICONWARNING);
}

static bool Save(HWND hwnd) {
    json site = json::object();
    for (int i = 0; i < FIELD_COUNT; ++i) site[FIELDS[i].key] = Text(hwnd, i + 1);

    std::string id = site["id"];
    std::string host = site["host"];
    size_t scheme = host.find("://");
    if (scheme != std::string::npos) host = host.substr(scheme + 3);
    host = host.substr(0, host.find('/'));   // paths belong in the path boxes
    site["host"] = host;

    if (id.empty() || host.empty() || id == "eldorado") {
        Warn(hwnd, L"Enter a Site ID (not \"eldorado\") and an API host.");
        return false;
    }

    json all = json::array();
    std::ifstream in(FILE_NAME);
    if (in.is_open()) {
        all = json::parse(in, nullptr, false);
        in.close();
        if (!all.is_array()) {
            Warn(hwnd, L"custom_sites.json is broken. Fix it first.");
            return false;
        }
    }

    bool replaced = false;
    for (auto& entry : all) {
        if (entry.is_object() && entry.contains("id") && entry["id"] == id) {
            if (MessageBoxW(hwnd, L"That Site ID already exists. Replace it?", L"Add Site",
                            MB_YESNO | MB_ICONQUESTION) != IDYES) return false;
            entry = site;
            replaced = true;
        }
    }
    if (!replaced) all.push_back(site);

    std::ofstream out(FILE_NAME);
    out << all.dump(4);
    out.close();
    return !out.fail();
}

static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_CREATE) {
        HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
        auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int id) {
            HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, 24,
                                     hwnd, (HMENU)(INT_PTR)id, nullptr, nullptr);
            SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        };
        for (int i = 0; i < FIELD_COUNT; ++i) {
            mk(L"STATIC", FIELDS[i].label, 0, 15, 18 + i * 30, 190, 0);
            mk(L"EDIT", FIELDS[i].preset, WS_BORDER | ES_AUTOHSCROLL, 210, 15 + i * 30, 220, i + 1);
        }
        mk(L"BUTTON", L"Save Site", BS_PUSHBUTTON, 210, 475, 120, SAVE_ID);
        return 0;
    }
    if (msg == WM_COMMAND && LOWORD(wParam) == SAVE_ID) {
        if (Save(hwnd)) {
            HWND parent = GetWindow(hwnd, GW_OWNER);
            if (parent) SendMessageW(parent, WM_COMMAND, MAKEWPARAM(g_reloadId, BN_CLICKED), 0);
            DestroyWindow(hwnd);
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        g_wnd = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace sited

inline void OpenSiteEditor(HWND parent, HINSTANCE inst, int reloadId) {
    if (sited::g_wnd) DestroyWindow(sited::g_wnd);
    sited::g_reloadId = reloadId;

    WNDCLASSW wc = {};
    wc.lpfnWndProc = sited::Proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"SiteEditorWindow";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    sited::g_wnd = CreateWindowExW(0, L"SiteEditorWindow", L"Add Site",
                                   WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                   CW_USEDEFAULT, CW_USEDEFAULT, 465, 555,
                                   parent, nullptr, inst, nullptr);
}
