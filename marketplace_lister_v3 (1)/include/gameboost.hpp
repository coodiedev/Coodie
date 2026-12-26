#pragma once
// GameBoost account offers through the official API (api.gameboost.com).
#include <windows.h>
#include <winhttp.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "json.hpp"

namespace gb {
using json = nlohmann::json;
enum { KEY = 1, GAME, TITLE, DESC, PRICE, IMAGES, LOGINS, DATA, OUT_BOX, FIND, LOAD, CREATE };
static HWND g_wnd = nullptr;

static std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    if (n) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string Get(HWND w, int id) {
    HWND c = GetDlgItem(w, id);
    std::wstring t(GetWindowTextLengthW(c) + 1, L'\0');
    int len = GetWindowTextW(c, &t[0], (int)t.size());
    int n = WideCharToMultiByte(CP_UTF8, 0, t.data(), len, nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    if (n) WideCharToMultiByte(CP_UTF8, 0, t.data(), len, &s[0], n, nullptr, nullptr);
    std::string clean;
    for (char ch : s) if (ch != '\r') clean += ch;
    return clean;
}
static void Set(HWND w, int id, const std::string& s) {
    std::string out;
    for (char ch : s) { if (ch == '\n') out += '\r'; if (ch != '\r') out += ch; }
    SetDlgItemTextW(w, id, Wide(out).c_str());
}
static std::vector<std::string> Lines(const std::string& s) {
    std::vector<std::string> out;
    std::istringstream in(s);
    std::string line;
    while (std::getline(in, line)) if (!line.empty()) out.push_back(line);
    return out;
}

// Returns the HTTP status, or 0 if the connection failed.
static DWORD Call(const wchar_t* method, const std::string& path, const std::string& token,
                  const std::string& body, std::string& reply) {
    DWORD status = 0, size = sizeof(status);
    HINTERNET s = WinHttpOpen(L"Lister/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    HINTERNET c = s ? WinHttpConnect(s, L"api.gameboost.com", INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET r = c ? WinHttpOpenRequest(c, method, Wide(path).c_str(), nullptr, nullptr, nullptr,
                                         WINHTTP_FLAG_SECURE) : nullptr;
    std::wstring head = L"Content-Type: application/json\r\nAccept: application/json\r\nAuthorization: Bearer " +
                        Wide(token) + L"\r\n";
    if (r && WinHttpSendRequest(r, head.c_str(), (DWORD)-1, (LPVOID)body.data(), (DWORD)body.size(),
                                (DWORD)body.size(), 0) && WinHttpReceiveResponse(r, nullptr)) {
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr,
                            &status, &size, nullptr);
        char buf[4096];
        DWORD got = 0;
        while (WinHttpReadData(r, buf, sizeof(buf), &got) && got) reply.append(buf, got);
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return status;
}

static void SaveKey(const std::string& key) {
    json all = json::object();
    std::ifstream in("api_config.json");
    if (in.is_open()) all = json::parse(in, nullptr, false);
    in.close();
    if (!all.is_object()) return;   // never overwrite a file that cannot be read
    all["gameboost"] = {{"clientId", key}};
    std::ofstream("api_config.json") << all.dump(4);
}
static std::string LoadKey() {
    std::ifstream in("api_config.json");
    if (!in.is_open()) return "";
    json all = json::parse(in, nullptr, false);
    if (!all.is_object() || !all.contains("gameboost") || !all["gameboost"].is_object()) return "";
    return all["gameboost"].value("clientId", "");
}

static void Run(HWND w, int id) {
    std::string key = Get(w, KEY), game = Get(w, GAME), reply;
    if (key.empty()) { Set(w, OUT_BOX, "Enter your GameBoost API token."); return; }
    SaveKey(key);

    if (id == FIND) {
        DWORD st = Call(L"GET", "/v2/games?per_page=200", key, "", reply);
        json j = json::parse(reply, nullptr, false);
        std::string found;
        if (st == 200 && j.is_object() && j.contains("data") && j["data"].is_array())
            for (auto& g : j["data"]) {
                std::string slug = g.value("slug", "");
                if (game.empty() || slug.find(game) != std::string::npos) found += slug + "\n";
            }
        Set(w, OUT_BOX, found.empty() ? "HTTP " + std::to_string(st) + "\n" + reply : "Game slugs:\n" + found);
    } else if (id == LOAD) {
        if (game.empty() || game.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos) {
            Set(w, OUT_BOX, "Enter a game slug. Type call, then press Find game."); return;
        }
        DWORD st = Call(L"GET", "/v2/account-offers/templates/" + game, key, "", reply);
        json j = json::parse(reply, nullptr, false);
        if (st == 200 && j.is_object() && j.contains("template")) {
            json data = j["template"].value("account_data", json::object());
            Set(w, DATA, data.dump(2));
            Set(w, OUT_BOX, "Replace the sample values in Account data with this account's real details.");
        } else Set(w, OUT_BOX, "HTTP " + std::to_string(st) + "\n" + reply);
    } else if (id == CREATE) {
        double price = 0;
        try { price = std::stod(Get(w, PRICE)); } catch (...) {}
        json data = json::parse(Get(w, DATA), nullptr, false);
        auto images = Lines(Get(w, IMAGES)), logins = Lines(Get(w, LOGINS));
        if (game.empty() || Get(w, TITLE).empty() || Get(w, DESC).empty() || price < 0.99 ||
            images.empty() || logins.empty() || !data.is_object()) {
            Set(w, OUT_BOX, "Fill every box. Price is at least 0.99 EUR. Account data must be valid JSON "
                            "(press Load fields).");
            return;
        }
        for (auto& l : logins)   // "Login: a | Password: b" becomes two lines
            for (size_t p; (p = l.find(" | ")) != std::string::npos;) l.replace(p, 3, "\n");
        if (MessageBoxW(w, L"Create this offer on GameBoost?", L"Confirm", MB_YESNO) != IDYES) return;
        json body = {{"game", game}, {"title", Get(w, TITLE)}, {"description", Get(w, DESC)},
                     {"price", price}, {"credentials", logins}, {"image_urls", images},
                     {"account_data", data}};
        DWORD st = Call(L"POST", "/v2/account-offers/create", key, body.dump(), reply);
        json j = json::parse(reply, nullptr, false);
        if (st >= 200 && st < 300) {
            std::string state = "unknown";
            if (j.is_object() && j.contains("data") && j["data"].is_object())
                state = j["data"].value("status", "unknown");
            Set(w, LOGINS, "");
            Set(w, OUT_BOX, "Created. Status: " + state + "\nCheck it in your GameBoost dashboard. "
                            "If it is a draft, list it there.");
        } else Set(w, OUT_BOX, "Failed, HTTP " + std::to_string(st) + "\n" + reply);
    }
}

static LRESULT CALLBACK Proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COMMAND && LOWORD(wp) >= FIND && LOWORD(wp) <= CREATE) {
        SetCursor(LoadCursor(nullptr, IDC_WAIT));
        try { Run(w, LOWORD(wp)); }
        catch (const std::exception& e) { Set(w, OUT_BOX, std::string("Error: ") + e.what()); }
        return 0;
    }
    if (msg == WM_DESTROY) { g_wnd = nullptr; return 0; }
    return DefWindowProcW(w, msg, wp, lp);
}
}  // namespace gb

