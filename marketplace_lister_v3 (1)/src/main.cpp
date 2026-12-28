#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <commdlg.h>
#include <objidl.h>
#include <shellapi.h>
#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>
#include <atomic>
#include <filesystem>
#include <iterator>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "json.hpp"
#if __has_include("attr_editor.hpp")
#include "attr_editor.hpp"
#else
static void OpenAttributeEditor(HWND, HINSTANCE, const std::string&) {
    ShellExecuteW(nullptr, L"open", L"notepad.exe", L"eldorado_attributes.json", nullptr, SW_SHOW);
}
#endif
#include "site_editor.hpp"

using json = nlohmann::json;

// ---------------------------------------------------------------- basics
static std::wstring Wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string Utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::string Get(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring w(n + 1, L'\0');
    GetWindowTextW(h, &w[0], n + 1);
    w.resize(n);
    return Utf8(w);
}
static void Set(HWND h, const std::string& s) { SetWindowTextW(h, Wide(s).c_str()); }
static json ReadJson(const char* file) {
    std::ifstream in(file);
    if (!in.is_open()) return json::object();
    json j = json::parse(in, nullptr, false);
    return j.is_discarded() ? json::object() : j;
}
static void WriteJson(const char* file, const json& j) {
    std::ofstream out(file);
    out << j.dump(4, ' ', false, json::error_handler_t::replace);
}
static std::string Str(const json& j, const char* key, const std::string& fallback = "") {
    return j.is_object() && j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : fallback;
}
static bool Exists(const wchar_t* f) { return GetFileAttributesW(f) != INVALID_FILE_ATTRIBUTES; }

// Find the JSON files even when app.exe is started from build\ or another folder.
static void FindDataFolder() {
    if (Exists(L"api_config.json") || Exists(L"listings.json")) return;
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring dir = path;
    dir = dir.substr(0, dir.find_last_of(L"\\/"));
    SetCurrentDirectoryW(dir.c_str());
    if (!Exists(L"api_config.json") && !Exists(L"listings.json") &&
        (Exists(L"..\\api_config.json") || Exists(L"..\\listings.json")))
        SetCurrentDirectoryW(L"..");
}

// ---------------------------------------------------------------- network
struct Reply { int status = 0; std::string body; };

static Reply Https(const std::string& host, const std::string& path, const std::string& body,
                   const std::wstring& extraHeaders, const wchar_t* verb = L"POST") {
    Reply r;
    HINTERNET s = WinHttpOpen(L"MarketplaceLister/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    HINTERNET c = s ? WinHttpConnect(s, Wide(host).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
    HINTERNET q = c ? WinHttpOpenRequest(c, verb, Wide(path).c_str(), nullptr, nullptr, nullptr,
                                         WINHTTP_FLAG_SECURE) : nullptr;
    if (q) {
        std::wstring h = L"Accept: application/json\r\nswagger: Swager request\r\n" + extraHeaders;
        if (extraHeaders.find(L"Content-Type:") == std::wstring::npos)
            h += L"Content-Type: application/json; charset=utf-8\r\n";
        if (WinHttpSendRequest(q, h.c_str(), (DWORD)-1L, (LPVOID)body.data(), (DWORD)body.size(),
                               (DWORD)body.size(), 0) && WinHttpReceiveResponse(q, nullptr)) {
            DWORD code = 0, size = sizeof(code);
            WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &size, nullptr);
            r.status = (int)code;
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(q, &avail) && avail) {
                std::string buf(avail, '\0');
                DWORD got = 0;
                if (!WinHttpReadData(q, &buf[0], avail, &got)) break;
                r.body.append(buf, 0, got);
            }
        } else {
            r.body = "Connection failed, Windows error " + std::to_string(GetLastError());
        }
        WinHttpCloseHandle(q);
    } else {
        r.body = "Could not open a connection to " + host;
    }
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return r;
}

// ---------------------------------------------------------------- sites
struct Site { std::string id, name; json cfg; };   // cfg is empty for Eldorado

static std::vector<Site> LoadSites() {
    std::vector<Site> sites = {{"eldorado", "Eldorado.gg", json::object()}};
    sites.push_back({"gameboost", "GameBoost", json::object()});
    sites.push_back({"skycoach", "Skycoach", json::object()});
    json arr = ReadJson("custom_sites.json");
    if (arr.is_array())
        for (const auto& e : arr)
            if (!Str(e, "id").empty() && !Str(e, "host").empty() && Str(e, "id") != "gameboost" && Str(e, "id") != "skycoach")
                sites.push_back({Str(e, "id"), Str(e, "name", Str(e, "id")), e});
    return sites;
}

static bool Login(const Site& site, std::string& token, bool& demo, std::string& err) {
    json creds = ReadJson("api_config.json");
    json mine = creds.is_object() && creds.contains(site.id) ? creds[site.id] : json::object();
    std::string id = Str(mine, "clientId"), secret = Str(mine, "clientSecret");
    demo = id == "admin" && secret == "admin";
    if (demo) { token = "DEMO"; return true; }
    if (site.id == "gameboost" || site.id == "skycoach") {   // fixed API token, no login request
        token = id;
        if (id.empty()) err = "No " + site.name + " API token saved.";
        return !id.empty();
    }
    bool eldo = site.id == "eldorado";
    std::string authPath = eldo ? "/api/authentication/seller/token" : Str(site.cfg, "authPath", "/v1/auth");
    if (id.empty()) { err = "No credentials saved for " + site.name; return false; }
    if (authPath.empty()) { token = id; return true; }
    json body;
    body[eldo ? "clientId" : Str(site.cfg, "idField", "clientId")] = id;
    body[eldo ? "clientSecret" : Str(site.cfg, "secretField", "clientSecret")] = secret;
    Reply r = Https(eldo ? "www.eldorado.gg" : Str(site.cfg, "host"), authPath, body.dump(), L"");
    json j = json::parse(r.body, nullptr, false);
    token = Str(j, eldo ? "accessToken" : Str(site.cfg, "tokenResponseField", "accessToken").c_str());
    if (token.empty() && eldo) token = Str(j, "access_token");
    if (!token.empty()) return true;
    err = "HTTP " + std::to_string(r.status) + " " + r.body;
    return false;
}

// ---------------------------------------------------------------- listings
struct Listing {
    std::string siteId = "eldorado", gameId = "35", title, description, price = "1.00",
                delivery = "Minute20", mainImage;
    std::string gbGame, gbPrice, gbLinks, gbData, gbRules, gbLogins, skHours = "24";
    std::string gbManual, gbTime, gbUnit = "hours";
    int type = 0, count = 1, times = 1, platforms = -1;   // platforms: one bit per ticked box
    std::vector<std::string> images;
};

static json ToJson(const Listing& l) {
    return {{"siteId", l.siteId}, {"gameId", l.gameId}, {"title", l.title}, {"description", l.description},
            {"price", l.price}, {"deliveryTime", l.delivery}, {"mainImage", l.mainImage},
            {"offerTypeIndex", l.type}, {"count", l.count}, {"times", l.times}, {"images", l.images}, {"platforms", l.platforms},
            {"gbGame", l.gbGame}, {"gbPrice", l.gbPrice}, {"gbLinks", l.gbLinks}, {"gbData", l.gbData}, {"gbRules", l.gbRules}, {"skHours", l.skHours},
            {"gbManual", l.gbManual}, {"gbTime", l.gbTime}, {"gbUnit", l.gbUnit}};
}
static Listing FromJson(const json& j) {
    Listing l;
    l.siteId = Str(j, "siteId", l.siteId);
    l.gameId = Str(j, "gameId", "35");
    l.title = Str(j, "title");
    l.description = Str(j, "description");
    l.price = Str(j, "price", "1.00");
    l.delivery = Str(j, "deliveryTime", "Minute20");
    if (l.delivery == "15 mins") l.delivery = "Minute20";
    l.mainImage = Str(j, "mainImage");
    l.gbGame = Str(j, "gbGame"); l.gbPrice = Str(j, "gbPrice");
    l.gbLinks = Str(j, "gbLinks"); l.gbData = Str(j, "gbData"); l.gbRules = Str(j, "gbRules"); l.skHours = Str(j, "skHours", "24");
    l.gbManual = Str(j, "gbManual"); l.gbTime = Str(j, "gbTime"); l.gbUnit = Str(j, "gbUnit", "hours");
    if (j.contains("platforms") && j["platforms"].is_number_integer()) l.platforms = j["platforms"].get<int>();
    if (j.contains("offerTypeIndex") && j["offerTypeIndex"].is_number_integer()) l.type = std::clamp(j["offerTypeIndex"].get<int>(), 0, 3);
    if (j.contains("count") && j["count"].is_number_integer()) l.count = std::clamp(j["count"].get<int>(), 1, 50);
    if (j.contains("times") && j["times"].is_number_integer()) l.times = std::clamp(j["times"].get<int>(), 1, 20);
    if (j.contains("images") && j["images"].is_array())
        for (const auto& i : j["images"]) if (i.is_string()) l.images.push_back(i.get<std::string>());
    return l;
}

static const char* TYPE_NAMES[] = {"Account", "CustomItem", "Boosting", "TopUp"};
static const char* TYPE_PATHS[] = {"/api/v1/account-management/me/offers", "/api/v1/items/me/offers",
                                   "/api/v1/boosting/me/offers", "/api/v1/top-ups/me/offers"};

static bool Https_(const std::string& s) { return s.rfind("https://", 0) == 0 || s.rfind("http://", 0) == 0; }
static json ImageRef(const std::string& ref) {
    return {{"smallImage", ref}, {"largeImage", ref}, {"originalSizeImage", ref}};
}

