#pragma once
// Popup editor for CoD account attributes. Writes eldorado_attributes.json.
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <string>
#include "json.hpp"

namespace attred {

using json = nlohmann::json;

struct Field {
    const wchar_t* label;
    const char* numericId;   // exact count
    const char* selectId;    // matching range
    const char* prefix;
    int minValue, maxValue;
    int limit1, limit2, limit3;  // upper bounds of the first three ranges
    const char* r1; const char* r2; const char* r3; const char* r4;
};

static const Field FIELDS[] = {
    {L"Level (1-1000)",     "call-of-duty-level",            "cod-level",      "level-",      1, 1000, 19, 55, 99, "119", "2055", "5699", "100plus"},
    {L"Prestige (0-10)",    "call-of-duty-prestige",         "cod-prestige",   "prestige-",   0,   10,  0,  5,  9, "0",   "15",   "69",   "10plus"},
    {L"Skins (0-200)",      "call-of-duty-skins-count",      "cod-skins",      "skins-",      0,  200,  0,  9, 49, "0",   "19",   "1049", "50plus"},
    {L"Blueprints (0-200)", "call-of-duty-blueprints-count", "cod-blueprints", "blueprints-", 0,  200,  0,  9, 49, "0",   "19",   "1049", "50plus"},
    {L"Camos (0-1900)",     "call-of-duty-camos-count",      "cod-camos",      "camos-",      0, 1900,  0,  9, 32, "0",   "19",   "1032", "33plus"},
    {L"Bundles (0-100)",    "call-of-duty-bundles-count",    "cod-bundles",    "bundles-",    0,  100,  0,  9, 49, "0",   "19",   "1049", "50plus"},
};
static const int FIELD_COUNT = 6;
static const int SAVE_ID = 100;
static const char* FILE_NAME = "eldorado_attributes.json";

static std::string g_key;
static HWND g_wnd = nullptr;

static json ReadAll() {
    std::ifstream in(FILE_NAME);
    if (!in.is_open()) return json::object();
    json all = json::parse(in, nullptr, false);
    return all.is_object() ? all : json::object();
}

static void LoadFields(HWND hwnd) {
    json all = ReadAll();
    for (int i = 0; i < FIELD_COUNT; ++i) {
        int value = FIELDS[i].minValue;
        if (all.contains(g_key) && all[g_key].is_object() && all[g_key].contains("offerAttributes")) {
            for (const auto& a : all[g_key]["offerAttributes"]) {
                if (a.is_object() && a.contains("id") && a["id"] == FIELDS[i].numericId &&
                    a.contains("value") && a["value"].is_number()) {
                    value = a["value"].get<int>();
                }
            }
        }
        SetDlgItemInt(hwnd, i + 1, (UINT)value, FALSE);
    }
}

static bool Save(HWND hwnd) {
    json list = json::array();
    for (int i = 0; i < FIELD_COUNT; ++i) {
        const Field& f = FIELDS[i];
        BOOL ok = FALSE;
        int v = (int)GetDlgItemInt(hwnd, i + 1, &ok, FALSE);
        if (!ok || v < f.minValue || v > f.maxValue) {
            MessageBoxW(hwnd, (std::wstring(L"Check this value: ") + f.label).c_str(),
                        L"Attributes", MB_ICONWARNING);
            return false;
        }
        const char* range = v <= f.limit1 ? f.r1 : v <= f.limit2 ? f.r2 : v <= f.limit3 ? f.r3 : f.r4;
        json values = json::array();
        values.push_back(std::string(f.prefix) + range);
        list.push_back({{"id", f.selectId}, {"type", "Select"}, {"values", values}});
        list.push_back({{"id", f.numericId}, {"type", "Numeric"}, {"value", v}});
    }
    json all = ReadAll();
    all[g_key]["offerAttributes"] = list;
    all[g_key]["tradeEnvironmentId"] = "2-9";   // platform + game picked on the sell form
    std::ofstream out(FILE_NAME);
    out << all.dump(4);
    return out.good();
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
            mk(L"STATIC", FIELDS[i].label, 0, 20, 23 + i * 34, 140, 0);
            mk(L"EDIT", L"", WS_BORDER | ES_NUMBER, 170, 20 + i * 34, 100, i + 1);
        }
        mk(L"BUTTON", L"Save", BS_PUSHBUTTON, 170, 232, 100, SAVE_ID);
        LoadFields(hwnd);
        return 0;
    }
    if (msg == WM_COMMAND && LOWORD(wParam) == SAVE_ID) {
        if (Save(hwnd)) DestroyWindow(hwnd);
        return 0;
    }
    if (msg == WM_DESTROY) {
        g_wnd = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace attred

inline void OpenAttributeEditor(HWND parent, HINSTANCE inst, const std::string& gameId) {
    if (attred::g_wnd) DestroyWindow(attred::g_wnd);
    attred::g_key = gameId + "/Account";

    WNDCLASSW wc = {};
    wc.lpfnWndProc = attred::Proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"AttrEditorWindow";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    attred::g_wnd = CreateWindowExW(0, L"AttrEditorWindow", L"Account Attributes",
                                    WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                    CW_USEDEFAULT, CW_USEDEFAULT, 310, 315,
                                    parent, nullptr, inst, nullptr);
}