inline void OpenGameBoost(HWND parent, HINSTANCE inst, const std::string& title, const std::string& desc) {
    using namespace gb;
    if (g_wnd) { SetForegroundWindow(g_wnd); return; }
    WNDCLASSW wc = {};
    wc.lpfnWndProc = gb::Proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"GameBoostWindow";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    g_wnd = CreateWindowExW(0, L"GameBoostWindow", L"GameBoost", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                            CW_USEDEFAULT, CW_USEDEFAULT, 640, 700, parent, nullptr, inst, nullptr);
    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int wd, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, wd, h, g_wnd,
                                 (HMENU)(INT_PTR)id, inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
    };
    auto row = [&](const wchar_t* label, int id, int y, int h, DWORD style) {
        mk(L"STATIC", label, 0, 12, y + 4, 140, 20, 0);
        mk(L"EDIT", L"", WS_BORDER | style, 160, y, 450, h, id);
    };
    DWORD one = ES_AUTOHSCROLL;
    DWORD many = ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN | WS_VSCROLL;
    row(L"API token", KEY, 10, 24, one | ES_PASSWORD);
    row(L"Game slug", GAME, 40, 24, one);
    mk(L"BUTTON", L"Find game", 0, 160, 70, 110, 28, FIND);
    mk(L"BUTTON", L"Load fields", 0, 280, 70, 110, 28, LOAD);
    row(L"Title", TITLE, 106, 24, one);
    row(L"Description", DESC, 136, 80, many);
    row(L"Price (EUR)", PRICE, 222, 24, one);
    row(L"Picture links (one per line)", IMAGES, 252, 60, many);
    row(L"Logins (one account per line)", LOGINS, 318, 48, many);
    row(L"Account data", DATA, 372, 140, many);
    mk(L"BUTTON", L"Create offer", 0, 160, 520, 140, 30, CREATE);
    row(L"Result", OUT_BOX, 558, 90, many | ES_READONLY);
    Set(g_wnd, KEY, LoadKey());
    Set(g_wnd, TITLE, title);
    Set(g_wnd, DESC, desc);
    Set(g_wnd, OUT_BOX, "1. Type call, press Find game.  2. Put the slug in Game slug, press Load fields.");
}