// Builds the request body. tradeEnv is empty when no platform box is ticked.
static bool BuildPayload(const Site& site, const Listing& l, const std::string& tradeEnv,
                         json& out, std::string& err) {
    double price = 0;
    try { price = std::stod(l.price); } catch (...) {}
    if (price <= 0) { err = "Enter a price above 0."; return false; }
    if (l.title.empty()) { err = "Enter a title."; return false; }

    if (site.id != "eldorado") {
        const json& c = site.cfg;
        out = json::object();
        out[Str(c, "gameField", "gameId")] = l.gameId;
        out[Str(c, "titleField", "title")] = l.title;
        out[Str(c, "descField", "description")] = l.description;
        out[Str(c, "priceField", "price")] = price;
        out[Str(c, "qtyField", "quantity")] = 1;
        out[Str(c, "deliveryField", "deliveryTime")] = l.delivery;
        json urls = json::array();
        for (const auto& i : l.images) if (Https_(i)) urls.push_back(i);
        std::string field = Str(c, "imagesField", "images");
        if (!field.empty() && !urls.empty()) out[field] = urls;
        return true;
    }

    std::string category = TYPE_NAMES[l.type];
    json details = {
        {"offerTitle", l.title}, {"description", l.description}, {"guaranteedDeliveryTime", l.delivery},
        {"pricing", {{"quantity", l.count}, {"minQuantity", 1}, {"volumeDiscounts", json::array()},
                     {"pricePerUnit", {{"amount", price}, {"currency", "USD"}}}}}};
    if (l.type == 0) details["hasOriginalEmail"] = true;

    // Older setup file still works as the default for every listing.
    json file = ReadJson("eldorado_images.json");
    if (file.is_object() && file.contains("mainOfferImage")) details.update(file);
    // The Main image box on the listing wins over the file.
    if (!l.mainImage.empty()) {
        json ref = l.mainImage[0] == '{' || l.mainImage[0] == '[' ? json::parse(l.mainImage, nullptr, false) : ImageRef(l.mainImage);
        if (ref.is_discarded()) { err = "Main image box: that JSON is not valid."; return false; }
        if (ref.contains("mainOfferImage")) ref = ref["mainOfferImage"];
        json all = ref.is_array() ? ref : json::array({ref});
        if (all.empty()) { err = "Main image box is empty."; return false; }
        details["mainOfferImage"] = all[0];
        details["offerImages"] = all;
    }
    if (!details.contains("mainOfferImage"))
        for (const auto& i : l.images)
            if (Https_(i)) { details["mainOfferImage"] = ImageRef(i); details["offerImages"] = json::array({ImageRef(i)}); break; }
    if (!details.contains("mainOfferImage")) {
        err = "No main image. Fill the Main image box with an Eldorado image reference (see README).";
        return false;
    }

    json game = {{"gameId", l.gameId}, {"category", category}, {"offerAttributes", json::array()}};
    json attrs = ReadJson("eldorado_attributes.json");
    std::string key = l.gameId + "/" + category;
    if (attrs.is_object() && attrs.contains(key) && attrs[key].is_object()) game.update(attrs[key]);
    if (tradeEnv == "none") game.erase("tradeEnvironmentId");
    else if (!tradeEnv.empty()) game["tradeEnvironmentId"] = tradeEnv;
    out = {{"details", details}, {"augmentedGame", game}};
    return true;
}

// ---------------------------------------------------------------- UI state
#define WM_APP_LOG  (WM_APP + 1)
#define WM_APP_DONE (WM_APP + 2)
#define WM_APP_AI   (WM_APP + 3)

enum {
    C_PICK = 100, C_NEW, C_DEL, C_SITE, C_TYPE, C_GAME, C_TITLE, C_DESC, C_PRICE, C_COUNT, C_DELIVERY,
    C_MAIN, C_ADDIMG, C_CLRIMG, C_IMGLIST, C_PLAT0, C_PLAT1, C_PLAT2, C_PLAT3, C_ALL, C_ENV0, C_ENV1, C_ENV2, C_ENV3, C_SITES,
    C_DELAY, C_SAVE, C_POST, C_STOP, C_ATTR, C_ADDSITE, C_RELOAD, C_KEY, C_SECRET, C_CONNECT,
    C_LOG, C_ASK, C_SEND, C_AUTO, C_TAB0, C_GBGAME = C_TAB0 + 8, C_GBPRICE, C_GBLINKS, C_GBLOGINS, C_GBDATA, C_GBFIND, C_GBLOAD, C_IMGKEY, C_TIMES, C_SKHOURS, C_COUNTN
};
static const char* PLATFORMS[] = {"Battle.net", "PlayStation", "Xbox", "Steam"};
static const RECT PREVIEW = {470, 330, 650, 440};

static HINSTANCE g_inst;
static HWND g_wnd, g_c[C_COUNTN];
static std::vector<Site> g_sites;
static std::vector<Listing> g_list;
static int g_cur = 0;
static std::atomic<bool> g_stop{false}, g_busy{false}, g_aiBusy{false};
static std::unique_ptr<Gdiplus::Image> g_preview;
static std::vector<std::pair<std::wstring, HWND>> g_labels;
static bool g_gb = false, g_sk = false;   // GameBoost / Skycoach layout is showing

static void PostText(UINT msg, const std::string& text) {
    auto* p = new std::string(text);
    if (!PostMessageW(g_wnd, msg, 0, (LPARAM)p)) delete p;
}
static void Log(const std::string& text) { PostText(WM_APP_LOG, text); }

static int Sel(int id) { return max(0, (int)SendMessageW(g_c[id], CB_GETCURSEL, 0, 0)); }
static bool Checked(int id) { return GetPropW(g_c[id], L"on") != nullptr; }
static void Check(int id, bool on) {
    if (on) SetPropW(g_c[id], L"on", (HANDLE)1); else RemovePropW(g_c[id], L"on");
    InvalidateRect(g_c[id], nullptr, TRUE);
}

static void ReadForm() {
    Listing& l = g_list[g_cur];
    int s = Sel(C_SITE);
    if (s < (int)g_sites.size()) l.siteId = g_sites[s].id;
    l.type = Sel(C_TYPE);
    l.gameId = Get(g_c[C_GAME]);
    l.title = Get(g_c[C_TITLE]);
    l.description = Get(g_c[C_DESC]);
    l.price = Get(g_c[C_PRICE]);
    l.delivery = Get(g_c[C_DELIVERY]);
    l.mainImage = Get(g_c[C_MAIN]);
    try { l.count = std::clamp(std::stoi(Get(g_c[C_COUNT])), 1, 50); } catch (...) { l.count = 1; }
    try { l.times = std::clamp(std::stoi(Get(g_c[C_TIMES])), 1, 20); } catch (...) { l.times = 1; }
    l.skHours = Get(g_c[C_SKHOURS]);
    l.gbGame = Get(g_c[C_GBGAME]);
    l.gbPrice = Get(g_c[C_GBPRICE]);
    l.gbLinks = Get(g_c[C_GBLINKS]);
    l.gbData = Get(g_c[C_GBDATA]);
    l.gbLogins = Get(g_c[C_GBLOGINS]);
    l.platforms = 0;
    for (int i = 0; i < 4; ++i) if (Checked(C_PLAT0 + i)) l.platforms |= 1 << i;
}

static void Save() {
    ReadForm();
    json root;
    root["listings"] = json::array();
    for (const auto& l : g_list) root["listings"].push_back(ToJson(l));
    root["delaySeconds"] = Get(g_c[C_DELAY]);
    for (int i = 0; i < 4; ++i)
        root["platforms"][PLATFORMS[i]] = {{"id", Get(g_c[C_ENV0 + i])}, {"on", Checked(C_PLAT0 + i)}};
    WriteJson("listings.json", root);
}

static void ShowImages() {
    const Listing& l = g_list[g_cur];
    SendMessageW(g_c[C_IMGLIST], LB_RESETCONTENT, 0, 0);
    g_preview.reset();
    for (const auto& p : l.images) {
        std::string name = p.substr(p.find_last_of("\\/") + 1);
        SendMessageW(g_c[C_IMGLIST], LB_ADDSTRING, 0, (LPARAM)Wide(name).c_str());
        if (!g_preview && !Https_(p)) {
            g_preview.reset(new Gdiplus::Image(Wide(p).c_str()));
            if (g_preview->GetLastStatus() != Gdiplus::Ok) g_preview.reset();
        }
    }
    InvalidateRect(g_wnd, &PREVIEW, TRUE);
}

