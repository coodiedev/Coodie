#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <commdlg.h>
#include <objidl.h>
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
#include "attr_editor.hpp"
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
    json arr = ReadJson("custom_sites.json");
    if (arr.is_array())
        for (const auto& e : arr)
            if (!Str(e, "id").empty() && !Str(e, "host").empty())
                sites.push_back({Str(e, "id"), Str(e, "name", Str(e, "id")), e});
    return sites;
}

static bool Login(const Site& site, std::string& token, bool& demo, std::string& err) {
    json creds = ReadJson("api_config.json");
    json mine = creds.is_object() && creds.contains(site.id) ? creds[site.id] : json::object();
    std::string id = Str(mine, "clientId"), secret = Str(mine, "clientSecret");
    demo = id == "admin" && secret == "admin";
    if (demo) { token = "DEMO"; return true; }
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
    int type = 0, count = 1;
    std::vector<std::string> images;
};

static json ToJson(const Listing& l) {
    return {{"siteId", l.siteId}, {"gameId", l.gameId}, {"title", l.title}, {"description", l.description},
            {"price", l.price}, {"deliveryTime", l.delivery}, {"mainImage", l.mainImage},
            {"offerTypeIndex", l.type}, {"count", l.count}, {"images", l.images}};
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
    if (j.contains("offerTypeIndex") && j["offerTypeIndex"].is_number_integer()) l.type = std::clamp(j["offerTypeIndex"].get<int>(), 0, 3);
    if (j.contains("count") && j["count"].is_number_integer()) l.count = std::clamp(j["count"].get<int>(), 1, 50);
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
        {"pricing", {{"quantity", 1}, {"minQuantity", 1}, {"volumeDiscounts", json::array()},
                     {"pricePerUnit", {{"amount", price}, {"currency", "USD"}}}}}};
    if (l.type == 0) details["hasOriginalEmail"] = true;

    // Older setup file still works as the default for every listing.
    json file = ReadJson("eldorado_images.json");
    if (file.is_object() && file.contains("mainOfferImage")) details.update(file);
    // The Main image box on the listing wins over the file.
    if (!l.mainImage.empty()) {
        json ref = l.mainImage[0] == '{' ? json::parse(l.mainImage, nullptr, false) : ImageRef(l.mainImage);
        if (ref.is_discarded()) { err = "Main image box: that JSON is not valid."; return false; }
        if (ref.contains("mainOfferImage")) ref = ref["mainOfferImage"];
        details["mainOfferImage"] = ref;
        details["offerImages"] = json::array({ref});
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
    if (!tradeEnv.empty()) game["tradeEnvironmentId"] = tradeEnv;
    out = {{"details", details}, {"augmentedGame", game}};
    return true;
}

// ---------------------------------------------------------------- UI state
#define WM_APP_LOG  (WM_APP + 1)
#define WM_APP_DONE (WM_APP + 2)
#define WM_APP_AI   (WM_APP + 3)

enum {
    C_PICK = 100, C_NEW, C_DEL, C_SITE, C_TYPE, C_GAME, C_TITLE, C_DESC, C_PRICE, C_COUNT, C_DELIVERY,
    C_MAIN, C_ADDIMG, C_CLRIMG, C_IMGLIST, C_PLAT0, C_PLAT1, C_PLAT2, C_ALL, C_ENV0, C_ENV1, C_ENV2,
    C_DELAY, C_SAVE, C_POST, C_STOP, C_ATTR, C_ADDSITE, C_RELOAD, C_KEY, C_SECRET, C_CONNECT,
    C_LOG, C_ASK, C_SEND, C_AUTO, C_COUNTN
};
static const char* PLATFORMS[] = {"Battle.net", "PlayStation", "Xbox"};
static const RECT PREVIEW = {470, 330, 650, 440};

static HINSTANCE g_inst;
static HWND g_wnd, g_c[C_COUNTN];
static std::vector<Site> g_sites;
static std::vector<Listing> g_list;
static int g_cur = 0;
static std::atomic<bool> g_stop{false}, g_busy{false}, g_aiBusy{false};
static std::unique_ptr<Gdiplus::Image> g_preview;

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
}