// Form built from GameBoost's field rules: numbers, dropdowns and tick boxes.
struct GbField {
    std::string key;
    bool number = false, many = false;
    int minValue = 0;
    HWND box = nullptr;
    std::vector<std::pair<std::string, HWND>> ticks;
};
static std::vector<GbField> g_gbFields;
static void SetData(const json& data) {
    std::string crlf;
    for (char c : data.dump(2)) { if (c == '\n') crlf += '\r'; crlf += c; }
    Set(g_c[C_GBDATA], crlf);
}
static std::vector<std::string> Choices(const json& rule) {
    std::vector<std::string> out;
    if (rule.is_object() && rule.contains("values") && rule["values"].is_array())
        for (const auto& v : rule["values"]) out.push_back(v.is_string() ? v.get<std::string>() : v.dump());
    return out;
}
static LRESULT CALLBACK GbAttrProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_COMMAND && LOWORD(wp) == 5000) {
        json out = json::object();
        for (const auto& f : g_gbFields) {
            if (f.many) {
                json list = json::array();
                for (const auto& t : f.ticks)
                    if (SendMessageW(t.second, BM_GETCHECK, 0, 0) == BST_CHECKED) list.push_back(t.first);
                if (!list.empty()) out[f.key] = list;
                continue;
            }
            std::string text = Get(f.box);
            if (text.empty()) continue;
            if (!f.number) { out[f.key] = text; continue; }
            int value = -1;
            if (text.size() < 9 && text.find_first_not_of("0123456789") == std::string::npos) value = std::stoi(text);
            if (value < f.minValue) {
                MessageBoxW(w, Wide("Enter a valid number for " + f.key).c_str(), L"Attributes", MB_ICONWARNING);
                return 0;
            }
            out[f.key] = value;
        }
        SetData(out);
        DestroyWindow(w);
        return 0;
    }
    if (msg == WM_CLOSE) { DestroyWindow(w); return 0; }
    if (msg == WM_DESTROY) { EnableWindow(g_wnd, TRUE); SetForegroundWindow(g_wnd); return 0; }
    return DefWindowProcW(w, msg, wp, lp);
}
static void OpenGbAttributes() {
    json rules = json::parse(g_list[g_cur].gbRules, nullptr, false);
    if (!rules.is_object() || rules.empty()) { Log("Press Load fields first."); return; }
    json data = json::parse(Get(g_c[C_GBDATA]), nullptr, false);
    if (!data.is_object()) data = json::object();

    WNDCLASSW wc = {};
    wc.lpfnWndProc = GbAttrProc;
    wc.hInstance = g_inst;
    wc.lpszClassName = L"GbAttrWindow";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(0, L"GbAttrWindow", L"GameBoost Attributes", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                             CW_USEDEFAULT, CW_USEDEFAULT, 400, 400, g_wnd, nullptr, g_inst, nullptr);
    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    auto mk = [&](const wchar_t* cls, const std::string& text, DWORD style, int x, int y, int wd, int h) {
        HWND c = CreateWindowExW(0, cls, Wide(text).c_str(), WS_CHILD | WS_VISIBLE | style, x, y, wd, h, w,
                                 nullptr, g_inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        return c;
    };
    g_gbFields.clear();
    int x = 12, y = 12, bottom = 12;
    for (const auto& item : rules.items()) {
        std::string key = item.key();
        if (key.size() > 2 && key.compare(key.size() - 2, 2, ".*") == 0) continue;   // choices for a list
        const json& rule = item.value();
        std::string cond = Str(rule, "condition");
        GbField f;
        f.key = key;
        f.many = rules.contains(key + ".*");
        std::vector<std::string> choices = Choices(f.many ? rules[key + ".*"] : rule);
        if (f.many && choices.empty()) f.many = false;
        int height = f.many ? (int)choices.size() * 22 + 8 : 30;
        if (y > 12 && y + height > 540) { x += 410; y = 12; }
        std::string label = Str(rule, "label", key);
        for (char& c : label) if (c == '_') c = ' ';
        mk(L"STATIC", label, 0, x, y + 4, 160, 20);
        if (f.many) {
            for (size_t i = 0; i < choices.size(); ++i) {
                HWND t = mk(L"BUTTON", choices[i], BS_AUTOCHECKBOX, x + 165, y + (int)i * 22, 225, 20);
                if (data.contains(key) && data[key].is_array())
                    for (const auto& v : data[key]) if (v == choices[i]) SendMessageW(t, BM_SETCHECK, BST_CHECKED, 0);
                f.ticks.push_back({choices[i], t});
            }
        } else {
            std::string now;
            if (data.contains(key)) now = data[key].is_string() ? data[key].get<std::string>() : data[key].dump();
            if (!choices.empty()) {
                f.box = mk(L"COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, x + 165, y, 225, 300);
                SendMessageW(f.box, CB_ADDSTRING, 0, (LPARAM)L"");
                for (const auto& c : choices) SendMessageW(f.box, CB_ADDSTRING, 0, (LPARAM)Wide(c).c_str());
                SendMessageW(f.box, CB_SELECTSTRING, (WPARAM)-1, (LPARAM)Wide(now).c_str());
            } else {
                auto ends = [&](const std::string& e) { return key.size() >= e.size() && key.compare(key.size() - e.size(), e.size(), e) == 0; };
                f.number = ends("_count") || ends("_level") || cond.find("integer") != std::string::npos ||
                           cond.find("numeric") != std::string::npos;
                size_t m = cond.find("min:");
                if (f.number && m != std::string::npos) f.minValue = atoi(cond.c_str() + m + 4);
                f.box = mk(L"EDIT", now, WS_BORDER | (f.number ? ES_NUMBER : ES_AUTOHSCROLL), x + 165, y, 225, 24);
            }
        }
        y += height;
        bottom = max(bottom, y);
        g_gbFields.push_back(f);
    }
    HWND save = mk(L"BUTTON", "Save", BS_PUSHBUTTON, 177, bottom + 10, 120, 28);
    SetWindowLongPtrW(save, GWLP_ID, 5000);
    RECT r = {0, 0, x + 400, bottom + 52};
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE);
    SetWindowPos(w, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
    EnableWindow(g_wnd, FALSE);
    ShowWindow(w, SW_SHOW);
}

// GameBoost needs public picture links, so pictures are uploaded to ImgBB.
static std::string UploadImgBB(const std::string& file, const std::string& key) {
    std::ifstream in(std::filesystem::u8path(file), std::ios::binary);
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (data.empty() || data.size() > 32 * 1024 * 1024) { Log("Could not read picture (32 MB limit)."); return ""; }
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string body = "image=";
    auto add = [&](char c) { if (c == '+') body += "%2B"; else if (c == '/') body += "%2F"; else if (c == '=') body += "%3D"; else body += c; };
    for (size_t i = 0; i < data.size(); i += 3) {
        unsigned v = (unsigned char)data[i] << 16;
        if (i + 1 < data.size()) v |= (unsigned char)data[i + 1] << 8;
        if (i + 2 < data.size()) v |= (unsigned char)data[i + 2];
        add(T[v >> 18]); add(T[(v >> 12) & 63]);
        add(i + 1 < data.size() ? T[(v >> 6) & 63] : '=');
        add(i + 2 < data.size() ? T[v & 63] : '=');
    }
    Reply r = Https("api.imgbb.com", "/1/upload?key=" + key, body, L"Content-Type: application/x-www-form-urlencoded\r\n");
    json j = json::parse(r.body, nullptr, false);
    if (r.status == 200 && j.is_object() && j.contains("data")) return Str(j["data"], "url");
    Log("ImgBB upload failed (HTTP " + std::to_string(r.status) + ").");
    return "";
}

static void UploadForGameBoost(size_t from) {
    std::string key = Get(g_c[C_IMGKEY]);
    if (key.empty() || key.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
        Log("Enter your ImgBB key, then add the pictures again.");
        g_list[g_cur].images.resize(from); ShowImages(); return;
    }
    json all = ReadJson("api_config.json");
    all["imgbb"] = {{"clientId", key}};
    WriteJson("api_config.json", all);
    std::string links = Get(g_c[C_GBLINKS]);
    for (size_t i = from; i < g_list[g_cur].images.size(); ++i) {
        std::string url = UploadImgBB(g_list[g_cur].images[i], key);
        if (url.empty()) continue;
        if (!links.empty() && links.back() != '\n') links += "\r\n";
        links += url;
        Log("Uploaded: " + url);
    }
    Set(g_c[C_GBLINKS], links);
}

static void ApplyLayout() {
    int s = Sel(C_SITE);
    std::string site = s < (int)g_sites.size() ? g_sites[s].id : "";
    g_gb = site == "gameboost";
    g_sk = site == "skycoach";
    bool alt = g_gb || g_sk;
    auto show = [](HWND h, bool on) { ShowWindow(h, on ? SW_SHOW : SW_HIDE); };
    for (int id : {C_SECRET, C_TYPE, C_GAME, C_MAIN, C_PRICE, C_COUNT, C_DELIVERY, C_ALL, C_AUTO, C_SITES}) show(g_c[id], !alt);
    for (int id : {C_DELAY, C_TIMES}) show(g_c[id], !g_gb);
    for (int i = 0; i < 4; ++i) { show(g_c[C_PLAT0 + i], !alt); show(g_c[C_ENV0 + i], !alt); }
    for (int id : {C_GBGAME, C_GBPRICE, C_GBLOAD, C_GBDATA}) show(g_c[id], alt);
    show(g_c[C_GBFIND], alt || site == "eldorado");
    for (int id : {C_GBLINKS, C_GBLOGINS, C_IMGKEY}) show(g_c[id], g_gb);
    show(g_c[C_SKHOURS], g_sk);
    SetWindowPos(g_c[C_ATTR], nullptr, 670, alt ? 420 : 290, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    for (auto& entry : g_labels) {
        const std::wstring& name = entry.first;
        HWND h = entry.second;
        if (name.rfind(L"Logins", 0) == 0 || name == L"ImgBB key") show(h, g_gb);
        else if (name == L"Account data") show(h, alt);
        else if (name == L"Hours") show(h, g_sk);
        else if (name == L"Delay (s)" || name == L"Times") show(h, !g_gb);
        else if (name == L"Secret" || name == L"Type" || name == L"Accounts" || name == L"Delivery" ||
                 name.rfind(L"Platforms", 0) == 0) show(h, !alt);
        else if (name == L"Game ID") SetWindowTextW(h, g_gb ? L"Game slug" : g_sk ? L"Product" : L"Game ID");
        else if (name == L"Price $") SetWindowTextW(h, g_gb ? L"Price EUR" : L"Price $");
        else if (name == L"Main image") {
            SetWindowTextW(h, g_gb ? L"Picture links" : L"Main image");
            show(h, !g_sk);
        }
    }
    InvalidateRect(g_wnd, nullptr, TRUE);
}

static void ShowListing(int index) {
    g_cur = std::clamp(index, 0, (int)g_list.size() - 1);
    int first = max(0, g_cur - 7);   // the row shows 8 tabs and scrolls
    for (int i = 0; i < 8; ++i) {
        int n = first + i;
        SetWindowTextW(g_c[C_TAB0 + i], (L"Tab " + std::to_wstring(n + 1)).c_str());
        ShowWindow(g_c[C_TAB0 + i], n < (int)g_list.size() ? SW_SHOW : SW_HIDE);
        Check(C_TAB0 + i, n == g_cur);
    }
    const Listing l = g_list[g_cur];
    int s = 0;
    for (size_t i = 0; i < g_sites.size(); ++i) if (g_sites[i].id == l.siteId) s = (int)i;
    SendMessageW(g_c[C_SITE], CB_SETCURSEL, s, 0);
    SendMessageW(g_c[C_TYPE], CB_SETCURSEL, l.type, 0);
    Set(g_c[C_GAME], l.gameId);
    Set(g_c[C_TITLE], l.title);
    Set(g_c[C_DESC], l.description);
    Set(g_c[C_PRICE], l.price);
    Set(g_c[C_COUNT], std::to_string(l.count));
    Set(g_c[C_DELIVERY], l.delivery);
    Set(g_c[C_TIMES], std::to_string(l.times));
    Set(g_c[C_MAIN], l.mainImage);
    Set(g_c[C_GBGAME], l.gbGame);
    Set(g_c[C_SKHOURS], l.skHours);
    Set(g_c[C_GBPRICE], l.gbPrice);
    Set(g_c[C_GBLINKS], l.gbLinks);
    Set(g_c[C_GBDATA], l.gbData);
    Set(g_c[C_GBLOGINS], l.gbLogins);
    for (int i = 0; i < 4; ++i) Check(C_PLAT0 + i, l.platforms > 0 && (l.platforms & (1 << i)));
    ShowImages();
    ApplyLayout();
}

static void FillSites() {
    g_sites = LoadSites();
    SendMessageW(g_c[C_SITE], CB_RESETCONTENT, 0, 0);
    for (const auto& s : g_sites) SendMessageW(g_c[C_SITE], CB_ADDSTRING, 0, (LPARAM)Wide(s.name).c_str());
    SendMessageW(g_c[C_SITE], CB_SETCURSEL, 0, 0);
}

static void LoadAll() {
    json root = ReadJson("listings.json");
    g_list.clear();
    if (root.is_object() && root.contains("listings") && root["listings"].is_array())
        for (const auto& j : root["listings"]) if (j.is_object()) g_list.push_back(FromJson(j));
    if (g_list.empty()) g_list.push_back(Listing{});
    Set(g_c[C_DELAY], Str(root, "delaySeconds", "10"));
    for (int i = 0; i < 4; ++i) {
        json p = root.is_object() && root.contains("platforms") && root["platforms"].is_object() &&
                 root["platforms"].contains(PLATFORMS[i]) ? root["platforms"][PLATFORMS[i]] : json::object();
        static const char* MW4[] = {"4-9", "1-9", "2-9", "3-9"};
        std::string known = MW4[i];   // Modern Warfare IV
        std::string saved = Str(p, "id");
        Set(g_c[C_ENV0 + i], saved.empty() ? known : saved);
        if (p.contains("on") && p["on"] == true)   // older files kept one set of ticks for all
            for (auto& l : g_list) if (l.platforms < 0 || (l.platforms & 256)) l.platforms = (l.platforms < 0 ? 256 : l.platforms) | (1 << i);
    }
    for (auto& l : g_list) l.platforms = l.platforms < 0 ? 0 : (l.platforms & 15);
}

// ---------------------------------------------------------------- GameBoost (official API)
static Reply GameBoost(const std::string& path, const std::string& body, const wchar_t* verb) {
    std::string token, err;
    bool demo = false;
    Site site{"gameboost", "GameBoost", json::object()};
    if (!Login(site, token, demo, err)) { Reply r; r.body = err + " Enter it at the top and press Save & Test."; return r; }
    return Https("api.gameboost.com", path, body, L"Authorization: Bearer " + Wide(token) + L"\r\n", verb);
}

static void OpenGbAttributes();
static void SetData(const json& data);

static void GameBoostFind() {
    std::string text = Get(g_c[C_GBGAME]);
    Reply r = GameBoost("/v2/games?per_page=200", "", L"GET");
    json j = json::parse(r.body, nullptr, false);
    if (r.status != 200 || !j.is_object() || !j.contains("data") || !j["data"].is_array()) {
        Log("GameBoost HTTP " + std::to_string(r.status) + ": " + r.body); return;
    }
    std::string found;
    for (const auto& g : j["data"]) {
        std::string slug = Str(g, "slug");
        if (text.empty() || slug.find(text) != std::string::npos) found += slug + "  ";
    }
    Log(found.empty() ? "No game matched. Try call." : "Game slugs: " + found);
}

static void GameBoostLoad() {
    std::string game = Get(g_c[C_GBGAME]);
    if (game.empty() || game.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") != std::string::npos) {
        Log("Enter a game slug first (type call, press Find game)."); return;
    }
    Reply r = GameBoost("/v2/account-offers/templates/" + game, "", L"GET");
    json j = json::parse(r.body, nullptr, false);
    if (r.status != 200 || !j.is_object() || !j.contains("template") || !j["template"].is_object()) {
        Log("GameBoost HTTP " + std::to_string(r.status) + ": " + r.body); return;
    }
    g_list[g_cur].gbRules = j["template"].value("account_data", json::object()).dump();
    json old = json::parse(Get(g_c[C_GBDATA]), nullptr, false);
    bool rulesText = false;   // an earlier build left rule text in this box
    if (old.is_object()) for (const auto& v : old) if (v.is_object() && v.contains("condition")) rulesText = true;
    if (!old.is_object() || rulesText) SetData(json::object());
    OpenGbAttributes();
}

static std::vector<std::string> Lines(const std::string& s) {
    std::vector<std::string> out;
    std::string line;
    for (char c : s + "\n") {
        if (c == '\n') { if (!line.empty()) out.push_back(line); line.clear(); }
        else if (c != '\r') line += c;
    }
    return out;
}

static void GameBoostPost(const Listing& l) {
    double price = 0;
    try { price = std::stod(l.gbPrice); } catch (...) {}
    json data = json::parse(l.gbData, nullptr, false);
    auto links = Lines(l.gbLinks), logins = Lines(l.gbLogins);
    if (l.gbGame.empty() || l.title.empty() || l.description.empty() || price < 0.99 || links.empty() ||
        (l.gbManual != "1" && logins.empty()) || !data.is_object()) {
        Log("GameBoost needs game slug, title, description, price (EUR), picture links, Account data, and logins for automatic delivery.");
        return;
    }
    for (const auto& v : data)
        if (v.is_object() && v.contains("condition")) { Log("Press Load fields, then fill in Attributes."); return; }
    for (auto& v : data)   // GameBoost wants real true/false, not text
        if (v == "true" || v == "false") v = (v == "true");
    for (auto& a : logins)   // "Login: a | Password: b" becomes two lines
        for (size_t p; (p = a.find(" | ")) != std::string::npos;) a.replace(p, 3, "\n");
    json offer = {{"game", l.gbGame}, {"title", l.title}, {"description", l.description},
                  {"price", price}, {"image_urls", links}, {"account_data", data}};
    if (!logins.empty()) offer["credentials"] = logins;
    if (l.gbManual == "1") {
        int duration = 0;
        try { duration = std::stoi(l.gbTime); } catch (...) {}
        if (duration < 1) { Log("Enter a delivery time for GameBoost manual delivery."); return; }
        offer["is_manual"] = true;
        offer["delivery_time"] = {{"duration", duration}, {"unit", l.gbUnit.empty() ? "hours" : l.gbUnit}};
    }
    std::string body = offer.dump();
    g_busy = true;
    EnableWindow(g_c[C_POST], FALSE);
    std::thread([body]() {
        try {
            Reply r = GameBoost("/v2/account-offers/create", body, L"POST");
            json j = json::parse(r.body, nullptr, false);
            if (r.status >= 200 && r.status < 300) {   // created as a draft: publish it
                if (j.is_object() && j.contains("data") && j["data"].is_object() &&
                    j["data"].contains("id") && j["data"]["id"].is_number_integer()) {
                    std::string id = std::to_string(j["data"]["id"].get<long long>());
                    Reply p = GameBoost("/v2/account-offers/" + id + "/list", "", L"POST");
                    if (p.status >= 200 && p.status < 300) Log("GameBoost offer " + id + " created and listed.");
                    else Log("Offer " + id + " is still a draft (HTTP " + std::to_string(p.status) + "): " +
                             p.body + " List it in your dashboard; do not post it again.");
                } else Log("GameBoost offer created, but no ID came back. List it in your dashboard.");
            }
            else Log("GameBoost failed (HTTP " + std::to_string(r.status) + "): " + r.body);
        } catch (const std::exception& e) { Log(std::string("Error: ") + e.what()); }
        PostMessageW(g_wnd, WM_APP_DONE, 0, 0);
    }).detach();
}

// ---------------------------------------------------------------- Skycoach (official API)
static const char* SKY = "/api/shop/marketplace";

static Reply Skycoach(const std::string& token, const std::string& path, const std::string& body,
                      const wchar_t* verb, const std::string& type = "application/json") {
    return Https("skycoach.gg", SKY + path, body, L"Authorization: Bearer " + Wide(token) +
                 L"\r\nContent-Type: " + Wide(type) + L"\r\n", verb);
}
static std::string SkyToken() {
    std::string token, err;
    bool demo = false;
    if (!Login({"skycoach", "Skycoach", json::object()}, token, demo, err)) Log(err + " Enter it at the top and press Save & Test.");
    return token;
}

// Walks the account products. Calls visit for each one until it returns false.
template <typename F> static bool SkyProducts(const std::string& token, F visit) {
    for (int offset = 0; offset < 1000; offset += 25) {
        Reply r = Skycoach(token, "/products/list?with_marketplace_type=2&limit=25&offset=" + std::to_string(offset), "", L"GET");
        json j = json::parse(r.body, nullptr, false);
        const char* key = j.is_object() && j.contains("data") ? "data" : "result";
        if (r.status != 200 || !j.is_object() || !j.contains(key) || !j[key].is_array()) {
            Log("Skycoach HTTP " + std::to_string(r.status) + ": " + r.body.substr(0, 500));
            return false;
        }
        for (const auto& product : j[key]) if (!visit(product)) return true;
        if (j[key].size() < 25) break;
    }
    return true;
}

static void SkyFind() {
    std::string token = SkyToken(), text = Get(g_c[C_GBGAME]), found;
    if (token.empty()) return;
    auto lower = [](std::string v) { for (char& c : v) if (c >= 'A' && c <= 'Z') c += 32; return v; };
    text = lower(text);
    if (!SkyProducts(token, [&](const json& p) {
            std::string title = Str(p, "title");
            if (p.contains("id") && (text.empty() || lower(title).find(text) != std::string::npos))
                found += p["id"].dump() + " = " + title + "\r\n";
            return true;
        })) return;
    Log(found.empty() ? "No product matched. Try call." : "Put the number in Product, then press Load fields:\r\n" + found);
}

static void SkyLoad() {
    std::string token = SkyToken(), id = Get(g_c[C_GBGAME]);
    if (token.empty()) return;
    if (id.empty() || id.find_first_not_of("0123456789") != std::string::npos) { Log("Put the product number in Product (press Find game)."); return; }
    json rules = json::object();
    bool found = false;
    if (!SkyProducts(token, [&](const json& p) {
            if (!p.contains("id") || p["id"].dump() != id) return true;
            found = true;
            if (p.contains("product_fields") && p["product_fields"].is_array())
                for (const auto& f : p["product_fields"]) {
                    if (!f.contains("id") || (f.contains("is_hidden") && f["is_hidden"] == true)) continue;
                    json values = json::array();
                    if (f.contains("field_values") && f["field_values"].is_array())
                        for (const auto& v : f["field_values"]) if (v.contains("value")) values.push_back(v["value"]);
                    bool required = f.contains("is_required") && f["is_required"] == true;
                    rules[f["id"].dump()] = {{"label", Str(f, "title") + (required ? " *" : "")}, {"values", values}};
                }
            return false;
        })) return;
    if (!found) { Log("That product number was not found."); return; }
    g_list[g_cur].gbRules = rules.dump();
    SetData(json::object());
    if (rules.empty()) Log("This product has no extra fields.");
    else OpenGbAttributes();
}

// Creates the offer, uploads the pictures from this PC, then sends it for review.
static void SkycoachPost(const Listing& l) {
    std::string token = SkyToken();
    if (token.empty()) return;
    double price = 0;
    int hours = 0, times = l.times, delay = 10;
    try { price = std::stod(l.gbPrice); hours = std::stoi(l.skHours); } catch (...) {}
    try { delay = max(2, std::stoi(Get(g_c[C_DELAY]))); } catch (...) {}
    json data = l.gbData.empty() ? json::object() : json::parse(l.gbData, nullptr, false);
    size_t letters = 0;
    for (unsigned char c : l.description) if ((c & 0xC0) != 0x80 && c != '\r') ++letters;
    if (l.gbGame.empty() || l.gbGame.find_first_not_of("0123456789") != std::string::npos || l.title.empty() ||
        price < 0.1 || hours < 1 || !data.is_object()) {
        Log("Skycoach needs a product number, title, price, delivery hours and valid Account data."); return;
    }
    if (letters == 0 || letters > 650) { Log("Skycoach description must be 1 to 650 characters. Yours: " + std::to_string(letters)); return; }

    std::vector<std::string> pictures;   // file contents, checked before anything is created
    for (const auto& file : l.images) {
        if (Https_(file) || pictures.size() >= 20) continue;
        std::ifstream in(std::filesystem::u8path(file), std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        bool png = bytes.rfind("\x89PNG", 0) == 0, jpg = bytes.rfind("\xFF\xD8\xFF", 0) == 0;
        if ((!png && !jpg) || bytes.size() > 5 * 1024 * 1024) { Log("Skycoach pictures must be JPG or PNG up to 5 MB: " + file); return; }
        pictures.push_back(bytes);
    }
    if (pictures.empty()) { Log("Press Add images first. Skycoach needs at least one picture."); return; }

    json offer = {{"price_per_step", price}, {"amount", 1}, {"min_purchase_amount", 1}, {"data", data},
                  {"marketplace_type", 2}, {"is_auto_activate_status", true}, {"outer_name", l.title},
                  {"internal_name", l.title}, {"description", l.description}, {"credential_system_type_id", 1}};
    std::string body = json{{"offers", json::array({offer})}, {"guarantee_delivery_time", (long long)hours * 3600000}}.dump();
    std::string product = l.gbGame;
    if (token == "admin") { Log("[DEMO] " + body); return; }

    g_busy = true;
    g_stop = false;
    EnableWindow(g_c[C_POST], FALSE);
    EnableWindow(g_c[C_STOP], TRUE);
    std::thread([=]() {
        try {
            for (int n = 0; n < times && !g_stop; ++n) {
                Log("Skycoach: creating offer " + std::to_string(n + 1) + "/" + std::to_string(times) + "...");
                Reply r = Skycoach(token, "/products/" + product + "/offers/manage", body, L"POST");
                json j = json::parse(r.body, nullptr, false);
                std::string id;
                const char* key = j.is_object() && j.contains("data") ? "data" : "result";
                if (r.status == 200 && j.is_object() && j.contains(key) && j[key].is_object()) {
                    const json results = j[key].value("results", json::array());
                    if (!results.empty() && Str(results[0], "status") == "ok" && results[0].contains("id") &&
                        results[0]["id"].is_number_integer()) id = results[0]["id"].dump();
                }
                if (id.empty()) { Log("Skycoach failed (HTTP " + std::to_string(r.status) + "): " + r.body.substr(0, 1500)); break; }

                std::string mark = "----lister" + std::to_string(GetTickCount()), form;
                for (size_t i = 0; i < pictures.size(); ++i) {
                    bool png = pictures[i].rfind("\x89PNG", 0) == 0;
                    form += "--" + mark + "\r\nContent-Disposition: form-data; name=\"files[]\"; filename=\"shot" + std::to_string(i + 1) +
                            (png ? ".png" : ".jpg") + "\"\r\nContent-Type: image/" + (png ? "png" : "jpeg") + "\r\n\r\n" + pictures[i] + "\r\n";
                }
                form += "--" + mark + "--\r\n";
                Log("Uploading " + std::to_string(pictures.size()) + " picture(s)...");
                Reply up = Skycoach(token, "/offers/" + id + "/attach_screenshots", form, L"POST", "multipart/form-data; boundary=" + mark);
                if (up.status != 200) {
                    Log("Offer " + id + " was created, but the pictures failed (HTTP " + std::to_string(up.status) + "): " +
                        up.body.substr(0, 800) + "\r\nAdd them on the site. Do not post it again.");
                    break;
                }
                Reply st = Skycoach(token, "/offers/" + id + "/edit_status", json{{"status", 5}}.dump(), L"POST");
                if (st.status == 200) Log("Offer " + id + " sent for Skycoach review.");
                else Log("Offer " + id + " created with pictures. Check its status on the site (HTTP " +
                         std::to_string(st.status) + "): " + st.body.substr(0, 500));
                for (int w = 0; w < delay * 10 && n + 1 < times && !g_stop; ++w) Sleep(100);
            }
        } catch (const std::exception& e) { Log(std::string("Error: ") + e.what()); }
        PostMessageW(g_wnd, WM_APP_DONE, 0, 0);
    }).detach();
}

// ---------------------------------------------------------------- posting (runs once, then stops)
static void StartPosting() {
    if (g_busy) return;
    Save();
    Listing l = g_list[g_cur];
    Site site = g_sites[Sel(C_SITE)];
    if (site.id == "gameboost") { GameBoostPost(l); return; }
    if (site.id == "skycoach") { SkycoachPost(l); return; }
    // Eldorado takes one platform per offer, so each ticked platform gets its own listing.
    std::vector<std::pair<std::string, std::string>> targets;   // platform name, ID
    if (site.id == "eldorado")
        for (int i = 0; i < 4; ++i) {
            if (!Checked(C_PLAT0 + i)) continue;
            std::string env = Get(g_c[C_ENV0 + i]);
            if (env.empty()) { Log(std::string("Enter the ID for ") + PLATFORMS[i] + " first."); return; }
            targets.push_back({PLATFORMS[i], env});
        }
    if (targets.empty()) {
        if (site.id == "eldorado" && l.type == 0) { Log("Tick at least one platform."); return; }
        targets.push_back({"", ""});
    }

    json test;
    std::string err, names;
    for (const auto& t : targets) {
        if (!BuildPayload(site, l, t.second, test, err)) { Log(err); return; }
        if (!t.first.empty()) names += (names.empty() ? "" : ", ") + t.first;
    }
    size_t total = targets.size() * l.times;
    Log("Posting " + std::to_string(total) + " listing(s)" + (names.empty() ? "" : " on " + names) + ".");
    if (l.times > 5) Log("Note: Eldorado has a limit on duplicate offers (5).");
    int delay = 10;
    try { delay = max(2, std::stoi(Get(g_c[C_DELAY]))); } catch (...) {}

    g_busy = true;
    g_stop = false;
    EnableWindow(g_c[C_POST], FALSE);
    EnableWindow(g_c[C_STOP], TRUE);

    std::thread([=]() {
        std::string token, error;
        bool demo = false;
        try {
            if (!Login(site, token, demo, error)) Log("Login failed: " + error);
            else for (size_t n = 0; n < total && !g_stop; ++n) {
                const auto& t = targets[n % targets.size()];
                json body;
                if (!BuildPayload(site, l, t.second, body, error)) { Log(error); break; }
                Log("Posting " + std::to_string(n + 1) + "/" + std::to_string(total) + " " + t.first + "...");
                if (demo) Log("[DEMO] " + body.dump());
                else {
                    bool eldo = site.id == "eldorado";
                    Reply r = Https(eldo ? "www.eldorado.gg" : Str(site.cfg, "host"),
                                    eldo ? TYPE_PATHS[l.type] : Str(site.cfg, "listPath", "/v1/offers"),
                                    body.dump(), L"Authorization: Bearer " + Wide(token) + L"\r\n");
                    if (r.status < 200 || r.status >= 300) {
                        Log("Failed (HTTP " + std::to_string(r.status) + "): " + r.body +
                            "\r\nStopped. Check your offers on the site before retrying.");
                        break;
                    }
                    Log("Posted " + t.first + ".");
                }
                for (int w = 0; w < delay * 10 && n + 1 < total && !g_stop; ++w) Sleep(100);
            }
        } catch (const std::exception& e) { Log(std::string("Error: ") + e.what()); }
        PostMessageW(g_wnd, WM_APP_DONE, 0, 0);
    }).detach();
}

// ---------------------------------------------------------------- AI mode
// ai_config.json: {"format":"openai","host":"...","path":"...","apiKey":"...","model":"..."}
static const char* AI_RULES =
    "You help fill in a marketplace listing form. Reply with JSON only: "
    "{\"say\":\"short answer\",\"set\":{\"title\":\"\",\"description\":\"\",\"price\":\"\",\"count\":1}}. "
    "Put only the fields you want to change in set. You cannot post; the user presses Post. "
    "Never invent account details the user did not give.";

static void AskAi() {
    std::string question = Get(g_c[C_ASK]);
    if (question.empty() || g_aiBusy) return;
    json cfg = ReadJson("ai_config.json");
    if (Str(cfg, "apiKey").empty()) { Log("AI mode: add your key to ai_config.json first (see README)."); return; }
    ReadForm();
    const Listing& l = g_list[g_cur];
    std::string prompt = "Current form: " + json{{"title", l.title}, {"description", l.description},
        {"price", l.price}, {"count", l.count}}.dump() + "\nRequest: " + question;
    Log("You: " + question);
    Set(g_c[C_ASK], "");
    g_aiBusy = true;
    std::thread([cfg, prompt]() {
        try {
            bool claude = Str(cfg, "format") == "anthropic";
            json body = {{"model", Str(cfg, "model")}, {"max_tokens", 2000}};
            json user = {{"role", "user"}, {"content", prompt}};
            if (claude) { body["system"] = AI_RULES; body["messages"] = json::array({user}); }
            else body["messages"] = json::array({{{"role", "system"}, {"content", AI_RULES}}, user});
            std::wstring key = Wide(Str(cfg, "apiKey"));
            std::wstring headers = claude ? L"x-api-key: " + key + L"\r\nanthropic-version: 2023-06-01\r\n"
                                          : L"Authorization: Bearer " + key + L"\r\n";
            Reply r = Https(Str(cfg, "host"), Str(cfg, "path"), body.dump(), headers);
            if (r.status != 200) Log("AI error (HTTP " + std::to_string(r.status) + "): " + r.body);
            else {
                json j = json::parse(r.body);
                std::string text;
                if (claude) { for (const auto& b : j.at("content")) text += Str(b, "text"); }
                else text = j.at("choices").at(0).at("message").at("content").get<std::string>();
                PostText(WM_APP_AI, text);
            }
        } catch (const std::exception& e) { Log(std::string("AI error: ") + e.what()); }
        g_aiBusy = false;
    }).detach();
}

static void ApplyAi(const std::string& text) {
    size_t a = text.find('{'), b = text.rfind('}');
    json j = a != std::string::npos && b > a ? json::parse(text.substr(a, b - a + 1), nullptr, false) : json();
    if (!j.is_object()) { Log("AI: " + text); return; }
    Log("AI: " + Str(j, "say", "Done."));
    if (!j.contains("set") || !j["set"].is_object()) return;
    ReadForm();
    Listing& l = g_list[g_cur];
    const json& s = j["set"];
    l.title = Str(s, "title", l.title);
    l.description = Str(s, "description", l.description);
    if (s.contains("price")) l.price = s["price"].is_number() ? s["price"].dump() : Str(s, "price", l.price);
    if (s.contains("count") && s["count"].is_number_integer()) l.count = std::clamp(s["count"].get<int>(), 1, 50);
    ShowListing(g_cur);
}

// ---------------------------------------------------------------- window
static HBRUSH g_bg, g_box;
static const COLORREF BG = RGB(15, 17, 23), BOX = RGB(29, 33, 44), TEXT = RGB(236, 238, 245),
                      ACCENT = RGB(108, 92, 231), LINE = RGB(52, 58, 76), DANGER = RGB(127, 40, 52);

static void Rounded(HDC dc, RECT r, COLORREF fill, COLORREF edge, int radius) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, edge);
    HGDIOBJ oldBrush = SelectObject(dc, brush), oldPen = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

// Draws a soft rounded frame around every visible text box and list.
static BOOL CALLBACK Frame(HWND child, LPARAM dc) {
    wchar_t kind[16] = {};
    GetClassNameW(child, kind, 16);
    HWND parent = GetParent(child);
    if (parent != g_wnd || !(GetWindowLongW(child, GWL_STYLE) & WS_VISIBLE) ||
        (_wcsicmp(kind, L"Edit") && _wcsicmp(kind, L"ListBox"))) return TRUE;
    RECT r;
    GetWindowRect(child, &r);
    MapWindowPoints(nullptr, parent, (POINT*)&r, 2);
    InflateRect(&r, 5, 4);
    Rounded((HDC)dc, r, BOX, GetFocus() == child ? ACCENT : LINE, 10);
    return TRUE;
}

static void DarkTitleBar(HWND w) {
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        typedef HRESULT(WINAPI * SetAttribute)(HWND, DWORD, LPCVOID, DWORD);
        auto set = (SetAttribute)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute");
        BOOL dark = TRUE;
        if (set) set(w, 20, &dark, sizeof(dark));
        FreeLibrary(dwm);
    }
}

static void Create(HWND hwnd) {
    HFONT font = CreateFontW(17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                                 hwnd, (HMENU)(INT_PTR)id, g_inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        if (id) g_c[id] = c;
        return c;
    };
    auto label = [&](const wchar_t* t, int x, int y, int w) { g_labels.push_back({t, mk(L"STATIC", t, 0, x, y + 3, w, 20, 0)}); };
    auto edit = [&](int id, int x, int y, int w, int h = 26, DWORD extra = ES_AUTOHSCROLL) {
        mk(L"EDIT", L"", WS_TABSTOP | extra, x, y, w, h, id);
    };
    auto button = [&](int id, const wchar_t* t, int x, int y, int w) {
        mk(L"BUTTON", t, BS_OWNERDRAW | WS_TABSTOP, x, y, w, 30, id);
    };
    auto combo = [&](int id, int x, int y, int w) {
        mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, w, 240, id);
    };
    DWORD multi = ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN;

    label(L"API ID / key", 20, 14, 90);  edit(C_KEY, 115, 14, 200, 26, ES_AUTOHSCROLL | ES_PASSWORD);
    label(L"Secret", 330, 14, 50);       edit(C_SECRET, 385, 14, 200, 26, ES_AUTOHSCROLL | ES_PASSWORD);
    button(C_CONNECT, L"Save && Test", 600, 12, 120);
    button(C_ADDSITE, L"Add Site", 730, 12, 90);
    button(C_RELOAD, L"Reload", 830, 12, 80);

    for (int i = 0; i < 8; ++i) button(C_TAB0 + i, L"Tab", 20 + i * 54, 54, 50);
    button(C_NEW, L"+ New", 460, 54, 90);
    button(C_DEL, L"Delete", 560, 54, 90);
    label(L"Site", 20, 94, 90);          combo(C_SITE, 115, 94, 200);
    label(L"Type", 330, 94, 50);         combo(C_TYPE, 385, 94, 265);
    label(L"Game ID", 20, 130, 90);      edit(C_GAME, 115, 130, 200);
    label(L"Title", 20, 166, 90);        edit(C_TITLE, 115, 166, 535);
    label(L"Description", 20, 202, 90);  edit(C_DESC, 115, 202, 535, 112, multi);
    label(L"Main image", 20, 330, 90);   edit(C_MAIN, 115, 330, 340, 74, multi);
    label(L"Price $", 20, 416, 90);      edit(C_PRICE, 115, 416, 80);
    label(L"Accounts", 210, 416, 70);    edit(C_COUNT, 285, 416, 60, 26, ES_NUMBER);
    label(L"Delivery", 20, 452, 90);     edit(C_DELIVERY, 115, 452, 120);
    label(L"Delay (s)", 250, 452, 70);   edit(C_DELAY, 325, 452, 60, 26, ES_NUMBER);
    mk(L"LISTBOX", L"", WS_VSCROLL | LBS_NOINTEGRALHEIGHT, 470, 446, 180, 42, C_IMGLIST);
    button(C_ADDIMG, L"Add images", 470, 494, 110);
    button(C_CLRIMG, L"Clear", 590, 494, 60);

    label(L"Platforms (tick, then enter each Eldorado ID)", 670, 56, 250);
    for (int i = 0; i < 4; ++i) {
        std::wstring name = Wide(PLATFORMS[i]);
        button(C_PLAT0 + i, name.c_str(), 670, 92 + i * 40, 140);
        edit(C_ENV0 + i, 820, 94 + i * 40, 90);
    }
    button(C_ALL, L"All platforms", 670, 252, 240);
    button(C_ATTR, L"Account attributes...", 670, 290, 240);

    button(C_AUTO, L"Auto-fill", 670, 328, 240);

    button(C_SITES, L"Post on other sites", 670, 366, 240);

    button(C_POST, L"Post listings", 20, 500, 140);
    button(C_STOP, L"Stop", 170, 500, 70);
    button(C_SAVE, L"Save", 250, 500, 70);
    label(L"Times", 330, 503, 45);        edit(C_TIMES, 378, 502, 55, 26, ES_NUMBER);
    EnableWindow(g_c[C_STOP], FALSE);

    edit(C_GBGAME, 115, 130, 200);
    button(C_GBFIND, L"Find game", 325, 128, 100);
    button(C_GBLOAD, L"Load fields", 435, 128, 110);
    edit(C_GBLINKS, 115, 330, 535, 74, multi);
    edit(C_GBPRICE, 115, 416, 80);
    label(L"Hours", 210, 416, 70);       edit(C_SKHOURS, 285, 416, 60, 26, ES_NUMBER);
    label(L"ImgBB key", 20, 452, 90);
    edit(C_IMGKEY, 115, 452, 300, 26, ES_AUTOHSCROLL | ES_PASSWORD);
    Set(g_c[C_IMGKEY], Str(ReadJson("api_config.json").value("imgbb", json::object()), "clientId"));
    label(L"Logins (one account per line)", 670, 56, 240);
    edit(C_GBLOGINS, 670, 82, 240, 100, multi);
    label(L"Account data", 670, 192, 240);
    edit(C_GBDATA, 670, 218, 240, 190, multi);
    label(L"Activity and AI chat", 20, 536, 200);
    edit(C_LOG, 20, 560, 890, 140, multi | ES_READONLY);
    label(L"Ask AI", 20, 710, 90);       edit(C_ASK, 115, 710, 685);
    button(C_SEND, L"Send", 810, 708, 100);
    SendMessageW(g_c[C_LOG], EM_SETLIMITTEXT, 0, 0);

    for (const char* t : {"Account", "Item / Camo", "Boosting", "Top-Up / CoD Points"})
        SendMessageW(g_c[C_TYPE], CB_ADDSTRING, 0, (LPARAM)Wide(t).c_str());
}

static void LoadCredentials() {
    json all = ReadJson("api_config.json");
    std::string id = g_sites[Sel(C_SITE)].id;
    json c = all.is_object() && all.contains(id) ? all[id] : json::object();
    Set(g_c[C_KEY], Str(c, "clientId"));
    Set(g_c[C_SECRET], Str(c, "clientSecret"));
}

// Uploads a picture through the website's image route (not part of the documented Seller API).
static bool UploadPicture(const std::string& file, json& refs) {
    Site site = g_sites[Sel(C_SITE)];
    if (site.id != "eldorado") return false;
    try {
        std::ifstream in(std::filesystem::u8path(file), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        bool png = data.rfind("\x89PNG", 0) == 0, jpg = data.rfind("\xFF\xD8\xFF", 0) == 0;
        if ((!png && !jpg) || data.size() > 10 * 1024 * 1024) { Log("Use a JPG or PNG up to 10 MB."); return false; }
        std::string token, err;
        bool demo = false;
        if (!Login(site, token, demo, err)) { Log("Login failed: " + err); return false; }
        if (demo) { Log("Demo mode: picture not uploaded."); return false; }

        std::string edge = "----ListerBoundary7d93b2a1";
        std::string body = "--" + edge + "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"offer." +
                           (png ? "png" : "jpg") + "\"\r\nContent-Type: image/" + (png ? "png" : "jpeg") +
                           "\r\n\r\n" + data + "\r\n--" + edge + "--\r\n";
        Reply r = Https("www.eldorado.gg", "/api/files/me/Offer", body,
                        L"Authorization: Bearer " + Wide(token) +
                        L"\r\nContent-Type: multipart/form-data; boundary=" + Wide(edge) + L"\r\n");
        if (r.status < 200 || r.status >= 300) { Log("Upload failed: HTTP " + std::to_string(r.status)); return false; }
        json paths = json::parse(r.body).at("localPaths");
        const char* keys[] = {"smallImage", "largeImage", "originalSizeImage"};
        json ref;
        for (int i = 0; i < 3; ++i) {
            std::string p = paths.at(i).get<std::string>();
            if (p.rfind("/offerimages/", 0) == 0) p = p.substr(13);
            ref[keys[i]] = p;
        }
        refs.push_back(ref);
        return true;
    } catch (const std::exception& e) { Log(std::string("Upload error: ") + e.what()); }
    return false;
}

// Lists the games and platform IDs found in your own Eldorado account offers. Read only.
static void EldoradoFind() {
    Site site{"eldorado", "Eldorado.gg", json::object()};
    Log("Reading your Eldorado offers...");
    std::thread([site]() {
        try {
            std::string token, err;
            bool demo = false;
            if (!Login(site, token, demo, err) || demo) { Log("Find game needs your real Eldorado key. " + err); return; }
            std::vector<std::string> lines;
            int pages = 1;
            for (int page = 1; page <= pages && page <= 30; ++page) {
                Reply r = Https("www.eldorado.gg", std::string(TYPE_PATHS[0]) + "?pageIndex=" + std::to_string(page), "",
                                L"Authorization: Bearer " + Wide(token) + L"\r\n", L"GET");
                json j = json::parse(r.body, nullptr, false);
                if (r.status != 200 || !j.is_object() || !j.contains("results") || !j["results"].is_array()) {
                    Log("Find game failed: HTTP " + std::to_string(r.status)); return;
                }
                if (j.contains("totalPages") && j["totalPages"].is_number_integer()) pages = j["totalPages"].get<int>();
                for (const auto& offer : j["results"]) {
                    if (!offer.contains("tradeEnvironmentValues") || !offer["tradeEnvironmentValues"].is_array()) continue;
                    std::string game, device, env;
                    for (const auto& v : offer["tradeEnvironmentValues"]) {
                        if (Str(v, "name") == "Device") device = Str(v, "value");
                        else { game = Str(v, "value"); env = Str(v, "id"); }
                    }
                    std::string line = "Game ID " + Str(offer, "gameId") + " | " + game + " | " + device + " = " + env;
                    if (std::find(lines.begin(), lines.end(), line) == lines.end()) lines.push_back(line);
                }
            }
            std::sort(lines.begin(), lines.end());
            std::string out;
            for (const auto& line : lines) out += line + "\r\n";
            Log(out.empty() ? "No games found in your account offers." : "Games in your offers:\r\n" + out);
        } catch (const std::exception& e) { Log(std::string("Find game error: ") + e.what()); }
    }).detach();
}

static void Copy(const std::string& text) {
    std::wstring w = Wide(text);
    if (!OpenClipboard(g_wnd)) return;
    EmptyClipboard();
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
    if (mem) {
        memcpy(GlobalLock(mem), w.c_str(), (w.size() + 1) * sizeof(wchar_t));
        GlobalUnlock(mem);
        if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
    }
    CloseClipboard();
}

// Sites without auto-posting: opens each one and hands over the listing to paste.
static void OtherSites() {
    ReadForm();
    const Listing l = g_list[g_cur];
    struct Shop { const char* name; const wchar_t* url; const char* tip; };
    const Shop shops[] = {
        {"G2G", L"https://www.g2g.com", ""},
        {"GameBoost", L"https://gameboost.com/sell", "Price is in EUR (min 0.99). Description max 2048."},
        {"PlayerAuctions", L"https://www.playerauctions.com", "Title 8-150 characters. Description at least 100."},
        {"Skycoach", L"https://skycoach.gg", "You need to be an approved seller."},
        {"U7Buy", L"https://www.u7buy.com", ""},
        {"ZeusX", L"https://zeusx.com", ""}};
    std::string platforms;
    for (int i = 0; i < 4; ++i)
        if (Checked(C_PLAT0 + i)) platforms += std::string(platforms.empty() ? "" : ", ") + PLATFORMS[i];
    if (!l.images.empty() && !Https_(l.images[0])) {
        std::wstring arg = L"/select,\"" + Wide(l.images[0]) + L"\"";
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOW);
    }
    for (const auto& shop : shops) {
        std::string head = std::string(shop.name) + "\nPlatforms: " + platforms + "\n" + shop.tip + "\n\n";
        int go = MessageBoxW(g_wnd, Wide(head + "Yes = open it, No = skip it, Cancel = stop.").c_str(),
                             L"Other sites", MB_YESNOCANCEL);
        if (go == IDCANCEL) return;
        if (go != IDYES) continue;
        ShellExecuteW(nullptr, L"open", shop.url, nullptr, nullptr, SW_SHOW);
        const std::pair<const char*, std::string> parts[] = {
            {"Title", l.title}, {"Description", l.description}, {"Price", l.price}};
        for (const auto& part : parts) {
            Copy(part.second);
            std::string msg = head + part.first + " copied. Paste it with Ctrl+V, then press OK.";
            if (MessageBoxW(g_wnd, Wide(msg).c_str(), L"Other sites", MB_OKCANCEL) != IDOK) return;
        }
    }
    Log("Other sites done. When the account sells, remove the other listings.");
}

static const json* FindKey(const json& j, const char* key) {
    if (!j.is_object() && !j.is_array()) return nullptr;
    if (j.is_object() && j.contains(key)) return &j[key];
    for (const auto& child : j)
        if (const json* found = FindKey(child, key)) return found;
    return nullptr;
}

// Reads your existing offers to fill the image and platform ID boxes. Posts nothing.
static void AutoFill() {
    Site site = g_sites[Sel(C_SITE)];
    std::string token, err;
    bool demo = false;
    try {
        if (site.id != "eldorado" || !Login(site, token, demo, err) || demo) {
            Log("Auto-fill needs Eldorado and your real key. " + err); return;
        }
        Reply r = Https("www.eldorado.gg", TYPE_PATHS[Sel(C_TYPE)], "",
                        L"Authorization: Bearer " + Wide(token) + L"\r\n", L"GET");
        if (r.status != 200) { Log("Auto-fill failed: HTTP " + std::to_string(r.status)); return; }
        json j = json::parse(r.body);
        json offers = j.is_array() ? j : json::array();
        if (j.is_object())
            for (const auto& v : j) if (v.is_array()) { offers = v; break; }

        int found = 0;
        for (const auto& offer : offers) {
            const json* image = FindKey(offer, "mainOfferImage");
            if (image && image->is_object() && Get(g_c[C_MAIN]).empty()) { Set(g_c[C_MAIN], image->dump()); ++found; }
            const json* env = FindKey(offer, "tradeEnvironmentId");
            if (!env || !env->is_string()) continue;
            std::string text = offer.dump();
            int matches = 0, which = 0;
            for (int i = 0; i < 4; ++i)
                if (text.find(PLATFORMS[i]) != std::string::npos) { ++matches; which = i; }
            if (matches == 1) { Set(g_c[C_ENV0 + which], env->get<std::string>()); ++found; }
        }
        Save();
        Log(found ? "Auto-fill done. Check the boxes before posting."
                  : "Read your offers, but found nothing to fill in.");
    } catch (const std::exception& e) { Log(std::string("Auto-fill error: ") + e.what()); }
}

static void Command(HWND hwnd, int id, int code) {
    if (code == EN_SETFOCUS || code == EN_KILLFOCUS) InvalidateRect(hwnd, nullptr, FALSE);
    if (id >= C_TAB0 && id < C_TAB0 + 8) {
        int next = max(0, g_cur - 7) + (id - C_TAB0);
        ReadForm(); ShowListing(next); LoadCredentials();
    } else if (id == C_SITE && code == CBN_SELCHANGE) {
        ReadForm(); ApplyLayout(); LoadCredentials();
    } else if (code != BN_CLICKED) {
        return;
    } else if (id == C_NEW) {
        ReadForm(); g_list.push_back(Listing{}); ShowListing((int)g_list.size() - 1);
    } else if (id == C_DEL && g_list.size() > 1) {
        g_list.erase(g_list.begin() + g_cur); ShowListing(g_cur);
    } else if (id >= C_PLAT0 && id <= C_PLAT3) {
        Check(id, !Checked(id));
    } else if (id == C_ALL) {
        for (int i = 0; i < 4; ++i) Check(C_PLAT0 + i, true);
    } else if (id == C_ADDIMG) {
        std::vector<wchar_t> buf(32768, 0);
        OPENFILENAMEW ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hwnd;
        ofn.lpstrFilter = L"Images\0*.png;*.jpg;*.jpeg;*.bmp\0";
        ofn.lpstrFile = buf.data();
        ofn.nMaxFile = (DWORD)buf.size();
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&ofn)) return;
        size_t before = g_list[g_cur].images.size();
        std::wstring first = buf.data();
        const wchar_t* p = buf.data() + first.size() + 1;
        if (!*p) g_list[g_cur].images.push_back(Utf8(first));
        for (; *p; p += wcslen(p) + 1) g_list[g_cur].images.push_back(Utf8(first + L"\\" + p));
        ShowImages();
        json refs = json::array();
        bool ok = g_list[g_cur].images.size() > before;
        if (ok && g_sites[Sel(C_SITE)].id == "eldorado") {
            for (const auto& f : g_list[g_cur].images)
                if (!(ok = UploadPicture(f, refs))) break;
            if (ok) { Set(g_c[C_MAIN], refs.dump()); Log(std::to_string(refs.size()) + " picture(s) uploaded."); }
        }
        if (g_gb) UploadForGameBoost(before);
        Save();
    } else if (id == C_CLRIMG) {
        g_list[g_cur].images.clear(); Set(g_c[g_gb ? C_GBLINKS : C_MAIN], ""); ShowImages();
    } else if (id == C_GBFIND) {
        if (g_sk) SkyFind(); else if (g_gb) GameBoostFind(); else EldoradoFind();
    } else if (id == C_GBLOAD) {
        if (g_sk) SkyLoad(); else GameBoostLoad();
    } else if (id == C_SITES) {
        OtherSites();
    } else if (id == C_SAVE) {
        Save(); Log("Saved.");
    } else if (id == C_POST) {
        StartPosting();
    } else if (id == C_STOP) {
        g_stop = true;
    } else if (id == C_ATTR) {
        if (g_gb || g_sk) OpenGbAttributes(); else OpenAttributeEditor(hwnd, g_inst, Get(g_c[C_GAME]));
    } else if (id == C_AUTO) {
        AutoFill();
    } else if (id == C_ADDSITE) {
        OpenSiteEditor(hwnd, g_inst, C_RELOAD);
    } else if (id == C_RELOAD) {
        ReadForm(); FillSites(); ShowListing(g_cur); LoadCredentials();
    } else if (id == C_CONNECT) {
        Site site = g_sites[Sel(C_SITE)];
        json all = ReadJson("api_config.json");
        if (!all.is_object()) all = json::object();
        all[site.id] = {{"clientId", Get(g_c[C_KEY])}, {"clientSecret", Get(g_c[C_SECRET])}};
        WriteJson("api_config.json", all);
        if (site.id == "gameboost" || site.id == "skycoach") { Log(site.name + " token saved. Press Find game to check it."); return; }
        Log("Testing login...");
        std::thread([site]() {
            std::string token, err;
            bool demo = false;
            try {
                Log(Login(site, token, demo, err) ? site.name + (demo ? " demo mode." : " connected.")
                                                  : "Login failed: " + err);
            } catch (const std::exception& e) { Log(e.what()); }
        }).detach();
    } else if (id == C_SEND) {
        AskAi();
    }
}