static void Save() {
    ReadForm();
    json root;
    root["listings"] = json::array();
    for (const auto& l : g_list) root["listings"].push_back(ToJson(l));
    root["delaySeconds"] = Get(g_c[C_DELAY]);
    for (int i = 0; i < 3; ++i)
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

static void ShowListing(int index) {
    g_cur = std::clamp(index, 0, (int)g_list.size() - 1);
    SendMessageW(g_c[C_PICK], CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < g_list.size(); ++i) {
        std::string label = std::to_string(i + 1) + ". " + (g_list[i].title.empty() ? "(new listing)" : g_list[i].title);
        SendMessageW(g_c[C_PICK], CB_ADDSTRING, 0, (LPARAM)Wide(label).c_str());
    }
    SendMessageW(g_c[C_PICK], CB_SETCURSEL, g_cur, 0);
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
    Set(g_c[C_MAIN], l.mainImage);
    ShowImages();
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
    for (int i = 0; i < 3; ++i) {
        json p = root.is_object() && root.contains("platforms") && root["platforms"].is_object() &&
                 root["platforms"].contains(PLATFORMS[i]) ? root["platforms"][PLATFORMS[i]] : json::object();
        Set(g_c[C_ENV0 + i], Str(p, "id"));
        Check(C_PLAT0 + i, p.contains("on") && p["on"] == true);
    }
}

// ---------------------------------------------------------------- posting (runs once, then stops)
static void StartPosting() {
    if (g_busy) return;
    Save();
    Listing l = g_list[g_cur];
    Site site = g_sites[Sel(C_SITE)];
    std::vector<std::pair<std::string, std::string>> targets;   // platform name, id
    if (site.id == "eldorado")
        for (int i = 0; i < 3; ++i) {
            if (!Checked(C_PLAT0 + i)) continue;
            std::string env = Get(g_c[C_ENV0 + i]);
            if (env.empty()) { Log(std::string("Enter the platform ID for ") + PLATFORMS[i] + " first (see README)."); return; }
            targets.push_back({PLATFORMS[i], env});
        }
    if (targets.empty()) targets.push_back({"default platform", ""});

    json test;
    std::string err;
    if (!BuildPayload(site, l, targets[0].second, test, err)) { Log(err); return; }
    int total = l.count * (int)targets.size();
    std::wstring ask = L"Post " + std::to_wstring(total) + L" live listing(s) to " + Wide(site.name) +
                       L"?\nOnly list as many as you really have in stock.";
    if (MessageBoxW(g_wnd, ask.c_str(), L"Confirm", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    int delay = 10;
    try { delay = max(2, std::stoi(Get(g_c[C_DELAY]))); } catch (...) {}
    g_busy = true;
    g_stop = false;
    EnableWindow(g_c[C_POST], FALSE);
    EnableWindow(g_c[C_STOP], TRUE);

    std::thread([=]() {
        std::string token, error;
        bool demo = false;
        int done = 0;
        try {
            if (!Login(site, token, demo, error)) Log("Login failed: " + error);
            else for (int n = 0; n < total && !g_stop; ++n) {
                const auto& t = targets[n % targets.size()];
                json body;
                if (!BuildPayload(site, l, t.second, body, error)) { Log(error); break; }
                Log("Posting " + std::to_string(n + 1) + "/" + std::to_string(total) + " on " + t.first + "...");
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
                }
                ++done;
                for (int w = 0; w < delay * 10 && n + 1 < total && !g_stop; ++w) Sleep(100);
            }
        } catch (const std::exception& e) { Log(std::string("Error: ") + e.what()); }
        Log("Finished: " + std::to_string(done) + " of " + std::to_string(total) + " posted.");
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
static const COLORREF BG = RGB(22, 24, 31), BOX = RGB(36, 39, 50), TEXT = RGB(232, 234, 240),
                      ACCENT = RGB(99, 102, 241);

static void Create(HWND hwnd) {
    HFONT font = CreateFontW(17, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                                 hwnd, (HMENU)(INT_PTR)id, g_inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        if (id) g_c[id] = c;
        return c;
    };
    auto label = [&](const wchar_t* t, int x, int y, int w) { mk(L"STATIC", t, 0, x, y + 3, w, 20, 0); };
    auto edit = [&](int id, int x, int y, int w, int h = 26, DWORD extra = ES_AUTOHSCROLL) {
        mk(L"EDIT", L"", WS_BORDER | WS_TABSTOP | extra, x, y, w, h, id);
    };
    auto button = [&](int id, const wchar_t* t, int x, int y, int w) {
        mk(L"BUTTON", t, BS_OWNERDRAW | WS_TABSTOP, x, y, w, 30, id);
    };
    auto combo = [&](int id, int x, int y, int w) {
        mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, w, 240, id);
    };
    DWORD multi = ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN;

    label(L"API ID / key", 20, 14, 90);  edit(C_KEY, 115, 14, 200);
    label(L"Secret", 330, 14, 50);       edit(C_SECRET, 385, 14, 200, 26, ES_AUTOHSCROLL | ES_PASSWORD);
    button(C_CONNECT, L"Save && Test", 600, 12, 120);
    button(C_ADDSITE, L"Add Site", 730, 12, 90);
    button(C_RELOAD, L"Reload", 830, 12, 80);

    label(L"Listing", 20, 56, 90);       combo(C_PICK, 115, 56, 335);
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
    mk(L"LISTBOX", L"", WS_BORDER | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, 470, 446, 180, 42, C_IMGLIST);
    button(C_ADDIMG, L"Add images", 470, 494, 110);
    button(C_CLRIMG, L"Clear", 590, 494, 60);

    label(L"Platforms (tick, then enter each Eldorado ID)", 670, 56, 250);
    for (int i = 0; i < 3; ++i) {
        std::wstring name = Wide(PLATFORMS[i]);
        button(C_PLAT0 + i, name.c_str(), 670, 92 + i * 40, 140);
        edit(C_ENV0 + i, 820, 94 + i * 40, 90);
    }
    button(C_ALL, L"All platforms", 670, 214, 240);
    button(C_ATTR, L"Account attributes...", 670, 260, 240);

    button(C_AUTO, L"Auto-fill", 670, 306, 240);

    button(C_POST, L"Post listings", 20, 500, 170);
    button(C_STOP, L"Stop", 200, 500, 90);
    button(C_SAVE, L"Save", 300, 500, 90);
    EnableWindow(g_c[C_STOP], FALSE);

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
static void UploadPicture(const std::string& file) {
    Site site = g_sites[Sel(C_SITE)];
    if (site.id != "eldorado") return;
    try {
        std::ifstream in(std::filesystem::u8path(file), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        bool png = data.rfind("\x89PNG", 0) == 0, jpg = data.rfind("\xFF\xD8\xFF", 0) == 0;
        if ((!png && !jpg) || data.size() > 10 * 1024 * 1024) { Log("Use a JPG or PNG up to 10 MB."); return; }
        std::string token, err;
        bool demo = false;
        if (!Login(site, token, demo, err)) { Log("Login failed: " + err); return; }
        if (demo) { Log("Demo mode: picture not uploaded."); return; }

        std::string edge = "----ListerBoundary7d93b2a1";
        std::string body = "--" + edge + "\r\nContent-Disposition: form-data; name=\"image\"; filename=\"offer." +
                           (png ? "png" : "jpg") + "\"\r\nContent-Type: image/" + (png ? "png" : "jpeg") +
                           "\r\n\r\n" + data + "\r\n--" + edge + "--\r\n";
        Reply r = Https("www.eldorado.gg", "/api/files/me/Offer", body,
                        L"Authorization: Bearer " + Wide(token) +
                        L"\r\nContent-Type: multipart/form-data; boundary=" + Wide(edge) + L"\r\n");
        if (r.status < 200 || r.status >= 300) { Log("Upload failed: HTTP " + std::to_string(r.status)); return; }
        json paths = json::parse(r.body).at("localPaths");
        const char* keys[] = {"smallImage", "largeImage", "originalSizeImage"};
        json ref;
        for (int i = 0; i < 3; ++i) {
            std::string p = paths.at(i).get<std::string>();
            if (p.rfind("/offerimages/", 0) == 0) p = p.substr(13);
            ref[keys[i]] = p;
        }
        Set(g_c[C_MAIN], ref.dump());
        Save();
        Log("Picture uploaded. You can post now.");
    } catch (const std::exception& e) { Log(std::string("Upload error: ") + e.what()); }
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
            for (int i = 0; i < 3; ++i)
                if (text.find(PLATFORMS[i]) != std::string::npos) { ++matches; which = i; }
            if (matches == 1) { Set(g_c[C_ENV0 + which], env->get<std::string>()); ++found; }
        }
        Save();
        Log(found ? "Auto-fill done. Check the boxes before posting."
                  : "Read your offers, but found nothing to fill in.");
    } catch (const std::exception& e) { Log(std::string("Auto-fill error: ") + e.what()); }
}

static void Command(HWND hwnd, int id, int code) {
    if (id == C_PICK && code == CBN_SELCHANGE) {
        int next = Sel(C_PICK);
        ReadForm(); ShowListing(next); LoadCredentials();
    } else if (id == C_SITE && code == CBN_SELCHANGE) {
        LoadCredentials();
    } else if (code != BN_CLICKED) {
        return;
    } else if (id == C_NEW) {
        ReadForm(); g_list.push_back(Listing{}); ShowListing((int)g_list.size() - 1);
    } else if (id == C_DEL && g_list.size() > 1) {
        g_list.erase(g_list.begin() + g_cur); ShowListing(g_cur);
    } else if (id >= C_PLAT0 && id <= C_PLAT2) {
        Check(id, !Checked(id));
    } else if (id == C_ALL) {
        for (int i = 0; i < 3; ++i) Check(C_PLAT0 + i, true);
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
        if (g_list[g_cur].images.size() > before) UploadPicture(g_list[g_cur].images[before]);
    } else if (id == C_CLRIMG) {
        g_list[g_cur].images.clear(); ShowImages();
    } else if (id == C_SAVE) {
        Save(); Log("Saved.");
    } else if (id == C_POST) {
        StartPosting();
    } else if (id == C_STOP) {
        g_stop = true;
    } else if (id == C_ATTR) {
        OpenAttributeEditor(hwnd, g_inst, Get(g_c[C_GAME]));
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
        bool platform = d->CtlID >= C_PLAT0 && d->CtlID <= C_PLAT2;
        bool on = platform ? Checked(d->CtlID) : (d->CtlID == C_POST || d->CtlID == C_SEND);
        COLORREF color = on ? ACCENT : BOX;
        if (d->itemState & ODS_SELECTED) color = RGB(67, 70, 180);
        HBRUSH b = CreateSolidBrush(color);
        FillRect(d->hDC, &d->rcItem, b);
        DeleteObject(b);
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
        FillRect(dc, &PREVIEW, g_box);
        if (g_preview) {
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