static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_wnd = hwnd;
        Create(hwnd);
        FillSites();
        LoadAll();
        ShowListing(0);
        LoadCredentials();
        Log("Ready. Use admin / admin to test without posting.");
        return 0;
    case WM_COMMAND:
        Command(hwnd, LOWORD(wp), HIWORD(wp));
        return 0;
    case WM_DRAWITEM: {
        auto* d = (DRAWITEMSTRUCT*)lp;
        bool platform = d->CtlID >= C_PLAT0 && d->CtlID <= C_PLAT3;
        bool tab = d->CtlID >= C_TAB0 && d->CtlID < C_TAB0 + 8;
        bool on = platform || tab ? Checked(d->CtlID) : (d->CtlID == C_POST || d->CtlID == C_SEND);
        COLORREF color = on ? ACCENT : d->CtlID == C_STOP && !(d->itemState & ODS_DISABLED) ? DANGER : BOX;
        if (d->itemState & ODS_SELECTED) color = RGB(78, 64, 190);
        FillRect(d->hDC, &d->rcItem, g_bg);
        Rounded(d->hDC, d->rcItem, color, on ? color : LINE, 12);
        wchar_t text[80];
        GetWindowTextW(d->hwndItem, text, 80);
        std::wstring shown = (platform && on ? L"\x2713 " : L"") + std::wstring(text);
        SetBkMode(d->hDC, TRANSPARENT);
        SetTextColor(d->hDC, d->itemState & ODS_DISABLED ? RGB(110, 112, 125) : TEXT);
        DrawTextW(d->hDC, shown.c_str(), -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        return TRUE;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC: {
        bool isLabel = msg == WM_CTLCOLORSTATIC && (HWND)lp != g_c[C_LOG];
        SetTextColor((HDC)wp, TEXT);
        SetBkColor((HDC)wp, isLabel ? BG : BOX);
        return (LRESULT)(isLabel ? g_bg : g_box);
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        EnumChildWindows(hwnd, Frame, (LPARAM)dc);
        if (!g_gb) FillRect(dc, &PREVIEW, g_box);
        if (g_preview && !g_gb) {
            Gdiplus::Graphics g(dc);
            g.DrawImage(g_preview.get(), (INT)PREVIEW.left, (INT)PREVIEW.top,
                        (INT)(PREVIEW.right - PREVIEW.left), (INT)(PREVIEW.bottom - PREVIEW.top));
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_APP_LOG: {
        std::unique_ptr<std::string> s((std::string*)lp);
        if (GetWindowTextLengthW(g_c[C_LOG]) > 30000) SetWindowTextW(g_c[C_LOG], L"");
        int end = GetWindowTextLengthW(g_c[C_LOG]);
        SendMessageW(g_c[C_LOG], EM_SETSEL, end, end);
        SendMessageW(g_c[C_LOG], EM_REPLACESEL, FALSE, (LPARAM)Wide(*s + "\r\n").c_str());
        return 0;
    }
    case WM_APP_AI: {
        std::unique_ptr<std::string> s((std::string*)lp);
        ApplyAi(*s);
        return 0;
    }
    case WM_APP_DONE:
        g_busy = false;
        EnableWindow(g_c[C_POST], TRUE);
        EnableWindow(g_c[C_STOP], FALSE);
        return 0;
    case WM_CLOSE:
        g_stop = true;
        Save();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_preview.reset();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    g_inst = inst;
    FindDataFolder();
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    Gdiplus::GdiplusStartup(&token, &input, nullptr);
    g_bg = CreateSolidBrush(BG);
    g_box = CreateSolidBrush(BOX);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = Proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"ListerWindow";
    wc.hbrBackground = g_bg;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = {0, 0, 930, 750};
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowExW(0, L"ListerWindow", L"Marketplace Lister", style, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    DarkTitleBar(w);
    ShowWindow(w, show);
    MSG m = {};
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && m.hwnd == g_c[C_ASK]) { AskAi(); continue; }
        if (GetActiveWindow() == w && IsDialogMessageW(w, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    Gdiplus::GdiplusShutdown(token);
    return 0;
}