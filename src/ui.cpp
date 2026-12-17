// Kerosene - menu engine: theme, drawing, navigation, input, text entry.
//
// Input comes from ViceHook's keyboard handler, not GetAsyncKeyState: while a plugin blocks the game's
// input, ViceHook's GetAsyncKeyState hook answers "nothing pressed" to every caller except ViceHook
// itself (vicehook/src/input.cpp), plugins included. The handler is fed from the real key state, only
// while the game window has focus, once per game frame.
//
// Translations (0.10.0): menu text translated where items are made and drawn, wide-character widths and cuts,
// non-Latin titles in the normal font, by xuanwoa (github.com/xuanwoa, pull request #15).
#include "kerosene.h"
#include <cstring>
#include <iterator>
#include <sstream>

#include <deque>
#include <mutex>
#include <fstream>
#include <map>
#include <set>
#include <unordered_set>

namespace ui {

Settings settings;

// ---------------------------------------------------------------------------------------------
//  Theme
// ---------------------------------------------------------------------------------------------
namespace {
constexpr uint32_t WithA(uint32_t c, uint32_t a) { return (c & 0xFFFFFF00u) | (a & 0xFFu); }

uint32_t LerpColor(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int sh = 0; sh <= 24; sh += 8) {
        float ca = float((a >> sh) & 0xFF), cb = float((b >> sh) & 0xFF);
        out |= uint32_t(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

struct Accent { const char* name; uint32_t primary, secondary; };
// VICE: every built-in theme is AMOLED black (true #000 panels, hairline borders); the accent is only ever a glow,
// a thin line or the selected row's tint. The second colour is what the accent fades into on the banner glow.
const Accent kAccents[] = {
    {"Neon Pink", 0xFF2D7AFF, 0xFF2D7AFF},
    {"Red", 0xE5132BFF, 0xE5132BFF},
    {"Cyan", 0x19D3F0FF, 0x19D3F0FF},
    {"Violet", 0x8B45FFFF, 0x8B45FFFF},
    {"Flame", 0xFF5A1AFF, 0xFF5A1AFF},
    {"Aqua", 0x13C9B4FF, 0x13C9B4FF},
    {"Christmas (Limited)", 0xFF3B4EFF, 0x34D67AFF},  // holiday edition: red-green banner, snow, candy-cane tab
};

// Everything a theme file (Kerosene\themes\*.ini) can set. X(variable, default, key in the theme file).
// The built-in themes use these defaults; a custom theme starts from them and overrides what it lists.
#define KEROSENE_THEME_COLORS(X) \
    X(BannerTop, 0x000000FF, "banner_top") X(BannerBottom, 0x000000FF, "banner_bottom") \
    X(TitleBar, 0x000000FF, "title_bar") X(CrumbBar, 0x16161AFF, "breadcrumb") X(Panel, 0x000000FF, "panel") \
    X(RowStripe, 0x00000000, "row_stripe") X(DescBg, 0x000000FF, "description") X(FooterBg, 0x000000FF, "footer") \
    X(Track, 0x141417FF, "scrollbar") X(Text, 0xD9D8DEFF, "text") X(TextSel, 0xFFFFFFFF, "text_selected") \
    X(TextDim, 0xA9A8B0FF, "text_dim") X(TextMuted, 0x6C6B73FF, "text_muted") X(Shadow, 0x000000B0, "text_shadow") \
    X(On, 0x00000000, "toggle_on") X(Off, 0x4F4E56FF, "toggle_off") X(TrackOff, 0x1D1D22FF, "toggle_track") \
    X(Exp, 0x00000000, "badge_exp") X(NA, 0x77767EFF, "badge_na") X(Border, 0x1C1C20FF, "border_color") X(New, 0x00000000, "badge_new") \
    X(Sel, 0x00000000, "selection_color") X(Glow, 0x00000000, "glow_color")
#define KEROSENE_THEME_SIZES(X) \
    X(BannerH, 97.2f / 1080.f, "banner_height") X(TitleH, 49.6f / 1080.f, "title_height") X(CrumbH, 0.024f, "breadcrumb_height") \
    X(RowH, 36.f / 1080.f, "row_height") X(PadX, 0.012f, "padding") X(FooterRowH, 43.f / 1080.f, "footer_row_height") \
    X(TextTitle, 0.022f, "text_title") X(TextRow, 18.f / 1080.f, "text_row") X(TextDesc, 16.2f / 1080.f, "text_description") \
    X(TextSmall, 0.0150f, "text_small") X(TextFooter, 15.84f / 1080.f, "text_footer") X(BorderPx, 1.f, "border_width") \
    X(GlowPx, 14.f, "glow_size")
namespace th {
#define X(v, d, k) uint32_t v = d;
KEROSENE_THEME_COLORS(X)
#undef X
#define X(v, d, k) float v = d;
KEROSENE_THEME_SIZES(X)
#undef X
int MaxVisible = 14;
constexpr float ListBoxW = 0.104f;
constexpr float TitleAspect = 1024.0f / 128.0f;   // Kerosene\titles\*.png canvas
// Segoe UI (ViceHook's overlay font): baseline 1.079 em below the box top, cap height 0.70 em.
constexpr float CapCentre = 0.74f;
constexpr float CharW = 0.50f;  // average advance of Segoe UI Semibold, em
}  // namespace th
}  // namespace

const char* const kAccentNames[] = {"Neon Pink", "Red", "Cyan", "Violet", "Flame", "Aqua", "Christmas (Limited)"};
const int kAccentCount = 7;
const int kChristmasAccent = 6;

// ---- custom themes: Kerosene\themes\*.ini (see themes\README.txt) ----
namespace {
struct CustomTheme { std::string file, name; };  // file: "x.ini" in themes\, or "<addon id>/x.ini" in the addon's own themes folder
std::vector<CustomTheme> g_custom;
int g_applied = -1;                 // settings.accent the th:: values were last built for
std::string g_appliedFile;
FILETIME g_appliedTime{};
double g_nextWatch = 0;
uint32_t g_acc = 0, g_acc2 = 0;
struct ThemeLook {
    bool snow = false, candy = false, stripes = true, bannerLines = true, site = true, version = true,
         pageTitles = true, selBar = true;
    int logo = -1, banner = -1, background = -1, selection = -1, description = -1, footer = -1;
    float logoAspect = 1.f, logoScale = 1.f, bannerAlpha = 1.f, backgroundAlpha = 1.f, selectionAlpha = 1.f;
};
ThemeLook g_look;
std::map<std::string, int> g_texCache;
std::wstring themesDir() { return util::dataDir() + L"themes\\"; }
// Where a theme file (and the images next to it) lives.
std::wstring themeDirOf(const std::string& file) {
    const size_t s = file.find('/');
    return s == std::string::npos ? themesDir() : util::dataDir() + L"addons\\" + util::toWide(file.substr(0, s)) + L"\\themes\\";
}
std::wstring themePathOf(const std::string& file) {
    const size_t s = file.find('/');
    return themeDirOf(file) + util::toWide(s == std::string::npos ? file : file.substr(s + 1));
}
std::wstring g_imageDir;  // the applied theme's folder: its images are found there

bool parseColor(std::string v, uint32_t* out) {
    v = util::trim(v);
    if (v.empty()) return false;
    if (v[0] == '#') {
        v = v.substr(1);
        if (v.size() != 6 && v.size() != 8) return false;
        for (char c : v) if (!isxdigit(uint8_t(c))) return false;
        uint32_t x = uint32_t(strtoul(v.c_str(), nullptr, 16));
        *out = v.size() == 6 ? (x << 8 | 0xFF) : x;
        return true;
    }
    int c[4] = {0, 0, 0, 255}, n = 0;  // r, g, b[, a]
    for (const std::string& part : util::split(v, ','))
        if (n < 4) c[n++] = std::max(0, std::min(255, atoi(util::trim(part).c_str())));
    if (n < 3) return false;
    *out = uint32_t(c[0]) << 24 | uint32_t(c[1]) << 16 | uint32_t(c[2]) << 8 | uint32_t(c[3]);
    return true;
}
float pngAspect(const std::wstring& path) {
    unsigned char h[24] = {};
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return 0.f;
    fread(h, 1, sizeof(h), f);
    fclose(f);
    auto be = [&](int o) { return float(uint32_t(h[o]) << 24 | uint32_t(h[o + 1]) << 16 | uint32_t(h[o + 2]) << 8 | h[o + 3]); };
    return be(20) > 0.f ? be(16) / be(20) : 0.f;
}
int themeImage(const util::Ini& ini, const char* key, float* aspect = nullptr) {
    std::string v = util::trim(ini.get(key));
    if (v.empty()) return -1;
    std::wstring path = (g_imageDir.empty() ? themesDir() : g_imageDir) + util::toWide(v);
    if (aspect) *aspect = pngAspect(path);
    auto it = g_texCache.find(util::toUtf8(path));
    if (it != g_texCache.end()) return it->second;
    int t = util::fileExists(path) ? createTexture(util::toUtf8(path).c_str()) : -1;
    if (t < 0) util::log("theme: image %s not found or not a PNG", v.c_str());
    g_texCache[util::toUtf8(path)] = t;
    return t;
}
bool fileTime(const std::wstring& p, FILETIME* t) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return false;
    *t = d.ftLastWriteTime;
    return true;
}

// Build th:: and the accents for settings.accent: a built-in theme, or a file in themes\.
void applyTheme() {
    const int idx = settings.accent;
#define X(v, d, k) th::v = d;
    KEROSENE_THEME_COLORS(X)
    KEROSENE_THEME_SIZES(X)
#undef X
    th::MaxVisible = 14;
    g_look = ThemeLook{};
    g_appliedFile.clear();
    g_applied = idx;
    if (idx < kAccentCount) {
        const Accent& a = kAccents[std::max(0, idx)];
        g_acc = a.primary;
        g_acc2 = a.secondary;
        return;
    }
    if (idx - kAccentCount >= int(g_custom.size())) {  // the file went away
        settings.accent = g_applied = 0;
        g_acc = kAccents[0].primary;
        g_acc2 = kAccents[0].secondary;
        return;
    }
    const CustomTheme& ct = g_custom[size_t(idx - kAccentCount)];
    const std::wstring path = themePathOf(ct.file);
    g_imageDir = themeDirOf(ct.file);
    util::Ini ini;
    ini.load(path);
    g_appliedFile = ct.file;
    fileTime(path, &g_appliedTime);
    // base: a built-in theme to start from (its accents; Christmas also brings snow and the candy cane)
    int base = 0;
    const std::string b = util::lower(util::trim(ini.get("base")));
    for (int i = 0; i < kAccentCount; ++i)
        if (!b.empty() && util::lower(kAccents[i].name).find(b) == 0) base = i;
    g_acc = kAccents[base].primary;
    g_acc2 = kAccents[base].secondary;
    if (base == kChristmasAccent) {
        g_look.snow = g_look.candy = true;
        th::BannerTop = 0x7A1426FF;
        th::BannerBottom = 0x0D2617FF;
    }
    parseColor(ini.get("accent"), &g_acc);
    parseColor(ini.get("accent2"), &g_acc2);
#define X(v, d, k) parseColor(ini.get(k), &th::v);
    KEROSENE_THEME_COLORS(X)
#undef X
    const float textScale = std::max(0.5f, std::min(2.f, ini.getf("text_scale", 1.f)));
    const float sizeScale = std::max(0.5f, std::min(2.f, ini.getf("size_scale", 1.f)));
#define X(v, d, k) th::v = std::max(0.f, std::min(0.3f, ini.getf(k, th::v)));
    KEROSENE_THEME_SIZES(X)
#undef X
    for (float* t : {&th::TextTitle, &th::TextRow, &th::TextDesc, &th::TextSmall, &th::TextFooter}) *t *= textScale;
    for (float* t : {&th::BannerH, &th::TitleH, &th::CrumbH, &th::RowH, &th::FooterRowH}) *t *= sizeScale;
    th::MaxVisible = std::max(4, std::min(20, ini.geti("rows_visible", th::MaxVisible)));
    auto flag = [&](const char* k, bool* v) { *v = ini.geti(k, *v ? 1 : 0) != 0; };
    flag("snow", &g_look.snow);
    flag("candy_cane", &g_look.candy);
    flag("row_stripes", &g_look.stripes);
    flag("banner_lines", &g_look.bannerLines);
    flag("show_site", &g_look.site);
    flag("show_version", &g_look.version);
    flag("page_title_images", &g_look.pageTitles);
    flag("selection_bar", &g_look.selBar);
    g_look.logo = themeImage(ini, "logo_image", &g_look.logoAspect);
    g_look.banner = themeImage(ini, "banner_image");
    g_look.background = themeImage(ini, "background_image");
    g_look.selection = themeImage(ini, "selection_image");
    g_look.description = themeImage(ini, "description_image");
    g_look.footer = themeImage(ini, "footer_image");
    g_look.logoScale = std::max(0.2f, std::min(1.5f, ini.getf("logo_scale", 1.f)));
    g_look.bannerAlpha = std::max(0.f, std::min(1.f, ini.getf("banner_image_opacity", 1.f)));
    g_look.backgroundAlpha = std::max(0.f, std::min(1.f, ini.getf("background_image_opacity", 1.f)));
    g_look.selectionAlpha = std::max(0.f, std::min(1.f, ini.getf("selection_image_opacity", 1.f)));
    // Opening the menu re-reads the theme (reloadThemes): only a different file, or the same file saved again, is news.
    static std::string s_loggedFile;
    static FILETIME s_loggedTime{};
    if (s_loggedFile != ct.file || CompareFileTime(&s_loggedTime, &g_appliedTime) != 0) {
        s_loggedFile = ct.file;
        s_loggedTime = g_appliedTime;
        util::log("theme: %s (%s) applied", ct.name.c_str(), ct.file.c_str());
    }
}
void ensureTheme() {
    if (g_applied != settings.accent) applyTheme();
}
void watchTheme() {  // drawMenu only
    // Live editing: save the theme file and it's re-read within a second.
    const double now = util::now();
    if (g_appliedFile.empty() || now < g_nextWatch) return;
    g_nextWatch = now + 1.0;
    FILETIME t;
    if (fileTime(themePathOf(g_appliedFile), &t) && CompareFileTime(&t, &g_appliedTime) != 0) {
        g_texCache.clear();  // images may have changed too (the old textures stay with ViceHook)
        applyTheme();
    }
}
}  // namespace

std::vector<std::string> themeNames() {
    std::vector<std::string> v(kAccentNames, kAccentNames + kAccentCount);
    for (const CustomTheme& t : g_custom) v.push_back(t.name);
    return v;
}
int themeCount() { return kAccentCount + int(g_custom.size()); }
std::string themeFile(int idx) { return idx >= kAccentCount && idx < themeCount() ? g_custom[size_t(idx - kAccentCount)].file : ""; }
int themeByFile(const std::string& file) {
    for (size_t i = 0; i < g_custom.size(); ++i)
        if (util::lower(g_custom[i].file) == util::lower(file)) return kAccentCount + int(i);
    return -1;
}
static void refreshThemeLists(const std::vector<std::string>& names);
int reloadThemes() {
    const std::string keep = themeFile(settings.accent);
    std::vector<CustomTheme> found;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((themesDir() + L"*.ini").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            CustomTheme t;
            t.file = util::toUtf8(fd.cFileName);
            util::Ini ini;
            ini.load(themesDir() + fd.cFileName);
            t.name = util::trim(ini.get("name"));
            if (t.name.empty()) t.name = t.file.substr(0, t.file.size() - 4);
            found.push_back(t);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    // Themes of addons: "<addon name>: <name>", and never replacing a built-in or another theme.
    for (const auto& src : addons::themeSources()) {
        const std::wstring dir = util::dataDir() + L"addons\\" + util::toWide(src.first) + L"\\themes\\";
        WIN32_FIND_DATAW ad;
        HANDLE ah = FindFirstFileW((dir + L"*.ini").c_str(), &ad);
        if (ah == INVALID_HANDLE_VALUE) continue;
        int n = 0;
        do {
            if ((ad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || ++n > 50) continue;
            CustomTheme t;
            t.file = src.first + "/" + util::toUtf8(ad.cFileName);
            util::Ini ini;
            ini.load(dir + ad.cFileName);
            std::string nm = util::trim(ini.get("name"));
            if (nm.empty()) nm = util::toUtf8(ad.cFileName).substr(0, util::toUtf8(ad.cFileName).size() - 4);
            t.name = src.second + ": " + nm;
            found.push_back(t);
        } while (FindNextFileW(ah, &ad));
        FindClose(ah);
    }
    std::sort(found.begin(), found.end(), [](const CustomTheme& a, const CustomTheme& b) { return util::lower(a.name) < util::lower(b.name); });
    g_custom = found;
    // Keep the selected custom theme selected (its index can move); a deleted one falls back to Vice Violet.
    if (!keep.empty()) {
        const int i = themeByFile(keep);
        settings.accent = i >= 0 ? i : 0;
    }
    settings.accent = std::max(0, std::min(settings.accent, themeCount() - 1));
    g_applied = -1;  // re-read the selected file (images stay cached by path: no new textures)
    // The theme pickers (every list row bound to settings.accent) get the new names.
    refreshThemeLists(themeNames());
    return int(g_custom.size());
}
uint32_t accent() { ensureTheme(); return g_acc; }
uint32_t accent2() { ensureTheme(); return g_acc2; }
// 0.12.0: the theme in effect for panels drawn like the menu (the Spooner's object browser). Made again only when the
// theme changes.
const PanelLook& panelLook() {
    ensureTheme();
    static PanelLook l;
    static int s_for = -2;
    static std::string s_file;
    if (s_for != g_applied || s_file != g_appliedFile) {
        s_for = g_applied;
        s_file = g_appliedFile;
        l.titleBar = th::TitleBar, l.crumbBar = th::CrumbBar, l.panel = th::Panel, l.stripe = th::RowStripe;
        l.descBg = th::DescBg, l.footerBg = th::FooterBg, l.track = th::Track, l.text = th::Text, l.textSel = th::TextSel;
        l.textDim = th::TextDim, l.textMuted = th::TextMuted, l.sel = th::Sel ? th::Sel : g_acc, l.shadow = th::Shadow;
        l.titleH = th::TitleH, l.crumbH = th::CrumbH, l.rowH = th::RowH, l.padX = th::PadX, l.footerRowH = th::FooterRowH;
        l.textTitle = th::TextTitle, l.textRow = th::TextRow, l.textDesc = th::TextDesc, l.textSmall = th::TextSmall;
        l.textFooter = th::TextFooter;
    }
    return l;
}

// ---------------------------------------------------------------------------------------------
//  Menu model
// ---------------------------------------------------------------------------------------------
namespace {
std::deque<Menu> g_menus;  // deque: references stay valid while menus are created during building
struct Frame { int menu; int sel; int top; };
std::vector<Frame> g_nav;
bool g_open = false, g_blockLinger = false;
float g_fade = 0.f, g_hl = 0.f;
bool g_snap = true;

void clampScroll(Frame& f, int n) {
    int vis = std::min(n, th::MaxVisible);
    if (n <= 0) { f.sel = f.top = 0; return; }
    f.sel = std::max(0, std::min(f.sel, n - 1));
    if (f.sel < f.top) f.top = f.sel;
    if (f.sel >= f.top + vis) f.top = f.sel - vis + 1;
    f.top = std::max(0, std::min(f.top, n - vis));
}
Menu& menuAt(int id);
// Section rules (Type::Sep) are never selected: move the selection off one, towards dir, else the other way.
void settle(Frame& f, int dir) {
    const std::vector<Item>& items = menuAt(f.menu).items;
    const int n = int(items.size());
    if (n <= 0) return;
    f.sel = std::max(0, std::min(f.sel, n - 1));
    for (int d : {dir, -dir}) {
        int i = f.sel;
        while (i >= 0 && i < n && items[size_t(i)].type == Type::Sep) i += d;
        if (i >= 0 && i < n) { f.sel = i; break; }
    }
    clampScroll(f, n);
}
}  // namespace

int create(const char* title, const char* image) {
    g_menus.emplace_back();
    g_menus.back().title = title ? title : "";
    g_menus.back().image = image ? image : "";
    return int(g_menus.size() - 1);
}
Menu& get(int id) { return g_menus[size_t(id)]; }
namespace { Menu& menuAt(int id) { return g_menus[size_t(id)]; } }
int menuCount() { return int(g_menus.size()); }
static void refreshThemeLists(const std::vector<std::string>& names) {
    for (Menu& m : g_menus)
        for (Item& it : m.items)
            if (it.i == &settings.accent) it.opts = names;
}
int currentMenu() { return g_nav.empty() ? -1 : g_nav.back().menu; }
std::string pageName(int id) {
    if (id < 0 || id >= int(g_menus.size())) return std::string();
    const Menu& m = g_menus[size_t(id)];
    return m.image.empty() ? m.title : m.image;
}

static Item& addItem(Menu& m, Type t, std::string label, std::string desc) {
    m.items.emplace_back();
    Item& it = m.items.back();
    it.type = t;
    it.key = label;
    it.label = i18n::tr(label);
    it.desc = i18n::tr(desc);
    return it;
}
Menu& Menu::action(std::string l, std::string d, std::function<void()> fn) {
    addItem(*this, Type::Action, std::move(l), std::move(d)).fn = std::move(fn);
    return *this;
}
Menu& Menu::toggle(std::string l, bool* v, std::string d, std::function<void()> c) {
    Item& it = addItem(*this, Type::Toggle, std::move(l), std::move(d));
    it.b = v; it.fn = std::move(c);
    return *this;
}
Menu& Menu::integer(std::string l, int* v, int mn, int mx, int step, const char* f, std::string d, std::function<void()> c) {
    Item& it = addItem(*this, Type::Int, std::move(l), std::move(d));
    it.i = v; it.imin = mn; it.imax = mx; it.istep = step; it.fmt = f; it.fn = std::move(c);
    return *this;
}
Menu& Menu::real(std::string l, float* v, float mn, float mx, float step, const char* f, std::string d, std::function<void()> c) {
    Item& it = addItem(*this, Type::Float, std::move(l), std::move(d));
    it.f = v; it.fmin = mn; it.fmax = mx; it.fstep = step; it.fmt = f; it.fn = std::move(c);
    return *this;
}
Menu& Menu::list(std::string l, int* idx, std::vector<std::string> o, std::string d, std::function<void()> c) {
    Item& it = addItem(*this, Type::List, std::move(l), std::move(d));
    it.i = idx; it.opts = std::move(o); it.fn = std::move(c);
    return *this;
}
Menu& Menu::multi(std::string l, std::vector<Opt> o, std::string d, std::function<void()> c) {
    Item& it = addItem(*this, Type::Multi, std::move(l), std::move(d));
    for (Opt& x : o) {
        it.opts.push_back(i18n::tr(x.label));
        it.optKey.push_back(x.label);
        it.optSave.push_back(x.save ? 1 : 0);
        it.bs.push_back(x.b);
        it.optDesc.push_back(i18n::tr(x.desc));
        it.acts.push_back(std::move(x.fn));
        it.optExp.push_back(x.exp ? 1 : 0);
    }
    it.fn = std::move(c);
    return *this;
}
Menu& Menu::with(int* v, int mn, int mx, int step, const char* f, std::function<void()> c) {
    if (items.empty()) return *this;
    Item& it = items.back();
    it.i = v; it.imin = mn; it.imax = mx; it.istep = step; it.fmt = f; it.numFn = std::move(c);
    return *this;
}
Menu& Menu::with(float* v, float mn, float mx, float step, const char* f, std::function<void()> c) {
    if (items.empty()) return *this;
    Item& it = items.back();
    it.f = v; it.fmin = mn; it.fmax = mx; it.fstep = step; it.fmt = f; it.numFn = std::move(c);
    return *this;
}
Menu& Menu::acts(std::string l, std::vector<Act> a, std::string d) {
    Item& it = addItem(*this, Type::Acts, std::move(l), std::move(d));
    for (Act& x : a) {
        it.opts.push_back(i18n::tr(x.label));
        it.optKey.push_back(x.label);
        it.optDesc.push_back(i18n::tr(x.desc));
        it.acts.push_back(std::move(x.fn));
        it.optExp.push_back(x.exp ? 1 : 0);
    }
    return *this;
}
Menu& Menu::step(std::string l, std::function<void(int)> go, std::function<std::string()> v, std::string d) {
    Item& it = addItem(*this, Type::Step, std::move(l), std::move(d));
    it.step = std::move(go);
    it.value = std::move(v);
    return *this;
}
Menu& Menu::colour(std::string l, int* rgb, std::string d, std::function<void()> c) {
    Item& it = addItem(*this, Type::Colour, std::move(l), std::move(d));
    it.i = rgb;
    it.fn = std::move(c);
    return *this;
}
Menu& Menu::link(std::string l, int target, std::string d, std::function<void()> before) {
    Item& it = addItem(*this, Type::Link, std::move(l), std::move(d));
    it.target = target; it.fn = std::move(before);
    return *this;
}
Menu& Menu::info(std::string l, std::string d, std::function<std::string()> v) {
    addItem(*this, Type::Info, std::move(l), std::move(d)).value = std::move(v);
    return *this;
}
Menu& Menu::section(std::string l) {
    addItem(*this, Type::Sep, std::move(l), "");
    return *this;
}
Menu& Menu::icon(std::string n) { if (!items.empty()) items.back().icon = std::move(n); return *this; }
Menu& Menu::exp() { if (!items.empty()) items.back().badge = Badge::Exp; return *this; }
Menu& Menu::na() { if (!items.empty()) items.back().badge = Badge::NA; return *this; }
Menu& Menu::val(std::function<std::string()> v) { if (!items.empty()) items.back().value = std::move(v); return *this; }
Menu& Menu::noWrap() { if (!items.empty()) items.back().wrap = false; return *this; }
Menu& Menu::onEnter(std::function<void()> fn) { if (!items.empty()) items.back().enter = std::move(fn); return *this; }
Menu& Menu::noSave() { if (!items.empty()) items.back().remember = false; return *this; }
Menu& Menu::quietRestore() { if (!items.empty()) items.back().quiet = true; return *this; }
Menu& Menu::keyNames() { if (!items.empty()) items.back().rawOpts = true; return *this; }
Menu& Menu::saveAs(std::string key) { if (!items.empty()) items.back().key = std::move(key); return *this; }
Menu& Menu::markNew(const char* version) { if (!items.empty()) items.back().newIn = version; return *this; }
Menu& Menu::rememberUnder(const char* page) { if (!items.empty()) items.back().rememberAs = page; return *this; }

// ---- NEW tags (0.11.0) ---------------------------------------------------------------------------------------------
// A row marked new in this version (markNew("0.11.0")) shows a small NEW pill after its name, in the theme's accent,
// until you've seen it: resting on it for 0.6 s, or using it. A page new in this version (Menu::newIn) shows the pill on
// the rows that link to it, until you open it; its own rows aren't tagged. A link to a page with something new in it
// further down shows only a small dot, so the pages above stay quiet. Tags of an older version never show: nothing to
// clean up at the next release. Seen ones are kept in settings.ini (new_seen=<version>:<ids>); Settings > NEW Tags
// switches them all off.
namespace {
std::unordered_set<uint32_t> g_seenNew;
bool g_newDirty = false;          // seen something: settings.ini is written when the menu closes, or a few seconds on
double g_newSavedAt = 0;
int g_dwellMenu = -1, g_dwellSel = -1;
double g_dwellSince = 0;
int g_newGen = 0;                 // bumped when what's seen changes: the page dots are worked out again
std::vector<int8_t> g_pageNew;    // per page: 1 something unseen in it or under it, 0 nothing (-1 not worked out)
int g_pageNewGen = -1;
double g_pageNewAt = -1;
constexpr double kNewDwell = 0.6;

// NEW tags belong to a release series: in 0.11.1 a row marked "0.11.0" or "0.11.1" is new, so a fix release keeps the
// tags of the feature release before it (and what you've seen of them) and its own new rows get one too. versionNow()
// names the series ("0.11.0" for every 0.11.x): it keys new_seen= in settings.ini, so what you've seen carries over
// from one 0.11.x to the next. Made once (0.11.1: it was built twice for every row the menu drew).
const std::string& versionNow() {
    static const std::string v = [] {
        const std::string s = KEROSENE_VERSION_STRING;  // "0.11.1-alpha"
        const size_t dot = s.find('.', s.find('.') + 1);
        return (dot == std::string::npos ? s.substr(0, s.find('-')) : s.substr(0, dot)) + ".0";
    }();
    return v;
}
// The patch number of a version in this series up to this build ("0.11.0" -> 0, "0.11.1" -> 1), else -1.
int seriesPatch(const char* v) {
    if (!v) return -1;
    const std::string& base = versionNow();
    const size_t n = base.size() - 1;  // "0.11."
    if (strncmp(v, base.c_str(), n) != 0) return -1;
    char* end = nullptr;
    const long p = strtol(v + n, &end, 10);
    if (end == v + n || *end || p < 0 || p > KEROSENE_VERSION_PATCH || p > 63) return -1;
    return int(p);
}
uint64_t g_allSeenPatches = 0;  // bit k: Mark All as Seen covered version <series>.k (worked out when what's seen is set)
bool thisVersion(const char* v) { return v && !(g_allSeenPatches & 1); }  // VICE: every marked row came after VICE 1.0
uint32_t fnv32(const std::string& s) {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    return h;
}
uint32_t rowId(int menu, const Item& it) { return fnv32(pageName(menu) + "|" + (it.key.empty() ? it.label : it.key)); }
uint32_t pageId(int menu) { return fnv32("page|" + pageName(menu)); }
// Mark All as Seen, one id per version ("all|0.11.0", as 0.11.0 wrote it): pages not built yet too. A later fix
// release's own new rows still get their tags.
uint32_t allSeenId(int patch) {
    const std::string& base = versionNow();
    return fnv32("all|" + base.substr(0, base.size() - 1) + std::to_string(patch));
}
void workOutAllSeen() {
    g_allSeenPatches = 0;
    for (int k = 0; k <= KEROSENE_VERSION_PATCH && k < 64; ++k)
        if (g_seenNew.count(allSeenId(k))) g_allSeenPatches |= uint64_t(1) << k;
}
bool tagsOn() { return settings.newTags; }
bool pageIsNew(int menu) {  // the page itself, not opened yet
    return tagsOn() && thisVersion(g_menus[size_t(menu)].newIn) && !g_seenNew.count(pageId(menu));
}
bool rowIsNew(int menu, const Item& it) { return tagsOn() && thisVersion(it.newIn) && !g_seenNew.count(rowId(menu, it)); }
void seeNew(uint32_t id) {
    if (g_seenNew.insert(id).second) { g_newDirty = true; ++g_newGen; }
}
// Something unseen on this page or on a page it links to (worked out for every page at once, a depth-first walk).
bool pageHasNewInside(int menu) {
    const double now = util::now();
    if (g_pageNewGen != g_newGen || g_pageNew.size() != g_menus.size() || now - g_pageNewAt > 2.0) {  // dynamic pages change
        g_pageNew.assign(g_menus.size(), -1);
        g_pageNewGen = g_newGen;
        g_pageNewAt = now;
    }
    int8_t& c = g_pageNew[size_t(menu)];
    if (c >= 0) return c != 0;
    c = 0;  // a page linking back to one being worked out counts it as nothing (no loops)
    bool found = false;
    const Menu& m = g_menus[size_t(menu)];
    for (const Item& it : m.items) {
        if (found) break;
        if (rowIsNew(menu, it)) { found = true; break; }
        if (it.type == Type::Link && it.target >= 0 && it.target < int(g_menus.size()) &&
            (pageIsNew(it.target) || pageHasNewInside(it.target))) { found = true; break; }
    }
    g_pageNew[size_t(menu)] = found ? 1 : 0;
    return found;
}
}  // namespace

// Simulator only: does a link to this page show the NEW dot (something unseen on it or further in)?
bool testPageDot(int menu) { return menu >= 0 && menu < menuCount() && tagsOn() && pageHasNewInside(menu); }
int testPageByTitle(const char* title) {
    for (int i = 0; i < menuCount(); ++i)
        if (g_menus[size_t(i)].title == title) return i;
    return -1;
}
namespace { std::string valueText(const Item& it); }  // Rendering, below
// Simulator only: the value a row shows, in the current language (key: the row's English label); "" if no such row.
std::string testRowValue(int menu, const char* key) {
    if (menu < 0 || menu >= menuCount()) return "";
    for (const Item& it : g_menus[size_t(menu)].items)
        if (it.key == key) return valueText(it);
    return "";
}

std::string seenNewList() {
    std::string out = versionNow() + ":";
    bool first = true;
    for (uint32_t id : g_seenNew) { out += (first ? "" : ",") + util::fmt("%08x", id); first = false; }
    return out;
}
void setSeenNewList(const std::string& list) {
    g_seenNew.clear();
    g_allSeenPatches = 0;
    const size_t colon = list.find(':');
    if (colon == std::string::npos || list.substr(0, colon) != versionNow()) return;  // another version's: none seen
    size_t p = colon + 1;
    while (p < list.size()) {
        size_t e = list.find(',', p);
        if (e == std::string::npos) e = list.size();
        if (e > p) g_seenNew.insert(uint32_t(strtoul(list.substr(p, e - p).c_str(), nullptr, 16)));
        p = e + 1;
    }
    workOutAllSeen();
    ++g_newGen;
}
void markAllNewSeen() {
    for (int id = 0; id < int(g_menus.size()); ++id) {
        if (thisVersion(g_menus[size_t(id)].newIn)) g_seenNew.insert(pageId(id));
        for (const Item& it : g_menus[size_t(id)].items)
            if (thisVersion(it.newIn)) g_seenNew.insert(rowId(id, it));
    }
    for (int k = 0; k <= KEROSENE_VERSION_PATCH && k < 64; ++k) g_seenNew.insert(allSeenId(k));
    workOutAllSeen();
    g_newDirty = true;
    ++g_newGen;
}
// A row used (changed, pressed) is seen too.
static void usedNew(const Item& it) {
    if (!it.newIn || g_nav.empty()) return;
    const int menu = g_nav.back().menu;
    const std::vector<Item>& items = g_menus[size_t(menu)].items;
    if (&it >= items.data() && &it < items.data() + items.size() && thisVersion(it.newIn)) seeNew(rowId(menu, it));
}
// Every frame: resting on a NEW row sees it; what's seen is written to settings.ini when the menu closes (or every 5 s).
static void newTick(double now) {
    if (g_open && !g_nav.empty()) {
        const Frame& f = g_nav.back();
        const std::vector<Item>& items = g_menus[size_t(f.menu)].items;
        if (f.sel >= 0 && f.sel < int(items.size())) {
            if (f.menu != g_dwellMenu || f.sel != g_dwellSel) {
                g_dwellMenu = f.menu, g_dwellSel = f.sel, g_dwellSince = now;
            } else if (now - g_dwellSince >= kNewDwell && rowIsNew(f.menu, items[size_t(f.sel)])) {
                seeNew(rowId(f.menu, items[size_t(f.sel)]));
            }
        }
    }
    if (g_newDirty && (!g_open || now - g_newSavedAt > 5.0)) {
        g_newDirty = false;
        g_newSavedAt = now;
        settingsm::save();
    }
}
int unseenNewCount() {
    // Settings' NEW count shows every frame its row does: worked out again when something is seen, or once a second
    // (pages built meanwhile), not by walking every row of every page each frame (0.11.1).
    static int n = 0, gen = -1;
    static bool tags = false;
    static size_t pages = 0;
    static double at = -1;
    const double now = util::now();
    if (gen == g_newGen && tags == tagsOn() && pages == g_menus.size() && at >= 0 && now - at < 1.0) return n;
    gen = g_newGen;
    tags = tagsOn();
    pages = g_menus.size();
    at = now;
    n = 0;
    for (int id = 0; id < int(g_menus.size()); ++id) {
        if (pageIsNew(id)) ++n;
        for (const Item& it : g_menus[size_t(id)].items) n += rowIsNew(id, it);
    }
    return n;
}
Menu& Menu::right(std::function<void()> fn, std::string hint) {
    if (!items.empty()) items.back().onRight = std::move(fn), items.back().rightHint = std::move(hint);
    return *this;
}

static void runRebuild(int id) {
    Menu& m = get(id);
    if (m.rebuild) {
        m.items.clear();
        m.rebuild(m);
        remember::pageBuilt(id);  // the first build of a dynamic page gives its rows' defaults
    }
}
void rebuildMenu(int id) { if (id >= 0 && id < menuCount()) runRebuild(id); }

void push(int id) {
    if (id < 0 || id >= int(g_menus.size())) return;
    if (thisVersion(g_menus[size_t(id)].newIn)) seeNew(pageId(id));  // a new page, opened: its NEW tag has done its job
    runRebuild(id);
    g_nav.push_back({id, 0, 0});
    settle(g_nav.back(), +1);
    g_snap = true;
}
void pop() {
    if (g_nav.size() > 1) {
        g_nav.pop_back();
        runRebuild(g_nav.back().menu);
        clampScroll(g_nav.back(), int(get(g_nav.back().menu).items.size()));
        settle(g_nav.back(), +1);
        g_snap = true;
    } else {
        close();
    }
}
void refresh() {
    if (g_nav.empty()) return;
    runRebuild(g_nav.back().menu);
    clampScroll(g_nav.back(), int(get(g_nav.back().menu).items.size()));
    settle(g_nav.back(), +1);
}

// ---- Tabs (VICE) -------------------------------------------------------------------------------
// The page you opened from the main menu is a section; it and every page it links to are that section's tabs,
// switched with Q / E (pad: LB / RB). Switching keeps the section page underneath, so Backspace still goes back.
namespace {
struct Tabs {
    std::vector<std::string> labels;
    std::vector<int> targets;  // menu id of each tab; [0] is the section page
    std::vector<int> rows;     // the section page's row that links to each tab ([0]: -1)
    int active = -1;
};
// The nav index of the page whose tabs show: 1 (the section), or a page deeper in with its own tab list (VICE: Ped ESP
// and its Colours & Style), on it or on one of its tabs.
size_t tabBase() {
    const size_t n = g_nav.size();
    if (n >= 3) {
        if (!get(g_nav[n - 1].menu).tabList.empty()) return n - 1;
        const Menu& pm = get(g_nav[n - 2].menu);
        if (n - 2 >= 2 && std::find(pm.tabList.begin(), pm.tabList.end(), g_nav[n - 1].menu) != pm.tabList.end()) return n - 2;
    }
    return 1;
}
// A tab switch slides the underline (and a strip too long for the menu) to the new tab, the two labels' colours
// fading along: where each tab stood when the switch began, from the menu's left edge, and how far along it is.
struct TabSlide {
    struct Tab { float cx = 0.f, on = 0.f; };
    std::vector<int> key;         // the section's pages: another section starts in place
    int active = -1;
    float t = 1.f;                // 0..1, advanced in tick
    std::vector<Tab> from, now;
    float fromX = 0.f, fromW = 0.f, nowX = 0.f, nowW = 0.f;  // the underline
};
TabSlide g_tabSlide;
constexpr float kTabSlideTime = 0.22f;

Tabs currentTabs() {
    Tabs t;
    if (g_nav.size() < 2) return t;
    const size_t base = tabBase();
    const int root = g_nav[base].menu;
    const Menu& rm = get(root);
    t.labels.push_back(i18n::tr(rm.tabName.empty() ? rm.title : rm.tabName));
    t.targets.push_back(root);
    t.rows.push_back(-1);
    if (!rm.tabList.empty()) {
        for (int target : rm.tabList) {
            if (target < 0 || target >= int(g_menus.size())) continue;
            int row = -1;
            for (size_t i = 0; i < rm.items.size(); ++i)
                if (rm.items[i].type == Type::Link && rm.items[i].target == target) { row = int(i); break; }
            const Menu& tm = get(target);
            t.labels.push_back(i18n::tr(tm.tabName.empty() ? tm.title : tm.tabName));
            t.targets.push_back(target);
            t.rows.push_back(row);
        }
    } else
    for (size_t i = 0; i < rm.items.size(); ++i) {
        const Item& it = rm.items[i];
        if (it.type != Type::Link || it.badge == Badge::NA || it.target < 0 || it.target == root) continue;
        if (std::find(t.targets.begin(), t.targets.end(), it.target) != t.targets.end()) continue;
        t.labels.push_back(it.label);
        t.targets.push_back(it.target);
        t.rows.push_back(int(i));
    }
    if (g_nav.size() == base + 1) t.active = 0;
    else
        for (size_t k = 1; k < t.targets.size(); ++k)
            if (t.targets[k] == g_nav[base + 1].menu) t.active = int(k);
    return t;
}
void switchTab(int dir) {
    Tabs t = currentTabs();
    const int n = int(t.targets.size());
    if (n < 2) return;
    const int from = t.active < 0 ? 0 : t.active;
    const int to = ((from + dir) % n + n) % n;
    const size_t base = tabBase();
    g_nav.resize(base + 1);
    Frame& root = g_nav[base];
    if (to == 0) {
        refresh();
        g_snap = true;
        return;
    }
    if (t.rows[size_t(to)] >= 0) {
        root.sel = t.rows[size_t(to)];
        clampScroll(root, int(get(root.menu).items.size()));
        auto before = get(root.menu).items[size_t(root.sel)].fn;  // a copy: it may rebuild the page
        if (before) before();
    }
    push(t.targets[size_t(to)]);
}
}  // namespace
void open() {
    if (g_nav.empty()) push(0);
    else refresh();
    g_open = true;
    reloadThemes();  // pick up theme files added while the menu was closed
    g_snap = true;
}
namespace {
std::function<void(int, int)> g_rowPick;  // pickRow (Key Bindings): the next Enter / A on a row picks it instead of running it
int g_pickedOpt = -1;                      // which option of a dropdown was picked (-1: the row itself)
}  // namespace
int pickedOption() { return g_pickedOpt; }
void closeDrop();
void close() {
    g_open = false;
    g_blockLinger = true;
    closeDrop();
    if (g_rowPick) {
        g_rowPick = nullptr;
        util::notify("Key binding cancelled");
    }
}
bool isOpen() { return g_open; }
bool hidden() { return settings.cleanMode && !g_open; }

// ---------------------------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------------------------
namespace {
bool g_down[256];
int g_presses[256];       // presses since last frame (a tap shorter than a frame still counts)
bool g_pressedNow[256];   // this frame's view
int g_pressMods[256];     // the modifiers held when each key was last pressed (kModCtrl | kModAlt | kModShift)
int g_capturedMods = 0;   // the modifiers held with the key a capture got (captureAnyKey)
double g_keepAllUntil = 0;  // every key kept from the game until then: Esc that ended a capture (no pause menu)
int modsFrom(BOOL alt) {
    int m = 0;
    if (g_down[VK_CONTROL] || g_down[VK_LCONTROL] || g_down[VK_RCONTROL]) m |= kModCtrl;
    if (alt || g_down[VK_MENU] || g_down[VK_LMENU] || g_down[VK_RMENU]) m |= kModAlt;
    if (g_down[VK_SHIFT] || g_down[VK_LSHIFT] || g_down[VK_RSHIFT]) m |= kModShift;
    return m;
}
bool isModifier(int vk) {
    return vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL || vk == VK_MENU || vk == VK_LMENU ||
           vk == VK_RMENU || vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT;
}
bool g_usingPad = false;
DWORD g_pollPressAt[256] = {};      // when the direct pad poll counted a press (GetTickCount)
DWORD g_handlerPressAt[256] = {};   // when ViceHook's keyboard handler counted one

enum Btn { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_SELECT, B_BACK, B_TOGGLE, B_TABL, B_TABR, B_COUNT };
struct BtnState { bool down = false, pressed = false, fired = false; double downAt = 0, nextAt = 0; };
BtnState g_btn[B_COUNT];
constexpr double kRepeatDelay = 0.32, kRepeatRate = 0.075, kRepeatFast = 0.030, kFastAfter = 1.2;

bool isPadKey(int vk) { return vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; }
}  // namespace

// ---- hotkeys ----------------------------------------------------------------------------------
namespace {
struct KeyName { int vk; const char* name; };
// Keys that can be hotkeys: none the menu navigates with (arrows, Enter, Backspace, - (0.11.0), numpad 0-8), none ViceHook
// uses (` console, Insert reload: reservedKey says so, and Insert is free once the reload has another key), no letters
// or digits the game is played with.
const KeyName kKeyNames[] = {
    {VK_INSERT, "Insert"},  // 0.11.0: free once ViceHook's plugin reload has another key (Settings > Hotkeys)
    {VK_F1, "F1"}, {VK_F2, "F2"}, {VK_F3, "F3"}, {VK_F4, "F4"}, {VK_F5, "F5"}, {VK_F6, "F6"}, {VK_F7, "F7"},
    {VK_F8, "F8"}, {VK_F9, "F9"}, {VK_F10, "F10"}, {VK_F11, "F11"}, {VK_F12, "F12"}, {VK_HOME, "Home"},
    {VK_END, "End"}, {VK_PRIOR, "Page Up"}, {VK_NEXT, "Page Down"}, {VK_DELETE, "Delete"}, {VK_MULTIPLY, "Num *"},
    {VK_DIVIDE, "Num /"}, {VK_SUBTRACT, "Num -"}, {VK_ADD, "Num +"}, {VK_SCROLL, "Scroll Lock"}, {VK_PAUSE, "Pause"},
    // 0.11.0 (akarakalp's #92): letters but W, A, S and D (walking, driving, the menu with the keyboard), digits, Num 9,
    // Num . and punctuation. They also reach the game: picking one the game uses is up to you.
    {VK_NUMPAD9, "Num 9"}, {VK_DECIMAL, "Num ."},
    {'B', "B"}, {'C', "C"}, {'E', "E"}, {'F', "F"}, {'G', "G"}, {'H', "H"}, {'I', "I"}, {'J', "J"}, {'K', "K"},
    {'L', "L"}, {'M', "M"}, {'N', "N"}, {'O', "O"}, {'P', "P"}, {'Q', "Q"}, {'R', "R"}, {'T', "T"}, {'U', "U"},
    {'V', "V"}, {'X', "X"}, {'Y', "Y"}, {'Z', "Z"},
    {'0', "0"}, {'1', "1"}, {'2', "2"}, {'3', "3"}, {'4', "4"}, {'5', "5"}, {'6', "6"}, {'7', "7"}, {'8', "8"}, {'9', "9"},
    {VK_OEM_1, ";"}, {VK_OEM_7, "'"}, {VK_OEM_COMMA, ","}, {VK_OEM_PERIOD, "."}, {VK_OEM_2, "/"}, {VK_OEM_4, "["},
    {VK_OEM_6, "]"}, {VK_OEM_PLUS, "="},  // not -: the menu's other Back key (0.11.0)
};
const char* const kHotkeyLabels[] = {"Open / Close Menu", "Clean Recording Mode", "Ghost Observer", "Noclip", "First Person",
                                     "Teleport to Waypoint", "Undo Last Teleport", "Auto Drive to Waypoint", "Vehicle Jump",
                                     "Restore Original Character", "Spooner Mode", "Reload Plugins"};
const char* const kHotkeyIni[] = {"menu_key", "clean_key", "ghost_key", "noclip_key", "first_person_key", "waypoint_key",
                                  "undo_teleport_key", "auto_drive_key", "vehicle_jump_key", "restore_character_key",
                                  "spooner_key", "reload_plugins_key"};  // the last one isn't written: ViceHook keeps its key (ViceHook.ini)
const int kAutoVictory[] = {VK_F7, VK_F8, VK_F9, VK_F11, VK_F5, 0, 0, 0, 0, 0, VK_F6, 0};
const int kAutoDarner[] = {VK_F6, VK_F10, VK_F9, VK_F11, VK_F5, 0, 0, 0, 0, 0, VK_F12, 0};
// larp and its forks (0.10.2, PR #49 by Marek-Codex; issues #43 and #39). larp uses F6 (lets the mouse go, in its
// mouse-and-keyboard mode), F7 (its first-person view, since 4.3), F9 (its performance panel) and F10 (its settings
// menu); GIMZZY's build F2 (lets the mouse go). Read in larp-amd's source, 2026-12-06 (crates/larp-hle/src/modules/
// gameinput.rs, gameinput/mnk.rs; issue #5). larpcity/larp added F5 (force on-foot: W and S stop being the throttle and
// brake, commit eca5641) and F8 (vehicle camera auto-center, 4494143) in gameinput/mouse.rs on 2026-12-06, and its
// forks (LarpCity, MiniXS, Vodka, bandaid) have them too: Kerosene's menu on F5 flipped force on-foot with every
// opening, so W and S stopped driving after an odd number (#43, #39). So under larp the menu is F4, clean recording F3,
// Ghost Observer F1, and F5 and F8 are larp's. Applies to larp, GIMZZY's build, larp-amd, LarpCity and bandaid.
const int kAutoLarp[] = {VK_F4, VK_F3, VK_F1, VK_F11, VK_F12, 0, 0, 0, 0, 0, VK_HOME, 0};
// Nerr (larp one folder down, runtime\bin\larp.exe beside "Nerr Launcher.exe") keeps F1 to F4 (settings, FPS advisor,
// performance and pipeline panels), F7 (Menyoo) and F9 (the mouse) itself, so larp's F4 / F3 / F1 can't be its keys:
// the menu stays on F5 there (tested on Nerr 4.0 r5 in 0.10.1; its larp has no force on-foot key: no such text in its
// larp.exe, 2026-12-10), clean recording F8, Ghost Observer Home.
const int kAutoNerr[] = {VK_F5, VK_F8, VK_HOME, VK_F11, VK_F12, 0, 0, 0, 0, 0, VK_END, 0};
// MiniXS (Androtim/MiniXS, read 2026-12-10: crates/larp-hle/src/modules/gameinput.rs, gameinput/mouse.rs) uses F1 and
// F10 (its menu), F3 (its performance panel), F5 (force on-foot), F6 (mouse capture), F7 (first person), F8 (vehicle
// camera auto-center) and F12 (screenshots); F9 it leaves to PresentMon.
const int kAutoMiniXS[] = {VK_F4, VK_F2, VK_HOME, VK_F11, VK_END, 0, 0, 0, 0, 0, VK_F9, 0};
// Vodka (skuza's fork of larp) uses F5 (force on-foot), F6 (cursor lock), F7 (first person), F8 (vehicle camera
// auto-center), F9 (performance HUD) and F10 (settings menu), plus [ and ] for aim sensitivity and Alt+Enter. Read in
// Vodka's source, 2026-12-09 (crates/larp-hle/src/modules/gameinput.rs, gameinput/mnk.rs, settings/menu.rs).
// Its default bindings.ini has no F1-F4, F11 or F12.
const int kAutoVodka[] = {VK_F4, VK_F3, VK_F2, VK_F11, VK_F12, 0, 0, 0, 0, 0, VK_F1, 0};
// Teleport to Waypoint, Undo Last Teleport, Auto Drive (0.11.0, akarakalp's #92 and #94), Vehicle Jump (0.11.0,
// Gamen0ut's #72: its F3 under larp is larp's clean recording key now, and larp has no F key left) and Restore Original
// Character (0.11.0, issue #41) have no automatic key (0 above) on any layer (Spooner Mode, 0.12.0, Kyuhl's #106, has one:
// entering a camera mode is harmless, and its key is one no emulator uses and no other automatic hotkey has): a stray press would move you, take the
// wheel or end your model, so they're off until you pick a key for them (Settings > Hotkeys; Auto Drive's, Vehicle
// Jump's and Restore Original Character's also on their own pages).
static_assert(std::size(kHotkeyLabels) == size_t(Hotkey::Count) && std::size(kHotkeyIni) == size_t(Hotkey::Count) &&
                  std::size(kAutoVictory) == size_t(Hotkey::Count) && std::size(kAutoDarner) == size_t(Hotkey::Count) &&
                  std::size(kAutoLarp) == size_t(Hotkey::Count) && std::size(kAutoNerr) == size_t(Hotkey::Count) &&
                  std::size(kAutoMiniXS) == size_t(Hotkey::Count) && std::size(kAutoVodka) == size_t(Hotkey::Count),
              "every hotkey table has one entry per ui::Hotkey");
static_assert(size_t(Hotkey::Count) <= sizeof(Settings::keys) / sizeof(int), "Settings::keys holds every hotkey");
// Where an automatic hotkey goes when its key is taken (by a key you picked for another hotkey): the first free one.
const int kSpare[] = {VK_F5, VK_F4, VK_F12, VK_F11, VK_F8, VK_F3, VK_F6, VK_F9, VK_F7, VK_F10, VK_F1, VK_F2,
                      VK_HOME, VK_END, VK_PRIOR, VK_NEXT, VK_DELETE, VK_PAUSE, VK_SCROLL};

std::function<void(int)> g_captureDone;
bool g_capturing = false;
bool g_captureAny = false;  // captureAnyKey: bindKeyName's keys count too, with their modifiers
int g_captured = -1;        // set by the keyboard handler, handed to g_captureDone on the UI fiber
double g_captureSince = 0;
int g_swallowUp = 0;        // the captured key: its release is not a press for the menu
// The pad (0.11.0): every button of every pad Kerosene reads, this frame and last (padBits()), and the buttons held when
// a capture began or ended, which are ignored until they're let go (the A that pressed the row, the combo just picked).
WORD g_padNow = 0, g_padPrev = 0, g_padSwallow = 0;
WORD g_capFirst = 0;        // capturing: the first pad button held (a combo is it and the next one pressed)
bool g_capLone = false;     // capturing: a single button was pressed and let go (the row says to hold it)
constexpr WORD kMenuPadAuto = 0x0200 | 0x0004;  // RB + d-pad left
constexpr WORD kPadNav = 0x0001 | 0x0002 | 0x0004 | 0x0008 | 0x1000 | 0x2000;  // what the open menu moves with
}  // namespace

// The program the game runs in: its file name (no folder), and the folder it is in (ending in a slash).
static void programPath(std::wstring& folder, std::wstring& name) {
    std::wstring path(32768, L'\0');  // long paths too: a cut-off path would name the wrong program
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    if (length == 0 || length >= path.size()) return;
    path.resize(length);
    const size_t slash = path.find_last_of(L"\\/");
    folder = slash == std::wstring::npos ? std::wstring() : path.substr(0, slash + 1);
    name = path.substr(slash == std::wstring::npos ? 0 : slash + 1);
}
// MiniXS: a fork of larp (MiniXS.exe, beside the game's own files; its mods in %LOCALAPPDATA%\larp\mods). Its
// settings are larp's (LARP_* variables, F7 its first-person view, F10 its menu) plus F1 for the same menu and F3 for
// its performance panel (read in its settings.ini, 2026-12-10).
bool underMiniXS() {
    static const bool detected = [] {
        std::wstring folder, name;
        programPath(folder, name);
        return _wcsnicmp(name.c_str(), L"minixs", 6) == 0;
    }();
    return detected;
}
// bandaid (dasidk/bandaid): a fork of larp built from source, bandaid.exe in its target\release folder. Its keys are
// larp's (LARP_* switches, F10 its settings menu and the mouse release, F9 its performance panel, F7 its optional
// first-person view; read in its README, 2026-12-10).
static bool underBandaid() {
    static const bool detected = [] {
        std::wstring folder, name;
        programPath(folder, name);
        return _wcsnicmp(name.c_str(), L"bandaid", 7) == 0;
    }();
    return detected;
}
// Nerr: larp.exe in Nerr-Windows-x64\runtime\bin, with "Nerr Launcher.exe" two folders up.
static bool underNerr() {
    static const bool detected = [] {
        std::wstring folder, name;
        programPath(folder, name);
        if (folder.empty() || _wcsnicmp(name.c_str(), L"larp", 4) != 0) return false;
        const DWORD a = GetFileAttributesW((folder + L"..\\..\\Nerr Launcher.exe").c_str());
        return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
    }();
    return detected;
}
// The layer, by the name of the program the game runs in: vodka*.exe (Vodka), darner*.exe, larp*.exe (listed as
// CNF), minixs*.exe (MiniXS) and bandaid*.exe (bandaid; both forks of larp: larp's keys), else VIctory. Vodka is a fork of larp, and its releases
// before the rename shipped the runtime as larp.exe: a larp*.exe with vodka-launcher.exe beside it is Vodka (it has
// Vodka's keys, not larp's).
Layer layer() {
    static const Layer detected = [] {
        std::wstring folder, nameBuf;
        programPath(folder, nameBuf);
        if (nameBuf.empty()) return Layer::Victory;
        const wchar_t* name = nameBuf.c_str();
        if (_wcsnicmp(name, L"vodka", 5) == 0) return Layer::Vodka;
        if (_wcsnicmp(name, L"darner", 6) == 0) return Layer::Darner;
        if (_wcsnicmp(name, L"minixs", 6) == 0) return Layer::Larp;
        if (_wcsnicmp(name, L"bandaid", 7) == 0) return Layer::Larp;
        if (_wcsnicmp(name, L"larp", 4) == 0) {
            const DWORD a = GetFileAttributesW((folder + L"vodka-launcher.exe").c_str());
            return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY) ? Layer::Vodka : Layer::Larp;
        }
        return Layer::Victory;
    }();
    return detected;
}
bool underDarner() { return layer() == Layer::Darner; }
const char* layerName() {
    switch (layer()) {
        case Layer::Darner: return "darner";
        case Layer::Larp: return underMiniXS() ? "MiniXS (larp)" : underBandaid() ? "bandaid (larp)" : underNerr() ? "Nerr (larp)" : "larp (CNF)";
        case Layer::Vodka: return "Vodka";
        default: return "VIctory";
    }
}
std::string keyName(int vk) {
    for (const KeyName& k : kKeyNames) if (k.vk == vk) return k.name;
    return "";
}
int keyFromName(const std::string& name) {
    const std::string n = util::lower(util::trim(name));
    if (n.size() > 2 && n[0] == '0' && n[1] == 'x') {
        const int vk = int(strtol(n.c_str(), nullptr, 16));
        return keyName(vk).empty() ? 0 : vk;
    }
    for (const KeyName& k : kKeyNames) if (util::lower(k.name) == n) return k.vk;
    return 0;
}
bool reservedKey(int vk, std::string* who) {
    if (layer() == Layer::Vodka && vk >= VK_F5 && vk <= VK_F10) {
        static const char* const actions[] = {
            "Vodka's Force On-Foot toggle", "Vodka's cursor lock", "Vodka's first-person view",
            "Vodka's vehicle camera auto-center", "Vodka's performance HUD", "Vodka's settings menu",
        };
        if (who) *who = actions[vk - VK_F5];
        return true;
    }
    if (layer() == Layer::Vodka && (vk == VK_OEM_4 || vk == VK_OEM_6)) {  // 0.11.0: [ and ] can be hotkeys, not under Vodka
        if (who) *who = "Vodka's aim sensitivity";
        return true;
    }
    if (underDarner() && (vk == VK_F1 || vk == VK_F2 || vk == VK_F3 || vk == VK_F7 || vk == VK_F8)) {
        if (who) *who = vk == VK_F1 ? "darner's settings menu" : vk == VK_F2 ? "darner's what-limits-fps line"
                      : vk == VK_F3 ? "darner's stats panel" : vk == VK_F7 ? "darner's hard GPU flush" : "darner's soft GPU flush";
        return true;
    }
    if (layer() == Layer::Larp) {
        struct Taken { int vk; const char* who; };
        static const Taken kLarp[] = {
            {VK_F2, "the mouse release in GIMZZY's larp"}, {VK_F5, "larp's force on-foot toggle"},
            {VK_F6, "larp's mouse release"}, {VK_F7, "larp's first-person view"},
            {VK_F8, "larp's vehicle camera auto-center"}, {VK_F9, "larp's performance panel"},
            {VK_F10, "larp's settings menu"}, {0, nullptr}};
        static const Taken kNerr[] = {
            {VK_F1, "Nerr's settings"}, {VK_F2, "Nerr's FPS advisor"}, {VK_F3, "Nerr's performance panel"},
            {VK_F4, "Nerr's pipeline panel"}, {VK_F6, "larp's mouse release"}, {VK_F7, "Nerr's Menyoo"},
            {VK_F9, "Nerr's mouse release"}, {VK_F10, "larp's settings menu"}, {0, nullptr}};
        static const Taken kMiniXS[] = {
            {VK_F1, "MiniXS's settings menu"}, {VK_F3, "MiniXS's performance panel"},
            {VK_F5, "MiniXS's force on-foot toggle"}, {VK_F6, "MiniXS's mouse capture"},
            {VK_F7, "MiniXS's first-person view"}, {VK_F8, "MiniXS's vehicle camera auto-center"},
            {VK_F10, "MiniXS's settings menu"}, {VK_F12, "MiniXS's screenshot"}, {0, nullptr}};
        const Taken* t = underMiniXS() ? kMiniXS : underNerr() ? kNerr : kLarp;
        for (; t->vk; ++t)
            if (t->vk == vk) {
                if (who) *who = t->who;
                return true;
            }
    }
    // ViceHook's own keys (0.11.0): it takes their presses before any plugin sees them.
    if (vk > 0 && vk == vhKey(0)) {
        if (who) *who = "ViceHook's console";
        return true;
    }
    if (vk > 0 && vk == vhKey(1)) {
        if (who) *who = "ViceHook's plugin reload (Settings > Hotkeys > Reload Plugins)";
        return true;
    }
    return false;
}

// ViceHook's keys (0.11.0): ViceHook 0.3.3 (Kerosene 0.11.0's) exports getHookKey / setHookKey / requestPluginReload. An
// older ViceHook.dll, or another one, has ` and Insert for good.
namespace {
struct VhKeys {
    int (*get)(int) = nullptr;
    BOOL (*set)(int, int) = nullptr;
    void (*reload)() = nullptr;
};
const VhKeys& vhKeys() {
    static const VhKeys k = [] {
        VhKeys r;
        if (HMODULE vh = GetModuleHandleW(L"ViceHook.dll")) {
            r.get = reinterpret_cast<int (*)(int)>(reinterpret_cast<void*>(GetProcAddress(vh, "getHookKey")));
            r.set = reinterpret_cast<BOOL (*)(int, int)>(reinterpret_cast<void*>(GetProcAddress(vh, "setHookKey")));
            r.reload = reinterpret_cast<void (*)()>(reinterpret_cast<void*>(GetProcAddress(vh, "requestPluginReload")));
        }
        if (!r.get || !r.set) r.get = nullptr, r.set = nullptr;
        return r;
    }();
    return k;
}
}  // namespace
int vhKey(int which) {
    if (which < 0 || which > 1) return 0;
    if (const auto get = vhKeys().get) {
        const int vk = get(which);
        return vk > 0 && vk < 256 ? vk : 0;
    }
    return which == 0 ? VK_OEM_3 : VK_INSERT;
}
bool vhKeysChangeable() { return vhKeys().set != nullptr; }
bool vhSetKey(int which, int vk) {
    if (!vhKeys().set || which < 0 || which > 1) return false;
    if (vhKeys().set(which, vk) == FALSE) return false;
    if (vk && vk < 256 && g_swallowUp == vk) g_swallowUp = 0;  // ViceHook takes its release now: nothing left to swallow
    return true;
}
bool vhReloadable() { return vhKeys().reload != nullptr; }
bool vhReload() {
    if (!vhKeys().reload) return false;
    vhKeys().reload();
    return true;
}
// A key you picked that Kerosene keeps: one it can use, and not one the emulator has (it would do both).
static bool pickedKey(int vk) { return vk && !keyName(vk).empty() && !reservedKey(vk, nullptr); }
int autoHotkey(Hotkey h) {
    switch (layer()) {
        case Layer::Darner: return kAutoDarner[int(h)];
        case Layer::Larp: return (underMiniXS() ? kAutoMiniXS : underNerr() ? kAutoNerr : kAutoLarp)[int(h)];
        case Layer::Vodka: return kAutoVodka[int(h)];
        default: return kAutoVictory[int(h)];
    }
}
// The key in effect: the one you picked, else this emulator's automatic one, else (when a key you picked for
// another hotkey, or an automatic one before it, has that) the first spare nobody has. Two hotkeys never share a key.
int hotkey(Hotkey h) {
    if (h == Hotkey::ReloadPlugins) return vhKey(1);  // ViceHook's own key (Insert unless changed), 0 for none
    const int i = int(h);
    if (settings.keys[i] < 0) return 0;  // no key (0.11.0: Esc on its row)
    if (pickedKey(settings.keys[i])) return settings.keys[i];
    int used[int(Hotkey::Count)] = {}, n = 0;
    for (int j = 0; j < int(Hotkey::Count); ++j)
        if (j != i && j != int(Hotkey::ReloadPlugins) && pickedKey(settings.keys[j])) used[n++] = settings.keys[j];
    for (int j = 0; j < i; ++j)
        if (!pickedKey(settings.keys[j])) used[n++] = hotkey(Hotkey(j));
    const auto free = [&](int vk) {
        for (int k = 0; k < n; ++k) if (used[k] == vk) return false;
        return !reservedKey(vk, nullptr);
    };
    const int a = autoHotkey(h);
    if (!a || free(a)) return a;  // 0: no automatic key (Teleport to Waypoint, Undo Last Teleport, Auto Drive), none picked
    for (int vk : kSpare) if (free(vk)) return vk;
    return a;
}
const char* hotkeyLabel(Hotkey h) { return kHotkeyLabels[int(h)]; }
const char* hotkeyIniKey(Hotkey h) { return kHotkeyIni[int(h)]; }
void captureKey(std::function<void(int)> done) {
    g_captureAny = false;
    g_capturedMods = 0;
    g_captureDone = std::move(done);
    g_captured = -1;
    g_capFirst = 0;
    g_capLone = false;
    g_padSwallow |= g_padNow;  // the A that pressed the row isn't the first button of a combo
    g_captureSince = util::now();
    g_capturing = true;
}
bool capturingKey() { return g_capturing; }
void captureAnyKey(std::function<void(int)> done) {
    captureKey(std::move(done));
    g_captureAny = true;
}

// Keys a key binding can use (0.11.0): every hotkey key, plus W, A, S, D, Space, Tab and the numpad keys the menu doesn't
// use. Not the menu's own (arrows, Enter, Backspace, -, numpad 0 2 4 5 6 8), Esc (the game's pause menu; it clears a key
// being picked), the modifiers, or ViceHook's console key (`).
std::string bindKeyName(int vk) {
    std::string n = keyName(vk);
    if (!n.empty()) return n;
    switch (vk) {
    case 'W': return "W";
    case 'A': return "A";
    case 'S': return "S";
    case 'D': return "D";
    case VK_SPACE: return "Space";
    case VK_TAB: return "Tab";
    case VK_NUMPAD1: return "Num 1";
    case VK_NUMPAD3: return "Num 3";
    case VK_NUMPAD7: return "Num 7";
    }
    return "";
}
int bindKeyFromName(const std::string& name) {
    const std::string n = util::lower(util::trim(name));
    if (n.empty()) return 0;
    if (n.size() > 2 && n[0] == '0' && n[1] == 'x') {
        const int vk = int(strtol(n.c_str(), nullptr, 16));
        return bindKeyName(vk).empty() ? 0 : vk;
    }
    for (int vk = 1; vk < 256; ++vk) {
        const std::string k = bindKeyName(vk);
        if (!k.empty() && util::lower(k) == n) return vk;
    }
    return 0;
}

void pickRow(std::function<void(int, int)> done) { g_rowPick = std::move(done); }
bool pickingRow() { return bool(g_rowPick); }
void cancelPick() { g_rowPick = nullptr; }

// ---- pad combos (0.11.0) ----
namespace {
struct PadButton { WORD bit; const char* ini; const char* xbox; const char* ps; const char* nin; };
// In the order a combo is named: the button you hold first (shoulders, triggers), then the one you press. Nintendo
// labels by position, as the menu's own (the bottom button is B there, as A is on Xbox).
const PadButton kPadButtons[] = {
    {0x0100, "LB", "LB", "L1", "L"},       {0x0200, "RB", "RB", "R1", "R"},       {kPadLT, "LT", "LT", "L2", "ZL"},
    {kPadRT, "RT", "RT", "R2", "ZR"},       {0x0040, "LS", "LS", "L3", "L Stick"}, {0x0080, "RS", "RS", "R3", "R Stick"},
    {0x0020, "View", "View", "Share", "-"}, {0x0010, "Menu", "Menu", "Options", "+"},
    {0x1000, "A", "A", "Cross", "B"},       {0x2000, "B", "B", "Circle", "A"},     {0x4000, "X", "X", "Square", "Y"},
    {0x8000, "Y", "Y", "Triangle", "X"},    {0x0001, "Up", "Up", "Up", "Up"},      {0x0002, "Down", "Down", "Down", "Down"},
    {0x0004, "Left", "Left", "Left", "Left"}, {0x0008, "Right", "Right", "Right", "Right"},
};
int bitCount(int m) { int n = 0; for (; m; m &= m - 1) ++n; return n; }
bool validCombo(int c) { return c > 0 && c <= 0xFFFF && bitCount(c) == 2; }
bool comboPressed(int c) {
    const WORD live = WORD(g_padNow & ~g_padSwallow);
    return validCombo(c) && (live & c) == c && (g_padPrev & c) != c;
}
}  // namespace
int padCombo(Hotkey h) {
    const int c = settings.pads[int(h)];
    if (validCombo(c)) return c;
    return h == Hotkey::Menu ? kMenuPadAuto : 0;
}
std::string padComboName(int combo, bool forIni) {
    if (!validCombo(combo)) return std::string();
    const int fam = util::padFamily();
    std::string out;
    for (const PadButton& b : kPadButtons) {
        if (!(combo & b.bit)) continue;
        if (!out.empty()) out += forIni ? "+" : " + ";
        out += forIni ? b.ini : fam == 1 ? b.ps : fam == 2 ? b.nin : b.xbox;
    }
    return out;
}
std::string padButtonName(int bit) {  // 0.12.0: one button, in the labels of the pad in use ("A", "Cross", "RB")
    const int fam = util::padFamily();
    for (const PadButton& b : kPadButtons)
        if (b.bit == bit) return fam == 1 ? b.ps : fam == 2 ? b.nin : b.xbox;
    return std::string();
}
int padComboFromName(const std::string& s) {
    int c = 0;
    size_t at = 0;
    const std::string n = util::lower(util::trim(s));
    while (at <= n.size()) {
        size_t plus = n.find('+', at);
        if (plus == std::string::npos) plus = n.size();
        const std::string part = util::trim(n.substr(at, plus - at));
        int bit = 0;
        for (const PadButton& b : kPadButtons) if (util::lower(b.ini) == part) bit = b.bit;
        if (!bit || (c & bit)) return 0;
        c |= bit;
        at = plus + 1;
    }
    return validCombo(c) ? c : 0;
}
bool reservedPad(int combo, std::string* who) {
    if (combo == (0x0200 | 0x0008)) {  // RB + d-pad right
        if (who) *who = "ViceMenu's menu";
        return true;
    }
    return false;
}
bool captureLonePad() { return g_capturing && g_capLone; }
bool padComboHeld(int combo) { return validCombo(combo) && (WORD(g_padNow & ~g_padSwallow) & combo) == combo; }
bool padComboPressed(int combo) { return !textInputActive() && !g_capturing && comboPressed(combo); }
// A hotkey's key, or its pad combo, went down this frame. A combo with a button the open menu moves with (the d-pad, A,
// B) waits until the menu is closed, so it never moves the menu as well.
bool hotkeyPressed(Hotkey h) {
    if (textInputActive() || g_capturing) return false;
    if (h != Hotkey::ReloadPlugins && keyPressed(hotkey(h))) return true;  // ViceHook runs its own reload key
    const int c = padCombo(h);
    if (!c || (isOpen() && (c & kPadNav))) return false;
    return comboPressed(c);
}

// Keyboard handler (script thread). While a key is being captured, key presses go to the capture, not the menu.
void onKeyboard(DWORD key, WORD, BYTE, BOOL, BOOL alt, BOOL wasDown, BOOL isUp) {
    if (key >= 256) return;
    if (g_capturing && !isUp) {
        if (isPadKey(int(key)) || isModifier(int(key))) {  // pad buttons: held, for a combo (when only this handler sees
            g_down[key] = true;                          // the pad), never a press; Ctrl / Alt / Shift: held for Alt+E
            return;
        }
        if (wasDown || g_captured >= 0) return;  // auto-repeat (the Enter that started it); one key per capture
        // Esc: no key (0.11.0; it's the game's pause menu, so it's kept from the game until it's let go). Backspace,
        // - or Num 0 (the menu's Back keys): cancelled, nothing changes.
        if (key == VK_ESCAPE) {
            g_captured = kCaptureClear;
            g_swallowUp = int(key);
            g_down[key] = true;
        } else if (key == VK_BACK || key == VK_OEM_MINUS || key == VK_NUMPAD0) {
            g_captured = 0;
            g_swallowUp = int(key);
        } else if (!(g_captureAny ? bindKeyName(int(key)) : keyName(int(key))).empty()) {
            g_captured = int(key), g_swallowUp = int(key);
            g_capturedMods = g_captureAny ? modsFrom(alt) : 0;
        }
        return;  // a key that can't be a hotkey: keep waiting, and don't let it move the menu
    }
    if (isUp && int(key) == g_swallowUp) {
        g_swallowUp = 0;
        g_down[key] = false;
        return;
    }
    g_down[key] = !isUp;
    if (!isUp) {
        if (isPadKey(int(key))) {
            const DWORD t = GetTickCount();
            if (t - g_pollPressAt[key] < 300) return;  // the poll already counted this press
            g_handlerPressAt[key] = t;
        }
        ++g_presses[key];
        g_pressMods[key] = modsFrom(alt);
        g_usingPad = isPadKey(int(key));
    }
}

// UI fiber, each frame: finish a capture.
static void captureTick(double now) {
    if (!g_capturing) return;
    // The pad: hold one button and press another. A single button let go on its own isn't a hotkey (B: cancel).
    if (g_captured < 0) {
        const WORD live = WORD(g_padNow & ~g_padSwallow), fresh = WORD(live & ~g_padPrev);
        auto lowest = [](WORD m) { return WORD(m & (~m + 1)); };
        if (!g_capFirst && fresh) {
            g_capFirst = lowest(fresh);
            const WORD more = WORD(fresh & ~g_capFirst);
            if (more) g_captured = kPadCaptured | g_capFirst | lowest(more);  // two pressed at once
        } else if (g_capFirst && (live & g_capFirst) && (fresh & ~g_capFirst)) {
            g_captured = kPadCaptured | g_capFirst | lowest(WORD(fresh & ~g_capFirst));
        } else if (g_capFirst && !(live & g_capFirst)) {
            if (g_capFirst == 0x2000 && !live) g_captured = 0;  // B alone: cancel
            else g_capLone = true;
            g_capFirst = 0;
        }
    }
    int got = g_captured;
    if (got < 0 && now - g_captureSince > 10.0) got = 0;  // nothing pressed: give up
    if (got < 0) return;
    g_capturing = false;
    g_captured = -1;
    g_capFirst = 0;
    g_capLone = false;
    g_padSwallow |= g_padNow;  // the buttons of the combo (or the B) don't reach the menu as they're let go
    if (got == kCaptureClear) g_keepAllUntil = now + 0.5;  // Esc: kept from the game (its pause menu) a moment longer
    auto done = std::move(g_captureDone);
    g_captureDone = nullptr;
    if (done) done(got);
}

bool keyDown(int vk) { return vk > 0 && vk < 256 && g_down[vk]; }
bool keyPressed(int vk) { return vk > 0 && vk < 256 && g_pressedNow[vk]; }
int keyMods(int vk) { return vk > 0 && vk < 256 ? g_pressMods[vk] : 0; }
int modsNow() { return modsFrom(FALSE); }
int capturedMods() { return g_capturedMods; }
std::string modsName(int mods) {
    std::string s;
    if (mods & kModCtrl) s += "Ctrl+";
    if (mods & kModAlt) s += "Alt+";
    if (mods & kModShift) s += "Shift+";
    return s;
}

// The pad, read directly every frame as well (0.9.2). ViceHook only passes pad buttons to the keyboard handler while
// the window it picked as the game's has focus; under some larp builds in full screen that check fails (reported:
// the pad wouldn't open the menu), so the buttons the menu uses are also taken from getPadState / XInput here.
// Both routes set the same keys, so a press seen by both is still one press. Only while a window of this process
// is in front, so a pad never works the menu from behind another program; or (0.11.0, with a ViceHook that has
// gameInView) while another program is in front but the game is in plain view, nothing of that program over it:
// Discord on the other monitor. ViceHook keeps the menu shown then. The keyboard still needs the game in front: keys
// are typed into the program in front.
static bool gameInFront() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    return fg && pid == GetCurrentProcessId();
}
static bool padReachesMenu() {
    if (gameInFront()) return true;
    using InView = BOOL (*)();
    static const InView inView = [] {
        HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
        return vh ? reinterpret_cast<InView>(reinterpret_cast<void*>(GetProcAddress(vh, "gameInView"))) : nullptr;
    }();
    return inView && inView() != FALSE;
}

// Every button of every pad (0.11.0, for pad combos): util::padState (XInput, the layer's SDL through ViceHook, HID
// pads), the triggers as LT / RT (on past half way, off under a quarter, so a resting finger doesn't flicker), and,
// when padState has no pad at all, the pad buttons ViceHook passed to the keyboard handler.
static WORD padBits(const util::Pad& pad, bool any) {
    static bool lt = false, rt = false;
    lt = pad.leftTrigger > (lt ? 64 : 128);
    rt = pad.rightTrigger > (rt ? 64 : 128);
    WORD b = WORD((any ? pad.buttons : 0) & ~(kPadLT | kPadRT));
    if (lt) b |= kPadLT;
    if (rt) b |= kPadRT;
    if (!any) {
        static const struct { int vk; WORD bit; } kKeys[] = {
            {VK_GAMEPAD_A, 0x1000}, {VK_GAMEPAD_B, 0x2000}, {VK_GAMEPAD_X, 0x4000}, {VK_GAMEPAD_Y, 0x8000},
            {VK_GAMEPAD_LEFT_SHOULDER, 0x0100}, {VK_GAMEPAD_RIGHT_SHOULDER, 0x0200}, {VK_GAMEPAD_LEFT_TRIGGER, kPadLT},
            {VK_GAMEPAD_RIGHT_TRIGGER, kPadRT}, {VK_GAMEPAD_DPAD_UP, 0x0001}, {VK_GAMEPAD_DPAD_DOWN, 0x0002},
            {VK_GAMEPAD_DPAD_LEFT, 0x0004}, {VK_GAMEPAD_DPAD_RIGHT, 0x0008}, {VK_GAMEPAD_MENU, 0x0010},
            {VK_GAMEPAD_VIEW, 0x0020}, {VK_GAMEPAD_LEFT_THUMBSTICK_BUTTON, 0x0040}, {VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON, 0x0080}};
        for (const auto& k : kKeys) if (g_down[k.vk]) b |= k.bit;
    }
    return b;
}

static void pollPad() {
    static const struct { WORD bit; int vk; } kMap[] = {
        {0x0001, VK_GAMEPAD_DPAD_UP}, {0x0002, VK_GAMEPAD_DPAD_DOWN}, {0x0004, VK_GAMEPAD_DPAD_LEFT},
        {0x0008, VK_GAMEPAD_DPAD_RIGHT}, {0x0100, VK_GAMEPAD_LEFT_SHOULDER}, {0x0200, VK_GAMEPAD_RIGHT_SHOULDER},
        {0x1000, VK_GAMEPAD_A},
        {0x2000, VK_GAMEPAD_B},
    };
    static WORD s_last = 0;
    util::Pad pad{};
    const bool front = padReachesMenu();
    const bool any = util::padState(&pad) && front;
    g_padPrev = g_padNow;
    g_padNow = front ? padBits(pad, any) : 0;
    g_padSwallow &= g_padNow;  // a swallowed button counts again once it's been let go
    const WORD now = (any && !g_capturing) ? WORD(pad.buttons & ~g_padSwallow) : 0;
    for (const auto& m : kMap) {
        const bool was = (s_last & m.bit) != 0, is = (now & m.bit) != 0;
        if (is && !was) {
            g_down[m.vk] = true;
            const DWORD t = GetTickCount();
            if (t - g_handlerPressAt[m.vk] >= 300) {  // not already counted by the handler: one press, one step
                ++g_presses[m.vk];
                g_usingPad = true;
                g_pollPressAt[m.vk] = t;
            }
        } else if (!is && was) g_down[m.vk] = false;
    }
    s_last = now;
}

// ViceHook's overlay window ("ViceHookOverlay", this process), kept once found and checked with IsWindow; while there is
// none, looked for at most once a second (0.11.1: both callers listed every window on the desktop, one of them every frame).
static HWND overlayWindow(double now) {
    static HWND s_found = nullptr;
    static double s_lookedAt = -1e9;
    if (s_found && IsWindow(s_found)) return s_found;
    s_found = nullptr;
    if (now - s_lookedAt < 1.0) return nullptr;
    s_lookedAt = now;
    struct Find { HWND hwnd; } f{nullptr};
    EnumWindows([](HWND h, LPARAM p) -> BOOL {
        DWORD wp = 0;
        GetWindowThreadProcessId(h, &wp);
        wchar_t cls[32] = {};
        if (wp == GetCurrentProcessId() && GetClassNameW(h, cls, 32) && wcscmp(cls, L"ViceHookOverlay") == 0) {
            reinterpret_cast<Find*>(p)->hwnd = h;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&f));
    return s_found = f.hwnd;
}

// Full-screen check (0.9.2). ViceHook draws the menu in its own see-through window ("ViceHookOverlay") laid over the
// game window. Before the ViceHook build shipped with 0.10.0 it picked that window once at start and showed the menu
// only while it was in front, so under larp's full screen (a borderless window) the menu could stay hidden; the new
// build covers whichever game window is in front and logs it ("overlay: ..." lines). If the menu is open, the game is
// in front, and the overlay still isn't showing, say why in the log (once per open): which window was in front,
// whether it fills the screen, and which window the overlay covers.
static void overlayWatch(double now, bool open) {
    static double s_hiddenSince = 0;
    static bool s_logged = false;
    if (!open) { s_hiddenSince = 0; s_logged = false; return; }
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (!fg || pid != GetCurrentProcessId()) { s_hiddenSince = 0; return; }
    // The overlay's window, kept once found (0.11.1: every window on the desktop was listed every frame the menu was open,
    // on the game's script thread): looked for again at most once a second while it isn't there.
    struct Find { HWND hwnd; } f{overlayWindow(now)};
    if (f.hwnd && IsWindowVisible(f.hwnd)) { s_hiddenSince = 0; return; }
    if (!s_hiddenSince) s_hiddenSince = now;
    if (s_logged || now - s_hiddenSince < 2.0) return;
    s_logged = true;
    RECT wr{}, mr{};
    GetWindowRect(fg, &wr);
    MONITORINFO mi{sizeof mi};
    if (GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi)) mr = mi.rcMonitor;
    wchar_t cls[64] = {};
    GetClassNameW(fg, cls, 64);
    const bool fills = wr.left <= mr.left && wr.top <= mr.top && wr.right >= mr.right && wr.bottom >= mr.bottom;
    HWND owner = f.hwnd ? GetWindow(f.hwnd, GW_OWNER) : nullptr;
    util::log("menu open but ViceHook's overlay isn't showing: game window %p (class %ls, %ldx%ld%s, style 0x%08lX), "
              "overlay %s, drawn over window %p%s. Use the ViceHook.dll from the latest Kerosene download (its log has "
              "an \"overlay: ready\" line); with it, the overlay: lines above say why the menu is hidden.",
              (void*)fg, cls, wr.right - wr.left, wr.bottom - wr.top, fills ? ", fills the screen" : "",
              (unsigned long)GetWindowLongW(fg, GWL_STYLE), f.hwnd ? "exists" : "not created", (void*)owner,
              owner && owner != fg ? " (not the window in front: ViceHook picked another window)" : "");
}

static void updateInput(double now) {
    overlayWatch(now, isOpen());
    pollPad();
    for (int k = 0; k < 256; ++k) {
        g_pressedNow[k] = g_presses[k] > 0;
        g_presses[k] = 0;
    }
    const bool rb = g_down[VK_GAMEPAD_RIGHT_SHOULDER];
    // RB is also the menu chord (RB + d-pad left), so RB alone is "next tab" only when it's let go without the d-pad.
    static bool s_rbWas = false, s_rbChord = false;
    bool rbTap = false;
    if (rb && (g_down[VK_GAMEPAD_DPAD_LEFT] || g_down[VK_GAMEPAD_DPAD_RIGHT])) s_rbChord = true;
    if (!rb && s_rbWas) { rbTap = !s_rbChord; s_rbChord = false; }
    s_rbWas = rb;
    // The menu's pad combo (RB + d-pad left until you pick another): while its other button is held, a menu button in
    // it is the combo, not a step (RB + Left closes the menu without moving a value first).
    const int menuPad = padCombo(Hotkey::Menu);
    const WORD livePad = WORD(g_padNow & ~g_padSwallow);
    auto navPad = [&](int vk, WORD bit) -> std::pair<bool, bool> {
        if ((menuPad & bit) && (livePad & (menuPad & ~bit))) return {false, false};
        return {g_down[vk], g_pressedNow[vk]};
    };
    auto raw = [&](int b) -> std::pair<bool, bool> {  // {held, pressed this frame}
        auto any = [&](std::initializer_list<int> vks, int padVk = 0, WORD padBit = 0) {
            bool h = false, p = false;
            for (int vk : vks) { h = h || g_down[vk]; p = p || g_pressedNow[vk]; }
            const auto pd = navPad(padVk, padBit);
            return std::make_pair(h || pd.first, p || pd.second);
        };
        switch (b) {
        case B_UP:     return any({VK_UP, VK_NUMPAD8}, VK_GAMEPAD_DPAD_UP, 0x0001);
        case B_DOWN:   return any({VK_DOWN, VK_NUMPAD2}, VK_GAMEPAD_DPAD_DOWN, 0x0002);
        case B_LEFT:   return any({VK_LEFT, VK_NUMPAD4}, VK_GAMEPAD_DPAD_LEFT, 0x0004);
        case B_RIGHT:  return any({VK_RIGHT, VK_NUMPAD6}, VK_GAMEPAD_DPAD_RIGHT, 0x0008);
        case B_SELECT: return any({VK_RETURN, VK_NUMPAD5}, VK_GAMEPAD_A, 0x1000);
        // Back: Backspace, Num 0 or - (0.11.0: builds with MFG Unlocker use Backspace for their own key).
        case B_BACK:   return any({VK_BACK, VK_NUMPAD0, VK_OEM_MINUS}, VK_GAMEPAD_B, 0x2000);
        case B_TOGGLE: {
            // The menu hotkey, or its pad combo (RB + d-pad LEFT unless you picked another; ViceMenu uses RB + d-pad right).
            const bool pad = !g_capturing && padComboHeld(menuPad);
            const bool padP = !g_capturing && comboPressed(menuPad);
            const int key = hotkey(Hotkey::Menu);
            const bool kb = !textInputActive();  // a letter or digit menu key while you type a name is text, not the menu
            return {(kb && g_down[key]) || pad, (kb && g_pressedNow[key]) || padP};
        }
        case B_TABL:   return any({'Q', VK_GAMEPAD_LEFT_SHOULDER});
        case B_TABR: {
            auto r = any({'E'});
            return {r.first, r.second || rbTap};
        }
        }
        return {false, false};
    };
    for (int b = 0; b < B_COUNT; ++b) {
        auto [held, pressed] = raw(b);
        BtnState& s = g_btn[b];
        s.pressed = pressed;
        s.fired = false;
        if (pressed) {
            s.downAt = now;
            s.nextAt = now + kRepeatDelay;
            s.fired = true;
        } else if (held && s.down && now >= s.nextAt) {
            s.nextAt = now + ((now - s.downAt) > kFastAfter ? kRepeatFast : kRepeatRate);
            s.fired = true;  // one step per frame at most: holding never skips a row
        }
        s.down = held;
    }
}

static bool anyMenuKeyHeld() {
    for (const BtnState& s : g_btn)
        if (s.down) return true;
    return false;
}

// ---------------------------------------------------------------------------------------------
//  Text entry
// ---------------------------------------------------------------------------------------------
namespace {
struct TextEntry {
    bool active = false;
    std::string prompt, value;
    std::function<void(const std::string&)> done;
    Suggest suggest;       // live results (none: a name is being typed)
    Suggestions live;      // for what's typed now
    int sel = 0, top = 0;  // the picked row (live.rows.size(): the last one, the text itself) and the first row shown
    bool listing() const { return suggest && !util::trim(value).empty(); }
    int rows() const { return int(live.rows.size()) + (live.typed.empty() ? 0 : 1); }
} g_text;
constexpr int kLiveRows = 7;

void textSuggest() {  // the text changed
    g_text.sel = g_text.top = 0;
    g_text.live = g_text.listing() ? g_text.suggest(util::trim(g_text.value)) : Suggestions{};
}

char charFor(int vk, bool shift) {
    if (vk >= 'A' && vk <= 'Z') return shift ? char(vk) : char(vk + 32);
    if (vk >= '0' && vk <= '9' && !shift) return char(vk);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return char('0' + vk - VK_NUMPAD0);
    switch (vk) {
    case VK_SPACE: return ' ';
    case VK_OEM_MINUS: return shift ? '_' : '-';
    case VK_SUBTRACT: return '-';
    case VK_OEM_PERIOD: case VK_DECIMAL: return '.';
    case VK_OEM_COMMA: return ',';
    case '1': return '!';
    case '9': return '(';
    case '0': return ')';
    case '3': return '#';
    }
    return 0;
}

constexpr size_t kTextMax = 40;  // characters a text box takes (typed or pasted)

// The clipboard's text for a text box: its first line, printable ASCII only (what typing gives; the box removes one byte
// per Backspace), spaces at the ends trimmed. Empty when the clipboard has no text.
std::string clipboardLine() {
    std::string out;
#ifdef _WIN32
    if (!OpenClipboard(nullptr)) return out;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (const wchar_t* w = static_cast<const wchar_t*>(GlobalLock(h))) {
            for (size_t i = 0; w[i] && w[i] != L'\r' && w[i] != L'\n' && i < 4096; ++i)
                if (w[i] == L'\t') out += ' ';
                else if (w[i] >= 32 && w[i] < 127) out += char(w[i]);
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
#endif
    return util::trim(out);
}

void textInputFrame() {
    if (!g_text.active) return;
    const bool shift = g_down[VK_SHIFT] || g_down[VK_LSHIFT] || g_down[VK_RSHIFT];
    const std::string before = g_text.value;
    const bool ctrl = g_down[VK_CONTROL] || g_down[VK_LCONTROL] || g_down[VK_RCONTROL];
    for (int vk = 1; vk < 256; ++vk) {
        if (!g_pressedNow[vk]) continue;
        if (vk == VK_RETURN || vk == VK_GAMEPAD_A) {
            if (g_text.value != before) textSuggest();  // a letter and Enter in one frame
            if (g_text.listing() && !g_text.rows()) return;  // nothing to pick: keep typing
            g_text.active = false;
            std::string v = util::trim(g_text.value);
            auto cb = std::move(g_text.done);
            if (g_text.listing() && g_text.sel < int(g_text.live.rows.size())) cb = [run = g_text.live.rows[size_t(g_text.sel)].run](const std::string&) { run(); };
            g_text.suggest = nullptr;
            g_text.live = Suggestions{};
            if (cb) cb(v);
            return;
        }
        if (vk == VK_UP || vk == VK_DOWN || vk == VK_GAMEPAD_DPAD_UP || vk == VK_GAMEPAD_DPAD_DOWN) {
            if (const int n = g_text.rows()) g_text.sel = (g_text.sel + (vk == VK_UP || vk == VK_GAMEPAD_DPAD_UP ? n - 1 : 1)) % n;
            continue;
        }
        if (vk == VK_ESCAPE || vk == VK_GAMEPAD_B) {
            g_text.active = false;
            return;
        }
        if (vk == VK_BACK) {
            if (!g_text.value.empty()) g_text.value.pop_back();
            continue;
        }
        if (ctrl) {  // Ctrl+V pastes; other Ctrl+letters type nothing (Ctrl+A isn't an "a")
            if (vk == 'V') {
                const std::string clip = clipboardLine();
                const size_t room = kTextMax > g_text.value.size() ? kTextMax - g_text.value.size() : 0;
                g_text.value += clip.substr(0, room);
                if (clip.size() > room) util::notify("Pasted text cut to %d characters", int(kTextMax));
            }
            continue;
        }
        char c = charFor(vk, shift);
        if (c && g_text.value.size() < kTextMax) g_text.value += c;
    }
    if (g_text.value != before) textSuggest();
    const int n = int(g_text.live.rows.size());
    if (g_text.sel < n) g_text.top = std::max(g_text.sel - kLiveRows + 1, std::min(g_text.top, g_text.sel));
    g_text.top = std::max(0, std::min(g_text.top, n - kLiveRows));
}
}  // namespace

void textInput(const std::string& prompt, const std::string& initial, std::function<void(const std::string&)> done, Suggest suggest) {
    g_text.active = true;
    g_text.prompt = i18n::tr(prompt);
    g_text.value = initial;
    g_text.done = std::move(done);
    g_text.suggest = std::move(suggest);
    textSuggest();
}
bool textInputActive() { return g_text.active; }

// ---------------------------------------------------------------------------------------------
//  Drawing primitives
// ---------------------------------------------------------------------------------------------
namespace {
float g_winW = 1920.f, g_winH = 1080.f, g_alpha = 1.f;

void updateWindowMetrics() {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (!fg || pid != GetCurrentProcessId()) return;
    RECT rc;
    if (GetClientRect(fg, &rc)) {
        float w = float(rc.right - rc.left), h = float(rc.bottom - rc.top);
        if (w > 64.f && h > 64.f) { g_winW = w; g_winH = h; }
    }
}
uint32_t Faded(uint32_t c) {
    uint32_t a = uint32_t(float(c & 0xFFu) * g_alpha + 0.5f);
    return (c & 0xFFFFFF00u) | std::min(a, 255u);
}
float SnapX(float x) { return std::round(x * g_winW) / g_winW; }
float SnapY(float y) { return std::round(y * g_winH) / g_winH; }
}  // namespace

float PX(float px) { return px / g_winW; }
float PY(float py) { return py / g_winH; }
float winAspect() { return g_winW / g_winH; }

namespace {
bool g_drew = false;  // rect or text drew this frame (wine::frame: Gamescope, #38)
}
bool takeDrew() {
    const bool d = g_drew;
    g_drew = false;
    return d;
}

void rect(float x, float y, float w, float h, uint32_t c) {
    c = Faded(c);
    if ((c & 0xFFu) == 0) return;
    g_drew = true;
    float x0 = SnapX(x), y0 = SnapY(y), x1 = SnapX(x + w), y1 = SnapY(y + h);
    if (x1 <= x0) x1 = x0 + PX(1);
    if (y1 <= y0) y1 = y0 + PY(1);
    drawRect(x0, y0, x1 - x0, y1 - y0, c);
}

void text(const std::string& s, float x, float cy, float size, uint32_t c, int align) {
    c = Faded(c);
    if ((c & 0xFFu) == 0 || s.empty()) return;
    g_drew = true;
    drawText(s.c_str(), x, cy - size * (th::CapCentre - settings.textNudge), size, c, align);
}

namespace {
// Pricedown only has Latin glyphs.  UTF-8 text is rendered by ViceHook's normal
// font instead, so translated headings remain visible when a non-English locale
// is selected (and this also handles future locales without special casing them).
bool hasNonAscii(const std::string& s) {
    for (unsigned char c : s)
        if (c >= 0x80) return true;
    return false;
}

void textShadow(const std::string& s, float x, float cy, float size, uint32_t c, int align) {
    text(s, x + PX(1), cy + PY(1), size, th::Shadow, align);
    text(s, x, cy, size, c, align);
}
// Bands a gradient needs: one per ~3 levels of the largest channel change (a flat colour is one rect).
int gradSteps(uint32_t a, uint32_t b, int px, int cap) {
    int d = 0;
    for (int sh = 0; sh < 32; sh += 8) d = std::max(d, std::abs(int((a >> sh) & 0xFF) - int((b >> sh) & 0xFF)));
    return std::max(1, std::min({px, cap, (d + 2) / 3}));
}
void vgrad(float x, float y, float w, float h, uint32_t top, uint32_t bot) {
    int p0 = int(std::round(y * g_winH)), p1 = int(std::round((y + h) * g_winH));
    int rows = std::max(1, p1 - p0), steps = gradSteps(top, bot, rows, 32);
    for (int i = 0; i < steps; ++i) {
        int a = p0 + rows * i / steps, b = p0 + rows * (i + 1) / steps;
        rect(x, a / g_winH, w, (b - a) / g_winH, LerpColor(top, bot, (i + 0.5f) / steps));
    }
}
void hgrad(float x, float y, float w, float h, uint32_t l, uint32_t r) {
    int p0 = int(std::round(x * g_winW)), p1 = int(std::round((x + w) * g_winW));
    int cols = std::max(1, p1 - p0), steps = gradSteps(l, r, cols, 40);
    for (int i = 0; i < steps; ++i) {
        int a = p0 + cols * i / steps, b = p0 + cols * (i + 1) / steps;
        rect(a / g_winW, y, (b - a) / g_winW, h, LerpColor(l, r, (i + 0.5f) / steps));
    }
}
// Text widths (0.11.0): each character's own advance in the overlay's font, Segoe UI Semibold, in em. ASCII from
// Selawik (Microsoft's open font made to Segoe UI's metrics; Semibold two thirds of the way from Regular to Bold),
// checked against the game's own rendering: every row label of the Player page came out at 24.7-25.4 px per em, within
// 1.5%. The single average used before (0.56 em) put a NEW dot on the last letter of "Movement" (10% short) and far
// after "Health & Abilities" (24% long), and wrapped descriptions a fifth early.
const float kAdvance[95] = {
    0.275f, 0.313f, 0.459f, 0.592f, 0.563f, 0.851f, 0.833f, 0.272f, 0.347f, 0.347f, 0.442f, 0.699f,
    0.253f, 0.403f, 0.253f, 0.425f, 0.563f, 0.563f, 0.563f, 0.563f, 0.563f, 0.563f, 0.563f, 0.563f,
    0.563f, 0.563f, 0.253f, 0.253f, 0.699f, 0.699f, 0.699f, 0.441f, 0.954f, 0.684f, 0.618f, 0.622f,
    0.725f, 0.523f, 0.509f, 0.703f, 0.747f, 0.300f, 0.416f, 0.626f, 0.498f, 0.937f, 0.776f, 0.757f,
    0.596f, 0.757f, 0.635f, 0.551f, 0.565f, 0.711f, 0.652f, 0.981f, 0.633f, 0.589f, 0.595f, 0.347f,
    0.417f, 0.347f, 0.699f, 0.415f, 0.299f, 0.528f, 0.609f, 0.474f, 0.609f, 0.535f, 0.360f, 0.609f,
    0.590f, 0.270f, 0.270f, 0.538f, 0.270f, 0.898f, 0.592f, 0.603f, 0.609f, 0.609f, 0.381f, 0.435f,
    0.372f, 0.592f, 0.521f, 0.772f, 0.521f, 0.520f, 0.470f, 0.347f, 0.297f, 0.347f, 0.699f,
};
// Next code point of s from i (advances i); a broken sequence is its first byte.
uint32_t nextCp(const std::string& s, size_t& i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    uint32_t cp = c;
    size_t n = 1;
    if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) { cp = (c & 0x1F) << 6 | (static_cast<unsigned char>(s[i + 1]) & 0x3F); n = 2; }
    else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
        cp = (c & 0x0F) << 12 | (static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6 |
             (static_cast<unsigned char>(s[i + 2]) & 0x3F); n = 3;
    } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
        cp = (c & 0x07) << 18 | (static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12 |
             (static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6 | (static_cast<unsigned char>(s[i + 3]) & 0x3F); n = 4;
    }
    i += n;
    return cp;
}
bool wideCp(uint32_t cp) { return cp >= 0x1100 && (cp <= 0x115F || cp >= 0x2E80); }  // CJK, Hangul, fullwidth: 1 em
float advanceEm(uint32_t cp) {
    if (cp >= 32 && cp <= 126) return kAdvance[cp - 32];
    if (wideCp(cp)) return 1.0f;
    switch (cp) {
        case 0x2026: return 0.852f;  // ...
        case 0x2014: return 1.0f;
        case 0x2013: return 0.5f;
        case 0x203A: case 0x2039: return 0.335f;
        case 0x00B0: return 0.379f;
        case 0x00A0: return 0.275f;
        default: return 0.567f;     // the average of Latin-1 and Latin Extended-A
    }
}
float emWidth(const std::string& s) {
    float em = 0.f;
    for (size_t i = 0; i < s.size();) em += advanceEm(nextCp(s, i));
    return em;
}
float utf8Units(const std::string& s) {  // 2 for a wide (CJK) character, else 1: where a line may break
    float units = 0.f;
    for (size_t i = 0; i < s.size();) units += wideCp(nextCp(s, i)) ? 2.f : 1.f;
    return units;
}
// 2% over the font's advances: the ink of a last letter and ClearType can reach a little past its advance.
float estW(const std::string& s, float size) { return emWidth(s) * 1.02f * size * (g_winH / g_winW); }
std::string fit(const std::string& s, float maxW, float size) {
    if (estW(s, size) <= maxW) return s;
    const float perEm = 1.02f * size * (g_winH / g_winW);
    const float room = std::max(0.f, maxW - estW("...", size));
    float used = 0.f;
    size_t end = 0;
    for (size_t i = 0; i < s.size();) {
        const float w = advanceEm(nextCp(s, i)) * perEm;
        if (used + w > room) break;
        used += w;
        end = i;
    }
    return end ? s.substr(0, end) + "..." : std::string("...");
}
// Breaks at spaces, and between the characters of wide (CJK) text, which has no spaces; a run of narrow text too
// long for a line on its own (a long word, a path) is cut by character instead of ending in "...".
std::vector<std::string> wrap(const std::string& s, float maxW, float size, size_t maxLines) {
    std::vector<std::string> lines;
    std::string cur;
    bool overflow = false;
    auto u8len = [](unsigned char c) -> size_t { return (c & 0x80) == 0 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4; };
    // One piece onto the current line, or a new line; false once maxLines are full (the rest is dropped).
    auto place = [&](const std::string& piece, bool space) {
        if (overflow) return false;
        const std::string trial = cur.empty() ? piece : cur + (space ? " " : "") + piece;
        if (cur.empty() || estW(trial, size) <= maxW) { cur = trial; return true; }
        lines.push_back(cur);
        cur = piece;
        if (lines.size() == maxLines) overflow = true;
        return !overflow;
    };
    auto placeRun = [&](const std::string& run, bool space) {  // narrow text: whole if it fits a line, else by character
        if (estW(run, size) <= maxW) return place(run, space);
        for (size_t i = 0; i < run.size();) {
            const size_t n = std::min(u8len(static_cast<unsigned char>(run[i])), run.size() - i);
            if (!place(run.substr(i, n), space && i == 0)) return false;
            i += n;
        }
        return true;
    };
    for (const std::string& w : util::split(s, ' ')) {
        if (w.empty()) continue;
        bool space = true;  // a space before this word's first piece
        std::string run;
        for (size_t i = 0; i < w.size() && !overflow;) {
            const size_t n = std::min(u8len(static_cast<unsigned char>(w[i])), w.size() - i);
            const std::string ch = w.substr(i, n);
            i += n;
            if (utf8Units(ch) < 2.f) { run += ch; continue; }
            if (!run.empty()) { placeRun(run, space); space = false; run.clear(); }
            place(ch, space);
            space = false;
        }
        if (!run.empty()) placeRun(run, space);
        if (overflow) break;
    }
    if (!overflow && !cur.empty()) lines.push_back(cur);
    if (overflow && !lines.empty()) lines.back() = fit(lines.back() + " ...", maxW, size);
    for (auto& l : lines) l = fit(l, maxW, size);
    return lines;
}

// ---- textures ----
int loadTexture(const std::string& rel) {
    std::wstring w = util::dataDir() + util::toWide(rel);
    if (util::fileExists(w)) {
        int t = createTexture(util::toUtf8(w).c_str());
        if (t >= 0) return t;
    }
    return -1;
}
// VICE row icons: Kerosene\icons\<name>.png, loaded once.
int iconTex(const std::string& name) {
    static std::map<std::string, int> cache;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    const int t = loadTexture("icons\\" + name + ".png");
    cache[name] = t;
    return t;
}
int g_logo = -2;
float g_logoAspect = 1.f;
int logoTex() {
    if (g_logo == -2) {
        g_logo = loadTexture("banner.png");
        unsigned char hdr[24] = {};
        if (FILE* f = _wfopen((util::dataDir() + L"banner.png").c_str(), L"rb")) {
            fread(hdr, 1, sizeof(hdr), f);
            fclose(f);
        }
        auto be32 = [&](int o) { return float(uint32_t(hdr[o]) << 24 | uint32_t(hdr[o + 1]) << 16 | uint32_t(hdr[o + 2]) << 8 | hdr[o + 3]); };
        const float pw = be32(16), ph = be32(20);  // PNG IHDR
        if (pw > 0.f && ph > 0.f) g_logoAspect = pw / ph;
        else g_logo = -1;
        util::log(g_logo >= 0 ? "banner.png loaded" : "Kerosene\\banner.png not found: drawing the wordmark");
    }
    return g_logo;
}
// VICE: Kerosene\vice_banner.png replaces the drawn wordmark; the banner takes the picture's shape.
int g_vice = -2;
float g_viceAspect = 5.f;
int viceBannerTex() {
    if (g_vice == -2) {
        g_vice = -1;
        unsigned char hdr[24] = {};
        if (FILE* f = _wfopen((util::dataDir() + L"vice_banner.png").c_str(), L"rb")) {
            fread(hdr, 1, sizeof(hdr), f);
            fclose(f);
            auto be32 = [&](int o) { return float(uint32_t(hdr[o]) << 24 | uint32_t(hdr[o + 1]) << 16 | uint32_t(hdr[o + 2]) << 8 | hdr[o + 3]); };
            const float pw = be32(16), ph = be32(20);
            if (pw > 0.f && ph > 0.f) { g_viceAspect = pw / ph; g_vice = loadTexture("vice_banner.png"); }
        }
        util::log(g_vice >= 0 ? "vice_banner.png loaded" : "no vice_banner.png: drawing the VICE wordmark");
    }
    return g_vice;
}
float g_bannerDrawnH = 0.f;
int titleTex(Menu& m) {
    if (m.tex == -2) m.tex = m.image.empty() ? -1 : loadTexture("titles\\" + m.image + ".png");
    return m.tex;
}

// ---- Pricedown headings: one PNG per character from Kerosene\pricedown (tools\make_pricedown_glyphs.py) ----
namespace pd {
enum Set { White, Gold };
struct Glyph { float adv = 0.f, width = 0.f; int tex[2] = {-1, -1}; };
Glyph g_glyphs[128];
std::map<int, float> g_kern;  // (a << 8 | b) -> adjust
float g_cap = 1.f, g_pad = 0.f, g_height = 1.f, g_baseline = 0.f;
int g_state = 0;  // 0 not loaded, 1 ready, -1 missing

bool ready() {
    if (!settings.pricedown) return false;
    if (g_state) return g_state > 0;
    g_state = -1;
    std::string text;  // util::readLines, not ifstream(wstring): that constructor is MSVC-only and breaks the simulator
    for (const std::string& l : util::readLines(util::dataDir() + L"pricedown\\metrics.txt")) text += l + "\n";
    std::istringstream in(text);
    std::string kind;
    int glyphs = 0;
    while (in >> kind) {
        if (kind == "font") {
            in >> g_cap >> g_pad >> g_height >> g_baseline;
        } else if (kind == "c") {
            int code; float adv, width;
            in >> code >> adv >> width;
            if (code < 32 || code > 126) continue;
            Glyph& g = g_glyphs[code];
            g.adv = adv; g.width = width;
            if (code == 32) continue;
            for (int s = 0; s < 2; ++s)
                g.tex[s] = loadTexture(util::fmt("pricedown\\%c_%03d.png", s ? 'g' : 'w', code));
            if (g.tex[0] >= 0 && g.tex[1] >= 0) ++glyphs;
        } else if (kind == "k") {
            int a, b; float k;
            in >> a >> b >> k;
            g_kern[a << 8 | b] = k;
        } else {
            std::getline(in, kind);
        }
    }
    if (glyphs >= 90) g_state = 1;
    else util::log("Kerosene\\pricedown\\ letters missing: headings use the overlay font");
    return g_state > 0;
}

float kern(unsigned char a, unsigned char b) {
    auto it = g_kern.find(int(a) << 8 | int(b));
    return it == g_kern.end() ? 0.f : it->second;
}

// Width of s in screen units when its capitals are capH (screen-height units) tall.
float width(const std::string& s, float capH) {
    const float sx = capH / g_cap * (g_winH / g_winW);
    float px = 0.f;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = (unsigned char)s[i];
        if (c >= 32 && c <= 126) px += g_glyphs[c].adv + (i + 1 < s.size() ? kern(c, (unsigned char)s[i + 1]) : 0.f);
    }
    return px * sx;
}

// Draws s with its capitals centred on cy; align 0 left, 1 centre, 2 right.
void draw(const std::string& s, float x, float cy, float capH, Set set, float opacity, int align) {
    const float sy = capH / g_cap, sx = sy * (g_winH / g_winW);
    float pen = x - (align == 1 ? width(s, capH) * 0.5f : align == 2 ? width(s, capH) : 0.f);
    const float top = SnapY(cy - (g_baseline - g_cap * 0.5f) * sy);
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = (unsigned char)s[i];
        if (c < 32 || c > 126) continue;
        const Glyph& g = g_glyphs[c];
        if (g.tex[set] >= 0) drawImage(g.tex[set], pen - g_pad * sx, top, g.width * sx, g_height * sy, opacity * g_alpha);
        pen += (g.adv + (i + 1 < s.size() ? kern(c, (unsigned char)s[i + 1]) : 0.f)) * sx;
    }
}
}  // namespace pd
}  // namespace
// 0.12.0: the same, for panels outside the menu.
float textWidth(const std::string& s, float size) { return estW(s, size); }
std::string fitText(const std::string& s, float maxW, float size) { return fit(s, maxW, size); }
void panelHGrad(float x, float y, float w, float h, uint32_t l, uint32_t r) { hgrad(x, y, w, h, l, r); }
void panelVGrad(float x, float y, float w, float h, uint32_t top, uint32_t bot) { vgrad(x, y, w, h, top, bot); }

// ---------------------------------------------------------------------------------------------
//  Item behaviour
// ---------------------------------------------------------------------------------------------
namespace {
bool gateExperimental(const Item& it) {
    if (it.badge == Badge::NA) {
        util::notify("%s: not available in this game build", it.label.c_str());
        return false;
    }
    if (it.badge == Badge::Exp && !settings.experimental) {
        util::notify("Experimental options are off (Settings > Experimental Options)");
        return false;
    }
    return true;
}

// An option of a Multi or Acts row that is experimental on its own.
bool gateOption(const Item& it, int k) {
    if (!gateExperimental(it)) return false;
    if (k < 0 || k >= int(it.optExp.size()) || !it.optExp[size_t(k)] || settings.experimental) return true;
    util::notify("Experimental options are off (Settings > Experimental Options)");
    return false;
}
void flip(Item& it) {
    if (!gateExperimental(it)) return;
    *it.b = !*it.b;
    const bool remembered = it.remember;
    if (it.fn) {
        auto action = it.fn;  // a copy, as for adjust()
        action();
    }
    if (remembered) remember::changed();
}

// Left / Right on a row (dir: how many steps).
void adjust(Item& it, int dir) {
    usedNew(it);
    if (it.type == Type::Toggle && !it.numbered()) return flip(it);
    if (!gateExperimental(it)) return;
    bool changed = false;
    const Type t = it.type != Type::Toggle ? it.type : it.i ? Type::Int : Type::Float;  // a switch with a number: the number
    switch (t) {
    case Type::Step:
        if (it.step) {
            auto go = it.step;  // a copy: it may rebuild the page
            go(dir);
        }
        return;
    case Type::Int: {
        int v = std::max(it.imin, std::min(it.imax, *it.i + dir * it.istep));
        changed = v != *it.i;
        *it.i = v;
        break;
    }
    case Type::Float: {
        float k = std::round((*it.f - it.fmin) / it.fstep) + float(dir);
        float v = it.fmin + k * it.fstep;
        if (v >= it.fmax - it.fstep * 0.01f) v = it.fmax;
        if (v <= it.fmin + it.fstep * 0.01f) v = it.fmin;
        changed = std::fabs(v - *it.f) > 1e-6f;
        *it.f = v;
        break;
    }
    case Type::List: {
        int n = int(it.opts.size());
        if (n > 0) {
            const int next = it.wrap ? ((*it.i + dir) % n + n) % n : std::max(0, std::min(n - 1, *it.i + dir));
            changed = next != *it.i;
            *it.i = next;
        }
        break;
    }
    default: break;
    }
    const bool remembered = it.remember;  // read first: the handler may rebuild the page and replace this item
    const auto& after = it.type == Type::Toggle ? it.numFn : it.fn;
    if (changed && after) {
        auto action = after;  // a copy: an onChange that refreshes the page (Show Rejected Models) replaces this item
        action();
    }
    if (changed && remembered) remember::changed();  // written within a second (any other change is found by polling)
}

// ---- Multi and Acts rows: a dropdown under the row, one line per option (sel counts from 1).
struct Drop { bool on = false; int menu = -1, row = -1, sel = 0; } g_drop;
Item* dropItem() {
    if (!g_drop.on || g_nav.empty()) return nullptr;
    const Frame& f = g_nav.back();
    if (f.menu != g_drop.menu || f.sel != g_drop.row) return nullptr;
    auto& items = get(f.menu).items;
    if (g_drop.row < 0 || g_drop.row >= int(items.size()) || !items[size_t(g_drop.row)].drops()) return nullptr;
    return &items[size_t(g_drop.row)];
}
std::map<std::string, int> g_lastAct;  // an Acts row opens on the action you ran last
std::string actKey(int menu, const Item& it) { return get(menu).title + "\t" + it.label; }
void openDrop(int opt) {  // opt: the option to start on (-1: the first, or the last action used)
    if (g_nav.empty()) return;
    const Frame& f = g_nav.back();
    const Item& it = get(f.menu).items[size_t(f.sel)];
    if (opt < 0 && it.type == Type::Acts) {
        const auto last = g_lastAct.find(actKey(f.menu, it));
        if (last != g_lastAct.end() && last->second < int(it.opts.size())) opt = last->second;
    }
    g_drop = Drop{true, f.menu, f.sel, std::max(opt, 0) + 1};
}
int multiOn(const Item& it) {
    int n = 0;
    for (bool* b : it.bs) n += (b && *b) ? 1 : 0;
    return n;
}
void dropToggle(Item& it, int k) {
    if (k < 1 || k > int(it.opts.size()) || !gateOption(it, k - 1)) return;
    const auto own = it.acts[size_t(k - 1)], all = it.fn;  // copies, as for adjust()
    if (it.type == Type::Acts) {  // run it and close
        g_lastAct[actKey(g_drop.menu, it)] = k - 1;
        g_drop.on = false;
    } else if (it.bs[size_t(k - 1)]) *it.bs[size_t(k - 1)] = !*it.bs[size_t(k - 1)];
    if (own) own();
    if (all) all();
    remember::changed();
}
// Up / Down move, Enter / Left / Right tick (Acts: Enter runs it, Left closes), Back (or Q / E) closes it.
void dropNav() {
    Item* it = dropItem();
    if (!it) { g_drop.on = false; return; }
    const int rows = int(it->opts.size());  // options are 1..rows
    const bool acts = it->type == Type::Acts;
    if (g_btn[B_UP].fired) {
        if (g_drop.sel > 1) g_drop.sel--;
        else if (g_btn[B_UP].pressed) g_drop.sel = rows;
    }
    if (g_btn[B_DOWN].fired) {
        if (g_drop.sel < rows) g_drop.sel++;
        else if (g_btn[B_DOWN].pressed) g_drop.sel = 1;
    }
    if (g_rowPick && g_btn[B_SELECT].pressed) {  // Key Bindings: this option is the one to bind, not to run
        auto done = std::move(g_rowPick);
        g_rowPick = nullptr;
        g_pickedOpt = g_drop.sel - 1;
        const int menu = g_drop.menu, row = g_drop.row;
        g_drop.on = false;
        done(menu, row);
        return;
    }
    if (g_btn[B_SELECT].pressed || (!acts && (g_btn[B_LEFT].pressed || g_btn[B_RIGHT].pressed))) { dropToggle(*it, g_drop.sel); return; }
    if ((acts && g_btn[B_LEFT].pressed) || g_btn[B_BACK].pressed || keyPressed(VK_ESCAPE) || g_btn[B_TABL].pressed || g_btn[B_TABR].pressed) g_drop.on = false;
}

// ---- Colour rows: a picker under the row's value box. Parts: 0 the shades (saturation across, brightness up), 1 the
// hues, 2 the presets. The mouse works it (mouse.cpp: a cursor shows while it's open), or the keys.
const uint32_t kPresetRgb[] = {0, 0xFFFFFF, 0xFF4848, 0xFF9A2E, 0xFFE14A, 0x4CE06A, 0x3EE0F0, 0x4A90FF, 0xA66BFF, 0xFF6BC8, 0xA0A0A8};
const char* const kPresetNames[] = {"Theme Accent", "White", "Red", "Orange", "Yellow", "Green", "Cyan", "Blue", "Purple", "Pink", "Grey"};
constexpr int kPresetCount = int(sizeof(kPresetRgb) / sizeof(kPresetRgb[0]));
struct Pick { bool on = false; int menu = -1, row = -1, line = 0, preset = -1; float h = 0.f, s = 0.f, v = 1.f; int drag = -1; bool byMouse = false; std::function<void()> changed; } g_pick;
struct PickBox {  // where the parts were drawn last, for the mouse
    bool on = false;
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f, ix = 0.f, iw = 0.f, sy = 0.f, sh = 0.f, hy = 0.f, hh = 0.f, py = 0.f, ph = 0.f;
} g_pickBox;
uint32_t rgbOf(int c) { return c < 0 ? (accent() >> 8) & 0xFFFFFFu : uint32_t(c) & 0xFFFFFFu; }
uint32_t rgba(uint32_t rgb) { return (rgb << 8) | 0xFFu; }
void toHsv(uint32_t rgb, float& h, float& s, float& v) {
    const float r = float((rgb >> 16) & 0xFF) / 255.f, g = float((rgb >> 8) & 0xFF) / 255.f, b = float(rgb & 0xFF) / 255.f;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), d = mx - mn;
    v = mx;
    s = mx > 0.f ? d / mx : 0.f;
    if (d <= 0.f) return;  // grey: keep the hue it had
    float hh = mx == r ? (g - b) / d : mx == g ? 2.f + (b - r) / d : 4.f + (r - g) / d;
    h = std::fmod(hh * 60.f + 360.f, 360.f);
}
uint32_t fromHsv(float h, float s, float v) {
    h = std::fmod(h, 360.f) / 60.f;
    const int i = int(h) % 6;
    const float f = h - std::floor(h), p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    float r = v, g = t, b = p;
    switch (i) {
    case 1: r = q, g = v, b = p; break;
    case 2: r = p, g = v, b = t; break;
    case 3: r = p, g = q, b = v; break;
    case 4: r = t, g = p, b = v; break;
    case 5: r = v, g = p, b = q; break;
    default: break;
    }
    auto c = [](float x) { return uint32_t(std::lround(std::max(0.f, std::min(1.f, x)) * 255.f)); };
    return (c(r) << 16) | (c(g) << 8) | c(b);
}
int presetOf(int c) {
    if (c < 0) return 0;
    for (int k = 1; k < kPresetCount; ++k) if (int(kPresetRgb[k]) == c) return k;
    return -1;
}
Item* pickItem() {
    if (!g_pick.on || g_nav.empty()) return nullptr;
    const Frame& f = g_nav.back();
    if (f.menu != g_pick.menu || f.sel != g_pick.row) return nullptr;
    auto& items = get(f.menu).items;
    if (g_pick.row < 0 || g_pick.row >= int(items.size()) || items[size_t(g_pick.row)].type != Type::Colour || !items[size_t(g_pick.row)].i) return nullptr;
    return &items[size_t(g_pick.row)];
}
void openPick() {
    if (g_nav.empty()) return;
    const Frame& f = g_nav.back();
    const Item& it = get(f.menu).items[size_t(f.sel)];
    if (!it.i) return;
    g_pick = Pick{true, f.menu, f.sel, 0, presetOf(*it.i)};
    toHsv(rgbOf(*it.i), g_pick.h, g_pick.s, g_pick.v);
    g_pickBox.on = false;
}
// The colour is live at once; the row's own action (it saves the settings file) waits until the drag or the held key is
// let go, or the picker closes: not once a frame.
void pickSet(Item& it, int c) {
    *it.i = c;
    g_pick.changed = it.fn;
}
void pickFlush() {
    if (!g_pick.changed) return;
    auto action = std::move(g_pick.changed);
    g_pick.changed = nullptr;
    action();
}
void pickClose() { pickFlush(); g_pick.on = false; }
void pickPreset(Item& it, int k) {
    Pick& p = g_pick;
    p.preset = k;
    const int c = k == 0 ? -1 : int(kPresetRgb[k]);
    toHsv(rgbOf(c), p.h, p.s, p.v);
    pickSet(it, c);
}
void pickHsv(Item& it) {
    const int c = int(fromHsv(g_pick.h, g_pick.s, g_pick.v)), k = presetOf(c);
    g_pick.preset = k > 0 ? k : -1;
    if (*it.i != c) pickSet(it, c);
}
float ux(float p);
float uy(float p);
// The mouse: press or drag in the shades or the hues, click a preset, click anywhere else to close. True: it did something.
bool pickMouse(Item& it) {
    const mouse::State m = mouse::read();
    const PickBox& b = g_pickBox;
    if (!m.on || !b.on) return false;
    auto f01 = [](float v) { return std::max(0.f, std::min(1.f, v)); };
    auto take = [&](float x, float y) {
        Pick& p = g_pick;
        p.line = p.drag;
        p.byMouse = true;
        if (p.drag == 0) { p.s = f01((x - b.ix) / b.iw); p.v = 1.f - f01((y - b.sy) / b.sh); }
        else p.h = f01((x - b.ix) / b.iw) * 359.9f;
        pickHsv(it);
    };
    if (m.clicked) {
        const float x = m.cx, y = m.cy, mx = ux(5.f), my = uy(5.f);  // a little room around each part
        const bool in = x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h, col = x >= b.ix - mx && x <= b.ix + b.iw + mx;
        if (!in) { pickClose(); return true; }
        g_pick.drag = -1;
        if (col && y >= b.sy - my && y <= b.sy + b.sh + my) g_pick.drag = 0;
        else if (col && y >= b.hy - my && y <= b.hy + b.hh + my) g_pick.drag = 1;
        else if (col && y >= b.py - my && y <= b.py + b.ph + my) {
            g_pick.line = 2;
            g_pick.byMouse = true;
            pickPreset(it, std::max(0, std::min(kPresetCount - 1, int((x - b.ix) / b.iw * float(kPresetCount)))));
            return true;
        }
        if (g_pick.drag >= 0) take(x, y);
    }
    if (g_pick.drag < 0) return m.clicked;
    if (m.down) take(m.x, m.y);
    else g_pick.drag = -1;
    return true;
}
// The keys: the arrows move in the shades; in the hues and presets Left / Right change, Up / Down go to the next part, as
// Q / E do everywhere. Enter or Back closes it.
void pickNav() {
    Item* it = pickItem();
    if (!it) { pickClose(); return; }
    if (pickMouse(*it)) return;
    if (!g_btn[B_LEFT].down && !g_btn[B_RIGHT].down && !g_btn[B_UP].down && !g_btn[B_DOWN].down) pickFlush();
    Pick& p = g_pick;
    constexpr int parts = 3;
    auto go = [&](int d) { p.line = (p.line + d + parts) % parts; p.byMouse = false; };
    if (g_btn[B_TABL].pressed) { go(-1); return; }
    if (g_btn[B_TABR].pressed) { go(+1); return; }
    const int dx = g_btn[B_LEFT].fired ? -1 : g_btn[B_RIGHT].fired ? 1 : 0, dy = g_btn[B_UP].fired ? 1 : g_btn[B_DOWN].fired ? -1 : 0;
    if (p.line != 0 && (g_btn[B_UP].pressed || g_btn[B_DOWN].pressed)) { go(g_btn[B_UP].pressed ? -1 : 1); return; }
    if (dx || (dy && p.line == 0)) {
        p.byMouse = false;
        if (p.line == 2) {
            if (dx) pickPreset(*it, p.preset < 0 ? (dx > 0 ? 0 : kPresetCount - 1) : (p.preset + dx + kPresetCount) % kPresetCount);
            return;
        }
        if (p.line == 1) p.h = std::fmod(p.h + float(dx) * 5.f + 360.f, 360.f);
        else {
            p.s = std::max(0.f, std::min(1.f, p.s + float(dx) * 0.04f));
            p.v = std::max(0.f, std::min(1.f, p.v + float(dy) * 0.04f));
        }
        pickHsv(*it);
        return;
    }
    if (g_btn[B_SELECT].pressed || g_btn[B_BACK].pressed || keyPressed(VK_ESCAPE)) pickClose();
}

void activate(Item& it) {
    usedNew(it);
    switch (it.type) {
    case Type::Multi:
    case Type::Acts: openDrop(-1); break;
    case Type::Colour: if (gateExperimental(it)) openPick(); break;
    case Type::Step:
        if (it.enter && gateExperimental(it)) {
            auto action = it.enter;  // a copy, as for actions
            action();
        } else if (!it.enter) adjust(it, +1);
        break;
    case Type::Action:
        if (gateExperimental(it) && it.fn) {
            auto action = it.fn;  // a copy: the action may rebuild the menu, which replaces this item (woxa99, #20)
            action();
        }
        break;
    case Type::Toggle: flip(it); break;
    case Type::List:
    case Type::Int:
        if (it.enter && gateExperimental(it)) {
            auto action = it.enter;  // a copy, as for actions
            action();
        }
        break;
    case Type::Link:
        if (it.badge == Badge::NA) { gateExperimental(it); break; }
        if (it.fn) it.fn();
        push(it.target);
        break;
    case Type::Info:
        if (it.badge == Badge::NA) gateExperimental(it);
        break;
    default: break;
    }
}

void pinSelected();  // VICE favourites (below)
void navigate() {
    if (g_nav.empty()) return;
    if (g_drop.on) { dropNav(); return; }
    if (g_pick.on) { pickNav(); return; }
    if (!g_usingPad && (keyPressed(VK_OEM_2) || keyPressed(VK_DIVIDE))) { openSearch(); return; }
    if (!g_usingPad && keyPressed('F')) { pinSelected(); return; }
    if (g_btn[B_TABL].pressed) { switchTab(-1); return; }
    if (g_btn[B_TABR].pressed) { switchTab(+1); return; }
    Frame& f = g_nav.back();
    std::vector<Item>& items = get(f.menu).items;
    const int n = int(items.size());
    auto isSep = [&](int i) { return items[size_t(i)].type == Type::Sep; };
    int first = 0, last = n - 1;
    while (first < n && isSep(first)) ++first;
    while (last >= 0 && isSep(last)) --last;
    if (n > 0 && first <= last) {
        if (g_btn[B_UP].fired) {
            if (f.sel > first) { do f.sel--; while (f.sel > first && isSep(f.sel)); }
            else if (g_btn[B_UP].pressed) { f.sel = last; g_snap = true; }
        }
        if (g_btn[B_DOWN].fired) {
            if (f.sel < last) { do f.sel++; while (f.sel < last && isSep(f.sel)); }
            else if (g_btn[B_DOWN].pressed) { f.sel = first; g_snap = true; }
        }
        clampScroll(f, n);
        // Keep the rule above the first row in view when you're at the top.
        if (f.sel == first) f.top = 0;
        Item& it = items[size_t(f.sel)];
        // A row with a second action (Menu::right): one press of Right runs it, held Right doesn't repeat it, and Right
        // doesn't page that row's list.
        // Picking a row for a key binding (0.11.0): Right on a link binds its page (the key opens the menu there).
        if (g_rowPick && it.type == Type::Link && g_btn[B_RIGHT].pressed && !g_btn[B_SELECT].pressed) {
            auto done = std::move(g_rowPick);
            g_rowPick = nullptr;
            g_pickedOpt = -1;
            done(f.menu, f.sel);
            return;
        }
        if (it.onRight && g_btn[B_RIGHT].pressed && !g_btn[B_SELECT].pressed) {
            if (gateExperimental(it)) {
                auto action = it.onRight;  // a copy: the action may rebuild the menu, which replaces this item
                action();
            }
            return;
        }
        if (it.drops() && g_btn[B_RIGHT].pressed) { openDrop(-1); return; }
        if (it.type == Type::Colour && g_btn[B_RIGHT].pressed) { if (gateExperimental(it)) openPick(); return; }
        if (it.adjustable()) {
            // One of the two: an adjustment may refresh the page, and `it` is gone after that.
            const bool number = it.type == Type::Int || it.type == Type::Float || it.numbered();
            const int by5 = number && !g_usingPad && keyDown(VK_SHIFT) ? 5 : 1;  // Shift: five steps at a time
            if (g_btn[B_LEFT].fired) adjust(it, -by5);
            else if (g_btn[B_RIGHT].fired) adjust(it, +by5);
        } else if (n > th::MaxVisible) {
            // Long lists: Left / Right jump a page.
            int page = th::MaxVisible - 1;
            if (g_btn[B_LEFT].fired) { f.sel = std::max(0, f.sel - page); g_snap = true; settle(f, -1); }
            if (!it.onRight && g_btn[B_RIGHT].fired) { f.sel = std::min(n - 1, f.sel + page); g_snap = true; settle(f, +1); }
            clampScroll(f, n);
        }
        if (g_btn[B_SELECT].pressed && g_rowPick && items[size_t(f.sel)].type != Type::Link && !items[size_t(f.sel)].drops()) {
            auto done = std::move(g_rowPick);  // Key Bindings: this row is the one to bind, not to run (a dropdown opens: one of its options is)
            g_rowPick = nullptr;
            g_pickedOpt = -1;
            done(f.menu, f.sel);
            return;
        }
        if (g_btn[B_SELECT].pressed) { activate(items[size_t(f.sel)]); return; }  // may push / pop
    }
    if (g_btn[B_BACK].pressed) pop();
}
std::string valueText(const Item& it);  // Rendering, below

}  // namespace

// Key Bindings (0.11.0): a row run from outside the menu, the way the menu would run it. An action runs, a switch flips,
// a list steps to its next option (or does what Enter does on it), a number steps up (back to its lowest past its
// highest), a link opens the menu on its page. Info rows can't be run. Something the row starts that needs the menu (a
// name to type, a key to press, a page it opens) opens the menu.
// A dropdown: one of its options (opt) is switched or run.
bool runnable(const Item& it) { return it.type != Type::Info && it.type != Type::Sep && it.type != Type::Colour; }
bool runRow(int menu, int index, int opt) {
    if (menu < 0 || menu >= menuCount()) return false;
    std::vector<Item>& items = get(menu).items;
    if (index < 0 || index >= int(items.size())) return false;
    Item& it = items[size_t(index)];
    if (!runnable(it)) return false;
    if (it.drops()) {
        if (opt < 0 || opt >= int(it.opts.size()) || !gateOption(it, opt)) return false;
        const auto own = it.acts[size_t(opt)], all = it.fn;  // copies, as for adjust()
        bool* const b = it.type == Type::Multi ? it.bs[size_t(opt)] : nullptr;
        const std::string name = it.opts[size_t(opt)];
        if (b) *b = !*b;
        if (own) own();
        if (all) all();
        if (b) util::notify("%s: %s", name.c_str(), i18n::tr(*b ? "on" : "off").c_str());
        remember::changed();
        return true;
    }
    const std::string label = it.label, key = it.key;
    const size_t navBefore = g_nav.size();
    // The value after a change, read from the row as it is then (a change can rebuild its page).
    auto valueNow = [&]() -> std::string {
        std::vector<Item>& now = get(menu).items;
        if (index >= int(now.size()) || now[size_t(index)].key != key) return std::string();
        const Item& r = now[size_t(index)];
        if (r.type == Type::Toggle) return i18n::tr(*r.b ? "on" : "off");
        return valueText(r);
    };
    auto say = [&] {
        const std::string v = valueNow();
        if (!v.empty()) util::notify("%s: %s", label.c_str(), v.c_str());
    };
    switch (it.type) {
    case Type::Action: activate(it); break;
    case Type::Toggle:
        if (!gateExperimental(it)) break;
        flip(it);  // may rebuild the page: `it` may be gone after this
        say();
        break;
    case Type::Step:
        adjust(it, +1);
        break;
    case Type::List: {
        if (it.enter) { activate(it); break; }
        if (!gateExperimental(it)) break;
        const int n = int(it.opts.size());
        if (n <= 0) break;
        adjust(it, !it.wrap && *it.i >= n - 1 ? -(n - 1) : +1);  // a list that stops at its ends: back to the first
        say();
        break;
    }
    case Type::Int: {
        if (it.enter) { activate(it); break; }
        if (!gateExperimental(it)) break;
        const int step = std::max(1, it.istep);
        adjust(it, *it.i + step > it.imax ? -((it.imax - it.imin) / step + 1) : +1);
        say();
        break;
    }
    case Type::Float: {
        if (!gateExperimental(it)) break;
        const float step = it.fstep > 0 ? it.fstep : 1.f;
        const int k = int(std::round((*it.f - it.fmin) / step));
        adjust(it, *it.f >= it.fmax - step * 0.01f ? -(k + 1) : +1);
        say();
        break;
    }
    case Type::Link: {
        if (it.badge == Badge::NA) { gateExperimental(it); break; }
        const int target = it.target;
        if (target < 0 || target >= menuCount()) return false;
        if (it.fn) { auto before = it.fn; before(); }
        if (!g_open) open();
        if (currentMenu() != target) push(target);
        break;
    }
    default: return false;
    }
    // A row that asks for a name or a key (the menu opens on the row), or opens a page of its own (on that page).
    const bool opened = g_nav.size() > navBefore;  // the row pushed a page
    if (!g_open && (textInputActive() || g_capturing || g_rowPick || opened)) {
        if (!opened && currentMenu() != menu) push(menu);
        if (g_nav.empty()) push(0);
        if (currentMenu() == menu && index < int(get(menu).items.size())) {
            g_nav.back().sel = index;
            clampScroll(g_nav.back(), int(get(menu).items.size()));
        }
        g_open = true;
        g_snap = true;
    }
    return true;
}

namespace {

// ---------------------------------------------------------------------------------------------
//  Rendering
// ---------------------------------------------------------------------------------------------
std::string valueText(const Item& it) {
    if (it.numbered()) return it.i ? util::fmt(it.fmt ? it.fmt : "%d", *it.i) : util::fmt(it.fmt ? it.fmt : "%.2f", *it.f);
    switch (it.type) {
    case Type::Int: return util::fmt(it.fmt ? it.fmt : "%d", *it.i);
    case Type::Float: return util::fmt(it.fmt ? it.fmt : "%.2f", *it.f);
    case Type::List: {
        if (it.opts.empty()) return "-";
        const std::string& o = it.opts[size_t(*it.i) % it.opts.size()];
        // 0.12.1: key names (Spooner > Controls) as on the key; translated, "Down" was 倒地 (a downed bodyguard) in Chinese
        return it.rawOpts && o != "None" ? o : i18n::tr(o);
    }
    case Type::Multi: {  // what's on, "Police & Law, Gangs, ...", or None
        std::string s;
        for (size_t k = 0; k < it.bs.size(); ++k)
            if (it.bs[k] && *it.bs[k]) s += (s.empty() ? "" : ", ") + it.opts[k];
        return s.empty() ? i18n::tr("None") : s;
    }
    case Type::Acts: return i18n::tr("Choose...");  // a list of actions: nothing in it is ever "on"
    case Type::Colour: return "";  // shown as the colour itself (drawValue, drawPalette)
    default: return it.value ? it.value() : std::string();
    }
}
// Where a number sits on its slider (0 to 1), and where the fill starts: the low end, or 0 when the range goes below it.
void sliderAt(const Item& it, float& at, float& from) {
    const bool whole = it.i != nullptr;
    const float mn = whole ? float(it.imin) : it.fmin, mx = whole ? float(it.imax) : it.fmax, v = whole ? float(*it.i) : *it.f;
    auto f01 = [&](float q) { return mx > mn ? std::max(0.f, std::min(1.f, (q - mn) / (mx - mn))) : 0.f; };
    at = f01(v);
    from = mn < 0.f && mx > 0.f ? f01(0.f) : 0.f;
}

// ---------------------------------------------------------------------------------------------
//  VICE 1:1 with the design demo: rounded boxes and CSS-style soft shadows
// ---------------------------------------------------------------------------------------------
// The overlay only draws rects, text and images, so the demo's border-radius and box-shadow become small PNGs made
// once (Kerosene\cache\*.png): the corner of a rounded box, or a corner / edge of a blurred shadow. Every size is the
// demo's pixel size at 1080p (ux / uy), scaled with the window height like the rest of the menu.
float ux(float p) { return p / 1080.f * (g_winH / g_winW); }  // demo px -> fraction of the window width
float uy(float p) { return p / 1080.f; }                      // demo px -> fraction of the window height
float upx(float p) { return p * g_winH / 1080.f; }           // demo px -> window px

namespace gfx {
uint32_t crc32(const uint8_t* d, size_t n) {
    static uint32_t t[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t k = i;
            for (int j = 0; j < 8; ++j) k = (k & 1) ? 0xEDB88320u ^ (k >> 1) : k >> 1;
            t[i] = k;
        }
        ready = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = t[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}
void put32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back(uint8_t(x >> 24)); v.push_back(uint8_t(x >> 16)); v.push_back(uint8_t(x >> 8)); v.push_back(uint8_t(x));
}
void chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data) {
    put32(out, uint32_t(data.size()));
    const size_t at = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    put32(out, crc32(out.data() + at, out.size() - at));
}
// An RGBA PNG (0xRRGGBBAA, straight alpha) with stored (uncompressed) deflate blocks: tiny images, no zlib needed.
std::vector<uint8_t> png(int w, int h, const std::vector<uint32_t>& px) {
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (size_t(w) * 4 + 1));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            const uint32_t c = px[size_t(y) * size_t(w) + size_t(x)];
            raw.push_back(uint8_t(c >> 24)); raw.push_back(uint8_t(c >> 16)); raw.push_back(uint8_t(c >> 8)); raw.push_back(uint8_t(c));
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    size_t pos = 0;
    do {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        z.push_back(pos + n >= raw.size() ? 1 : 0);
        z.push_back(uint8_t(n)); z.push_back(uint8_t(n >> 8));
        z.push_back(uint8_t(~n)); z.push_back(uint8_t((~n) >> 8));
        z.insert(z.end(), raw.begin() + std::ptrdiff_t(pos), raw.begin() + std::ptrdiff_t(pos + n));
        pos += n;
    } while (pos < raw.size());
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    put32(z, (b << 16) | a);
    std::vector<uint8_t> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<uint8_t> ih;
    put32(ih, uint32_t(w)); put32(ih, uint32_t(h));
    ih.insert(ih.end(), {8, 6, 0, 0, 0});
    chunk(out, "IHDR", ih);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    return out;
}
// A generated texture, made once per key.
int make(const std::string& key, int w, int h, const std::function<uint32_t(int, int)>& f) {
    static std::map<std::string, int> cache;
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    int t = -1;
    if (w > 0 && h > 0 && w <= 4096 && h <= 4096) {
        std::vector<uint32_t> px(size_t(w) * size_t(h));
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) px[size_t(y) * size_t(w) + size_t(x)] = f(x, y);
        const std::vector<uint8_t> data = png(w, h, px);
        const std::wstring dir = util::dataDir() + L"cache\\";
        CreateDirectoryW(dir.c_str(), nullptr);
        uint64_t hs = 1469598103934665603ull;
        for (char c : key) { hs ^= uint8_t(c); hs *= 1099511628211ull; }
        char name[40];
        snprintf(name, sizeof(name), "%016llx.png", static_cast<unsigned long long>(hs));
        const std::wstring file = dir + util::toWide(name);
        if (FILE* fp = _wfopen(file.c_str(), L"wb")) {
            fwrite(data.data(), 1, data.size(), fp);
            fclose(fp);
            t = createTexture(util::toUtf8(file).c_str());
        }
    }
    cache[key] = t;
    return t;
}
// premultiplied accumulation -> straight 0xRRGGBBAA
struct Acc {
    float r = 0, g = 0, b = 0, a = 0;
    void add(uint32_t c, float w) {
        const float al = float(c & 0xFF) / 255.f * w;
        r += float(c >> 24) * al; g += float((c >> 16) & 0xFF) * al; b += float((c >> 8) & 0xFF) * al; a += al;
    }
    uint32_t get(float n) const {
        const float A = a / n;
        if (A <= 0.0001f) return 0;
        auto ch = [&](float v) { return uint32_t(std::min(255.f, std::max(0.f, v / a + 0.5f))); };
        return ch(r) << 24 | ch(g) << 16 | ch(b) << 8 | uint32_t(std::min(255.f, A * 255.f + 0.5f));
    }
};
}  // namespace gfx

void pxRect(int x, int y, int w, int h, uint32_t c) {
    if (w > 0 && h > 0) rect(float(x) / g_winW, float(y) / g_winH, float(w) / g_winW, float(h) / g_winH, c);
}
void pxImg(int t, int x, int y, int w, int h) {
    if (t >= 0 && w > 0 && h > 0) drawImage(t, float(x) / g_winW, float(y) / g_winH, float(w) / g_winW, float(h) / g_winH, g_alpha);
}
int pxX(float x) { return int(std::lround(x * g_winW)); }
int pxY(float y) { return int(std::lround(y * g_winH)); }
// an opaque colour: c scaled by f (c over black at opacity f)
uint32_t shade(uint32_t c, float f) {
    auto ch = [&](int sh) { return uint32_t(std::min(255.f, float((c >> sh) & 0xFF) * f + 0.5f)) << sh; };
    return ch(24) | ch(16) | ch(8) | 0xFF;
}

// One corner (q: 0 top left, 1 top right, 2 bottom left, 3 bottom right) of a box with radius R, a 1 px border
// and a fill; either colour may be transparent.
int cornerTex(float R, uint32_t fill, uint32_t border, int q) {
    const int S = int(std::ceil(R - 0.001f));
    char key[96];
    snprintf(key, sizeof(key), "c%.2f|%08x|%08x|%d", R, fill, border, q);
    return gfx::make(key, S, S, [=](int i, int j) {
        const int ti = (q & 1) ? S - 1 - i : i, tj = (q & 2) ? S - 1 - j : j;
        const float bw = (border & 0xFF) ? 1.f : 0.f, Ri = std::max(0.f, R - bw);
        gfx::Acc a;
        for (int sy = 0; sy < 4; ++sy)
            for (int sx = 0; sx < 4; ++sx) {
                const float px = float(ti) + (float(sx) + 0.5f) / 4.f, py = float(tj) + (float(sy) + 0.5f) / 4.f;
                const bool straight = px >= R || py >= R;
                const float d = std::hypot(R - px, R - py);
                const bool outer = straight || d <= R;
                const bool inner = straight ? (px >= bw && py >= bw) : d <= Ri;
                if (inner) a.add(fill, 1.f);
                else if (outer) a.add(border, 1.f);
            }
        return a.get(16.f);
    });
}
// A rounded box in window pixels: rt / rb the top and bottom corner radii (0 square). fill or border may be 0.
void rboxPx(int X0, int Y0, int X1, int Y1, float rt, float rb, uint32_t fill, uint32_t border) {
    const int W = X1 - X0, H = Y1 - Y0;
    if (W <= 0 || H <= 0) return;
    rt = std::max(0.f, std::min({rt, float(W) / 2.f, float(H) / 2.f}));
    rb = std::max(0.f, std::min({rb, float(W) / 2.f, float(H) / 2.f}));
    const int St = int(std::ceil(rt - 0.001f)), Sb = int(std::ceil(rb - 0.001f));
    const int b = (border & 0xFF) ? 1 : 0;
    if (St) {
        pxImg(cornerTex(rt, fill, border, 0), X0, Y0, St, St);
        pxImg(cornerTex(rt, fill, border, 1), X1 - St, Y0, St, St);
        pxRect(X0 + St, Y0, W - 2 * St, b, border);
        pxRect(X0 + St, Y0 + b, W - 2 * St, St - b, fill);
    } else if (b) pxRect(X0, Y0, W, 1, border);
    if (Sb) {
        pxImg(cornerTex(rb, fill, border, 2), X0, Y1 - Sb, Sb, Sb);
        pxImg(cornerTex(rb, fill, border, 3), X1 - Sb, Y1 - Sb, Sb, Sb);
        pxRect(X0 + Sb, Y1 - b, W - 2 * Sb, b, border);
        pxRect(X0 + Sb, Y1 - Sb, W - 2 * Sb, Sb - b, fill);
    } else if (b) pxRect(X0, Y1 - 1, W, 1, border);
    const int m0 = Y0 + (St ? St : b), m1 = Y1 - (Sb ? Sb : b);
    if (m1 > m0) {
        if (b) { pxRect(X0, m0, 1, m1 - m0, border); pxRect(X1 - 1, m0, 1, m1 - m0, border); }
        pxRect(X0 + b, m0, W - 2 * b, m1 - m0, fill);
    }
}
// which: 1 rounds the top corners, 2 the bottom ones
void rbox(float x, float y, float w, float h, float rpx, uint32_t fill, uint32_t border = 0, int which = 3) {
    const float r = upx(rpx);
    rboxPx(pxX(x), pxY(y), pxX(x + w), pxY(y + h), (which & 1) ? r : 0.f, (which & 2) ? r : 0.f, fill, border);
}

// A rounded box of one colour. changing: the colour is being picked, so it's drawn from single rows of pixels instead of
// corner images (which are kept per colour).
void colourBox(float x, float y, float w, float h, float rpx, uint32_t c, bool changing) {
    if (!changing) { rbox(x, y, w, h, rpx, c, 0); return; }
    const int X0 = pxX(x), Y0 = pxY(y), X1 = pxX(x + w), Y1 = pxY(y + h);
    const float R = upx(rpx);
    const int n = int(std::ceil(R - 0.001f));
    for (int j = 0; j < n; ++j) {
        const float dy = R - float(j) - 0.5f, in = R - std::sqrt(std::max(0.f, R * R - dy * dy));
        const int k = int(std::ceil(in));
        const uint32_t edge = (c & 0xFFFFFF00u) | uint32_t(float(c & 0xFF) * (float(k) - in));
        for (int yy : {Y0 + j, Y1 - 1 - j}) {
            pxRect(X0 + k, yy, X1 - X0 - 2 * k, 1, c);
            if (k > 0) { pxRect(X0 + k - 1, yy, 1, 1, edge); pxRect(X1 - k, yy, 1, 1, edge); }
        }
    }
    pxRect(X0, Y0 + n, X1 - X0, Y1 - Y0 - 2 * n, c);
}

// CSS box-shadow around a rounded box: blur (sigma = blur / 2), spread, offset down; col carries the alpha.
// Four corner textures and four edge strips (stretched), plus the inside.
void glowBox(float x, float y, float w, float h, float rpx, float spreadPx, float blurPx, uint32_t col, float offYPx = 0.f) {
    if (!(col & 0xFF)) return;
    const float R = upx(rpx), s = upx(spreadPx), sig = std::max(0.5f, upx(blurPx) * 0.5f);
    const int X0 = pxX(x), X1 = pxX(x + w), Y0 = pxY(y) + int(std::lround(upx(offYPx))), Y1 = pxY(y + h) + int(std::lround(upx(offYPx)));
    const int W = X1 - X0, H = Y1 - Y0;
    if (W <= 0 || H <= 0) return;
    const float Rc = std::min({R, float(W) / 2.f, float(H) / 2.f});
    const int S = int(std::ceil(Rc - 0.001f));
    const int M = std::max(1, int(std::ceil(s + 3.f * sig)));
    const int N = M + S;
    const float A = float(col & 0xFF);
    const float rs = std::max(0.f, Rc + s), c0 = float(M) - s + rs, edge = float(M) - s;
    auto alphaAt = [=](float d) { return A * 0.5f * std::erfc(d / (sig * 1.41421356f)); };
    auto px = [=](float a) { return (col & 0xFFFFFF00u) | uint32_t(std::min(255.f, a + 0.5f)); };
    char key[120];
    auto corner = [&](int q) {
        snprintf(key, sizeof(key), "g%.2f|%.2f|%.2f|%08x|%d|%d", Rc, s, sig, col, M, q);
        return gfx::make(key, N, N, [=](int i, int j) {
            const int ti = (q & 1) ? N - 1 - i : i, tj = (q & 2) ? N - 1 - j : j;
            const float pxx = float(ti) + 0.5f, pyy = float(tj) + 0.5f, dx = c0 - pxx, dy = c0 - pyy;
            const float d = (dx > 0.f && dy > 0.f) ? std::hypot(dx, dy) - rs : std::max(dx, dy) - rs;
            return px(alphaAt(d));
        });
    };
    auto strip = [&](int q) {  // 0 top, 1 bottom, 2 left, 3 right
        snprintf(key, sizeof(key), "e%.2f|%.2f|%08x|%d|%d|%d", s, sig, col, M, N, q);
        const bool vert = q < 2;
        return gfx::make(key, vert ? 1 : N, vert ? N : 1, [=](int i, int j) {
            int t = vert ? j : i;
            if (q == 1 || q == 3) t = N - 1 - t;
            return px(alphaAt(edge - (float(t) + 0.5f)));
        });
    };
    pxImg(corner(0), X0 - M, Y0 - M, N, N);
    pxImg(corner(1), X1 - S, Y0 - M, N, N);
    pxImg(corner(2), X0 - M, Y1 - S, N, N);
    pxImg(corner(3), X1 - S, Y1 - S, N, N);
    if (W - 2 * S > 0) { pxImg(strip(0), X0 + S, Y0 - M, W - 2 * S, N); pxImg(strip(1), X0 + S, Y1 - S, W - 2 * S, N); }
    if (H - 2 * S > 0) { pxImg(strip(2), X0 - M, Y0 + S, N, H - 2 * S); pxImg(strip(3), X1 - S, Y0 + S, N, H - 2 * S); }
    if (W - 2 * S > 0 && H - 2 * S > 0) pxRect(X0 + S, Y0 + S, W - 2 * S, H - 2 * S, px(alphaAt(edge - (float(N) - 0.5f))));
}
// A faint glow hugging something small (an underline, the selection bar, a switch): two rounded layers.
void halo(float x, float y, float w, float h, float rpx, uint32_t col, float reachPx) {
    const float a = float(col & 0xFF);
    for (int k = 2; k >= 1; --k) {
        const float e = reachPx * float(k) / 2.f;
        rbox(x - ux(e), y - uy(e), w + ux(e) * 2.f, h + uy(e) * 2.f, rpx + e, WithA(col, uint32_t(a * (k == 2 ? 0.16f : 0.30f))));
    }
}

// The banner behind the wordmark: black, the faint 16-unit grid, the accent glowing up from below, top corners rounded.
int bannerTex(int W, int H, uint32_t acc, float R) {
    char key[64];
    snprintf(key, sizeof(key), "b%d|%d|%08x|%.2f", W, H, acc, R);
    return gfx::make(key, W, H, [=](int i, int j) {
        const float sx = float(W) / 400.f, sy = float(H) / 100.f;
        auto lineCover = [](float p0, float scale) {  // a 1-unit line at every multiple of 16 units, over [p0, p0+1)
            float cov = 0.f;
            const float u0 = p0 / scale, u1 = (p0 + 1.f) / scale;
            for (int k = int(std::floor((u0 - 0.5f) / 16.f)); k <= int(std::ceil((u1 + 0.5f) / 16.f)); ++k) {
                const float a = (float(k) * 16.f - 0.5f) * scale, b = (float(k) * 16.f + 0.5f) * scale;
                cov += std::max(0.f, std::min(p0 + 1.f, b) - std::max(p0, a));
            }
            return std::min(1.f, cov);
        };
        const float cv = lineCover(float(i), sx), ch = lineCover(float(j), sy);
        const float grid = 0.045f * (1.f - (1.f - cv) * (1.f - ch));
        float r = 255.f * grid, g = r, b = r;
        const float dx = (float(i) + 0.5f - 0.5f * float(W)) / (0.75f * float(W)), dy = (float(j) + 0.5f - 1.1f * float(H)) / (0.75f * float(H));
        const float t = std::min(1.f, std::sqrt(dx * dx + dy * dy)), a = 0.32f * (1.f - t);
        r = r * (1.f - a) + float(acc >> 24) * (1.f - t) * a;
        g = g * (1.f - a) + float((acc >> 16) & 0xFF) * (1.f - t) * a;
        b = b * (1.f - a) + float((acc >> 8) & 0xFF) * (1.f - t) * a;
        // the rounded top corners
        float cover = 1.f;
        const int ci = i < W / 2 ? i : W - 1 - i;
        if (float(j) < R && float(ci) < R) {
            int in = 0;
            for (int s2 = 0; s2 < 16; ++s2) {
                const float px = float(ci) + (float(s2 % 4) + 0.5f) / 4.f, py = float(j) + (float(s2 / 4) + 0.5f) / 4.f;
                if (px >= R || py >= R || std::hypot(R - px, R - py) <= R) ++in;
            }
            cover = float(in) / 16.f;
        }
        auto c8 = [](float v) { return uint32_t(std::min(255.f, std::max(0.f, v + 0.5f))); };
        return c8(r) << 24 | c8(g) << 16 | c8(b) << 8 | uint32_t(cover * 255.f + 0.5f);
    });
}
// The footer mark: a white peak with the accent triangle in it (the demo's SVG, 40-unit box).
int markTex(int S, uint32_t acc) {
    char key[48];
    snprintf(key, sizeof(key), "m%d|%08x", S, acc);
    return gfx::make(key, S, S, [=](int i, int j) {
        static const float P1[][2] = {{20, 3}, {35, 30}, {27, 30}, {20, 17}, {13, 30}, {5, 30}};
        static const float P2[][2] = {{20, 23}, {24, 30}, {16, 30}};
        auto inside = [](const float (*p)[2], int n, float x, float y) {
            bool c = false;
            for (int a = 0, b = n - 1; a < n; b = a++)
                if ((p[a][1] > y) != (p[b][1] > y) && x < (p[b][0] - p[a][0]) * (y - p[a][1]) / (p[b][1] - p[a][1]) + p[a][0]) c = !c;
            return c;
        };
        gfx::Acc a;
        for (int s2 = 0; s2 < 16; ++s2) {
            const float x = (float(i) + (float(s2 % 4) + 0.5f) / 4.f) * 40.f / float(S), y = (float(j) + (float(s2 / 4) + 0.5f) / 4.f) * 40.f / float(S);
            if (inside(P2, 3, x, y)) a.add(acc | 0xFF, 1.f);
            else if (inside(P1, 6, x, y)) a.add(0xFFFFFFFF, 1.f);
        }
        return a.get(16.f);
    });
}

// A switch the demo's way: 2.05em x 1.1em track, .76em knob; em in demo px. Returns its width (window fraction).
float switchPill(float right, float cy, bool on, bool sel, float em) {
    const uint32_t acc = th::On ? th::On : accent();
    const float w = ux(em * 2.05f), h = uy(em * 1.1f), x = right - w, y = cy - h * 0.5f, k = em * 0.76f, inset = em * 0.17f;
    if (on) {
        halo(x, y, w, h, em * 0.55f, WithA(acc, 0x8C), em * 0.35f);
        rbox(x, y, w, h, em * 0.55f, acc);
    } else {
        rbox(x, y, w, h, em * 0.55f, 0x0B0B0DFF, sel ? 0x3A3A42FF : 0x2C2C32FF);
    }
    const float kx = on ? x + ux(em * 1.12f) : x + ux(inset);
    rbox(kx, cy - uy(k) * 0.5f, ux(k), uy(k), k * 0.5f, on ? 0xFFFFFFFF : sel ? 0x8A8992FF : th::Off);
    return w;
}
// A number row's slider the demo's way: a .222em track with a .78em knob, left edge x, width w; em in demo px. Whole
// pixels, so the knob keeps its shape and stays centred on the track wherever it stands.
void slider(const Item& it, float x, float cy, float w, bool sel, float em) {
    const uint32_t acc = th::On ? th::On : accent();
    float at = 0.f, from = 0.f;
    sliderAt(it, at, from);
    const int X0 = pxX(x), W = pxX(x + w) - X0, K = std::max(6, int(std::lround(upx(em * 0.78f))));
    int H = std::max(2, int(std::lround(upx(em * 0.222f))));
    if ((K - H) & 1) ++H;
    const int KY = int(std::lround(cy * g_winH - float(K) * 0.5f)), Y0 = KY + (K - H) / 2;
    auto knobX = [&](float q) { return X0 + int(std::lround(q * float(W - K))); };  // the knob's left edge
    const int kx = knobX(at), a = from > 0.f ? std::min(kx, knobX(from)) + K / 2 : X0, b = from > 0.f ? std::max(kx, knobX(from)) + K / 2 : kx + K / 2;
    const float r = float(H) * 0.5f;
    rboxPx(X0, Y0, X0 + W, Y0 + H, r, r, sel ? 0x3A3A42FF : 0x26262BFF, 0);
    if (b > a) {
        if (sel) halo(float(a) / g_winW, float(Y0) / g_winH, float(b - a) / g_winW, float(H) / g_winH, em * 0.111f, WithA(acc, 0x70), em * 0.3f);
        rboxPx(a, Y0, b, Y0 + H, r, r, acc, 0);
    }
    rboxPx(kx, KY, kx + K, KY + K, float(K) * 0.5f, float(K) * 0.5f, sel ? 0xFFFFFFFF : 0xC4C3CAFF, 0);
}
// A key in a rounded chip. align 0: x is the left edge, 2: the right edge. Returns the chip width.
float chip(const std::string& k, float x, float cy, int align, float fontPx, float padPx, float hPx, float rPx, uint32_t fill,
           uint32_t border, uint32_t col, float minWPx = 0.f) {
    const float w = std::max(ux(minWPx), estW(k, uy(fontPx)) + ux(padPx * 2.f + 2.f)), h = uy(hPx);
    const float x0 = align == 2 ? x - w : align == 1 ? x - w * 0.5f : x;
    rbox(x0, cy - h * 0.5f, w, h, rPx, fill, border);
    text(k, x0 + w * 0.5f, cy, uy(fontPx), col, 1);
    return w;
}
// The demo's EXP / N/A tag: an outline in a darker shade, the text in the colour. Returns its left edge.
float badge(const std::string& txt, float right, float cy, uint32_t col, bool na) {
    const float fs = 11.16f;
    const float w = estW(txt, uy(fs)) + ux(3.9f * 2.f + 2.f), h = uy(17.f), x0 = right - w;
    rbox(x0, cy - h * 0.5f, w, h, 2.8f, 0, na ? 0x2C2C32FF : shade(col, 0.5f));
    text(txt, x0 + w * 0.5f, cy, uy(fs), col, 1);
    return x0;
}
const char* const kPalTry[] = {"god mode", "nitrous", "weather", "noclip", "bodyguards"};
// where the menu, description, keybinds and hint bar were drawn (the search dims them)
struct Box { float x = 0, y = 0, w = 0, h = 0, r = 0; bool on = false; };
Box g_menuBox, g_descBox, g_kblBox, g_hintBox;
void dimBox(const Box& b) {
    if (b.on) rbox(b.x, b.y, b.w, b.h, b.r, 0x00000099);
}
void pxImgA(int t, int x, int y, int w, int h, float op) {
    if (t >= 0 && w > 0 && h > 0) drawImage(t, float(x) / g_winW, float(y) / g_winH, float(w) / g_winW, float(h) / g_winH, g_alpha * op);
}

// The demo's .hint: bottom right while the menu is open, each key in an accent-edged chip.
void drawHintBar() {
    g_hintBox.on = false;
    if (!settings.showHints) return;
    const uint32_t acc = accent();
    const float fs = 15.f, kfs = 13.2f, kpad = 5.3f, kh = 22.f, gapK = ux(2.f), gapPart = ux(12.f);
    struct Part { std::vector<std::string> keys; std::string label; };
    std::vector<Part> parts;
    if (!g_usingPad)
        parts = {{{"Q", "E"}, "Tabs"}, {{"\xE2\x86\x91\xE2\x86\x93"}, "Move"}, {{"\xE2\x86\x90\xE2\x86\x92"}, "Change"},
                 {{"/"}, "Search"}, {{keyName(hotkey(Hotkey::Menu))}, "Hide"}};
    else
        parts = {{{"LB", "RB"}, "Tabs"}};
    auto kw = [&](const std::string& k) { return estW(k, uy(kfs)) + ux(kpad * 2.f + 2.f); };
    float total = 0.f;
    for (size_t i = 0; i < parts.size(); ++i) {
        for (const auto& k : parts[i].keys) total += gapK + kw(k) + gapK;
        total += estW(i18n::tr(parts[i].label), uy(fs));
        if (i + 1 < parts.size()) total += gapPart;
    }
    const float padX = ux(12.f), padY = uy(6.75f), lineH = uy(23.25f);
    const float bw = total + padX * 2.f + ux(2.f), bh = lineH + padY * 2.f + uy(2.f);
    const float x0 = 1.f - 0.03f - bw, y0 = 1.f - 0.035f - bh, cy = y0 + bh * 0.5f;
    rbox(x0, y0, bw, bh, 6.f, 0x000000CC, 0x1C1C20FF);
    float fx = x0 + ux(1.f) + padX;
    for (const auto& p : parts) {
        for (const auto& k : p.keys) {
            fx += gapK;
            fx += chip(k, fx, cy, 0, kfs, kpad, kh, 3.3f, 0x000000FF, shade(acc, 0.6f), 0xFFFFFFFF) + gapK;
        }
        const std::string l = i18n::tr(p.label);
        text(l, fx, cy, uy(fs), 0xF2F1F4FF, 0);
        fx += estW(l, uy(fs)) + gapPart;
    }
    g_hintBox = {x0, y0, bw, bh, 6.f, true};
}

// The right side of a row, as the demo draws it: a switch, a slider and its number, "- Beside You -", a muted value, "›",
// with EXP / N/A tags just left of it. Returns where the label must end.
float g_rowW = 0.f;  // the selection box's width (the demo's .row), for the Multi value box
bool opensMore(const Item& it) {
    return it.onRight && (it.type == Type::Toggle || it.type == Type::Action) && (it.rightHint == i18n::tr("Settings") || it.rightHint == i18n::tr("Versions") ||
                                                                                  it.rightHint == "Settings" || it.rightHint == "Versions");
}
float drawValue(const Item& it, float right, float rowY, float cy, bool sel) {
    (void)rowY;
    const uint32_t acc = accent();
    const float gap = ux(10.8f);  // the row's .6em gap
    float end = right;
    if (it.badge == Badge::NA) return badge(i18n::tr("N/A"), right, cy, th::NA, true) - gap;
    if (opensMore(it)) {  // Right opens a page of its own: an arrow, as on links
        text("\xE2\x80\xBA", right, cy, th::TextRow, sel ? th::TextSel : 0x55545CFF, 2);
        end = right = right - estW("\xE2\x80\xBA", th::TextRow) - gap;
    }
    switch (it.type) {
    case Type::Toggle: {
        end = right - switchPill(right, cy, *it.b, sel, 18.f) - gap;
        if (it.numbered()) {  // its slider and number, left of the switch
            const std::string s = valueText(it);
            text(s, end, cy, th::TextRow, sel ? th::TextSel : th::TextDim, 2);
            const float tw = (g_rowW - ux(34.2f)) * 0.21f, tx = end - std::max(ux(50.4f), estW(s, th::TextRow)) - gap - tw;
            slider(it, tx, cy, tw, sel, 18.f);
            end = tx - gap;
        }
        break;
    }
    case Type::Int:
    case Type::Float: {  // .tr and .num: a track 21% of the row's inside wide, then the number in a 3.45em column
        const std::string s = valueText(it);
        text(s, right, cy, th::TextRow, sel ? th::TextSel : th::TextDim, 2);
        const float tw = (g_rowW - ux(34.2f)) * 0.21f, tx = right - std::max(ux(62.1f), estW(s, th::TextRow)) - gap - tw;
        slider(it, tx, cy, tw, sel, 18.f);
        end = tx - gap;
        break;
    }
    case Type::Step: {
        const std::string v = it.value ? it.value() : std::string(), s = "- " + fit(v.empty() ? i18n::tr("Next") : v, th::ListBoxW * 1.3f, th::TextRow) + " -";
        text(s, right, cy, th::TextRow, sel ? th::TextSel : th::TextDim, 2);
        end = right - estW(s, th::TextRow) - gap;
        break;
    }
    case Type::List: {
        const std::string s = "- " + fit(valueText(it), th::ListBoxW * 1.3f, th::TextRow) + " -";
        text(s, right, cy, th::TextRow, sel ? th::TextSel : th::TextDim, 2);
        end = right - estW(s, th::TextRow) - gap;
        break;
    }
    case Type::Multi:
    case Type::Acts: {  // .mbox: half the row wide, 1.4em tall, radius .35em, the options that are on in .88em
        const float bw = g_rowW * 0.5f, bh = uy(25.2f), bx0 = right - bw;
        const bool none = it.type == Type::Acts || multiOn(it) == 0;  // Acts: muted, they aren't "on"
        rbox(bx0, cy - bh * 0.5f, bw, bh, 6.3f, 0x0E0E11FF, sel ? shade(accent(), 0.45f) : 0x2C2C32FF);
        const float fs = th::TextRow * 0.88f;
        text(fit(valueText(it), bw - ux(21.6f), fs), bx0 + ux(10.8f), cy, fs, none ? (it.type == Type::Acts ? (sel ? 0xA9A8B0FF : 0x77767EFF) : 0x5B5A62FF) : sel ? th::TextSel : 0xD9D8DEFF, 0);
        end = bx0 - gap;
        break;
    }
    case Type::Colour: {  // a square of the colour, the size of a tick box
        const float sq = 20.7f, bx0 = right - ux(sq), by0 = cy - uy(sq * 0.5f);
        colourBox(bx0, by0, ux(sq), uy(sq), 5.4f, rgba(rgbOf(it.i ? *it.i : -1)), sel && g_pick.on);
        rbox(bx0, by0, ux(sq), uy(sq), 5.4f, 0, 0xFFFFFF2E);
        end = bx0 - gap;
        break;
    }
    case Type::Link: {
        text("\xE2\x80\xBA", right, cy, th::TextRow, sel ? th::TextSel : 0x55545CFF, 2);  // U+203A
        end = right - estW("\xE2\x80\xBA", th::TextRow) - gap;
        const std::string v = it.value ? it.value() : std::string();
        if (!v.empty()) {
            const std::string s = fit(v, th::ListBoxW + ux(20.f), th::TextRow);
            text(s, end, cy, th::TextRow, 0x77767EFF, 2);
            end -= estW(s, th::TextRow) + gap;
        }
        break;
    }
    case Type::Action:
    case Type::Info: {
        const std::string v = it.value ? it.value() : std::string();
        if (!v.empty()) {
            const std::string s = fit(v, th::ListBoxW + ux(20.f), th::TextRow);
            text(s, right, cy, th::TextRow, 0x77767EFF, 2);
            end = right - estW(s, th::TextRow) - gap;
        }
        break;
    }
    case Type::Sep: break;
    }
    if (it.badge == Badge::Exp) end = badge(i18n::tr("EXP"), end, cy, th::Exp ? th::Exp : acc, false) - gap;
    return end;
}

std::string breadcrumb(float maxW) {
    std::vector<std::string> parts;
    for (size_t i = 0; i < g_nav.size(); ++i)
        parts.push_back(i == 0 ? i18n::tr("HOME") : i18n::heading(get(g_nav[i].menu).title));
    auto join = [&](size_t from) {
        std::string s = from > 0 ? "... > " : "";
        for (size_t i = from; i < parts.size(); ++i) s += (i > from ? "  >  " : "") + parts[i];
        return s;
    };
    size_t first = 0;
    std::string s = join(first);
    while (first + 1 < parts.size() && estW(s, th::TextSmall) > maxW) s = join(++first);
    return fit(s, maxW, th::TextSmall);
}

void footerCell(const char* t, float x, float w, float cy, bool active) {
    text(t, x + w * 0.5f, cy, th::TextFooter, active ? th::TextDim : WithA(th::TextMuted, 0x70), 1);
}

// ---- Christmas (Limited) -------------------------------------------------------------------
namespace xmas {
constexpr uint32_t BannerTop = 0x7A1426FF, BannerBottom = 0x0D2617FF, Gold = 0xFFD36BFF;

float frac(float v) { return v - std::floor(v); }
float hash(int i) { return frac(std::sin(float(i) * 12.9898f) * 43758.5453f); }

// Snowflakes drifting down inside a box. The overlay repaints the whole screen-sized layer whenever the draw
// list changes, so the snow moves on a 20 Hz clock, not every frame: at most 20 repaints a second for it,
// and flakes this slow (12-30 px/s) still move about a pixel a step.
constexpr double kSnowHz = 20.0;
void snow(float x, float y, float w, float h, int count, uint32_t alpha) {
    const float t = float(std::floor(util::now() * kSnowHz) / kSnowHz);
    for (int i = 0; i < count; ++i) {
        const float speed = 0.10f + hash(i * 3 + 1) * 0.16f;
        const float fy = frac(hash(i) + t * speed);
        const float fx = frac(hash(i * 7 + 2) + 0.025f * std::sin(t * (0.8f + hash(i) * 0.9f) + float(i)));
        const float s = hash(i * 5 + 3) > 0.75f ? 3.f : 2.f;
        const uint32_t a = uint32_t(float(alpha) * (fy < 0.15f ? fy / 0.15f : fy > 0.85f ? (1.f - fy) / 0.15f : 1.f));
        rect(x + fx * w, y + fy * (h - PY(s)), PX(s), PY(s), WithA(0xFFFFFFFF, a));
    }
}

// Snow lying on the banner's top edge, with a few uneven drifts (without data\xmas: the rectangles).
void snowCap(float x, float y, float w) {
    rect(x, y, w, PY(3), 0xF4F8FFF0);
    const int n = std::max(6, int(w / PX(26)));
    for (int i = 0; i < n; ++i) {
        const float bw = PX(10.f + hash(i + 40) * 22.f), bh = PY(1.f + hash(i + 80) * 3.f);
        const float bx = x + (w - bw) * float(i) / float(n - 1);
        rect(bx, y + PY(3), bw, bh, 0xE8F0FFD8);
        rect(bx + bw * 0.2f, y + PY(3) + bh, bw * 0.6f, PY(1), 0xE8F0FF70);
    }
}

// ---- The holiday banner (0.11.0) ----------------------------------------------------------------------------------
// Pictures drawn for it (tools\gen_xmas_sprites.py, nothing downloaded), in Kerosene\xmas: two layers of snow (soft
// flakes far off, turning crystal flakes near), bokeh lights and twinkling stars behind the logo, two swags of string
// lights framing it with holly where they hang, snow with icicles on the top edge, and a candy-cane edge at the bottom.
// Everything moves on the snow's 20 Hz clock, so the overlay
// repaints at most 20 times a second for it, as before, and Snow off stops all of it (the lights stay lit, nothing
// moves: the menu is still). About 120 draws, sizes from the banner's height so they scale with the resolution. A
// missing picture: the plain rectangles above.
enum { Colours = 5 };  // red, gold, green, blue, white
struct Sprites {
    int flake[4], dot, bulb[Colours], glow[Colours], bokeh[3], star, holly[2], cap, stripe;
    bool ok = false;
};
const Sprites& sprites() {
    static Sprites s;
    static bool tried = false;
    if (tried) return s;
    tried = true;
    static const char* const kCol[Colours] = {"red", "gold", "green", "blue", "white"};
    int missing = 0;
    auto load = [&](const std::string& name) {
        const int t = loadTexture("xmas\\" + name + ".png");
        missing += t < 0;
        return t;
    };
    for (int i = 0; i < 4; ++i) s.flake[i] = load(util::fmt("flake_%d", i));
    s.dot = load("dot");
    for (int i = 0; i < Colours; ++i) {
        s.bulb[i] = load(std::string("bulb_") + kCol[i]);
        s.glow[i] = load(std::string("glow_") + kCol[i]);
    }
    s.bokeh[0] = load("bokeh_red");
    s.bokeh[1] = load("bokeh_gold");
    s.bokeh[2] = load("bokeh_green");
    s.star = load("star");
    s.holly[0] = load("holly_left");
    s.holly[1] = load("holly_right");
    s.cap = load("snowcap");
    s.stripe = load("stripe");
    s.ok = missing == 0;
    util::log(s.ok ? "xmas: the holiday banner's pictures loaded" : "xmas: %d picture(s) missing from Kerosene\\xmas: plain snow", missing);
    return s;
}
bool fancy() { return sprites().ok; }

// The clock everything moves on: the snow's 20 Hz steps, or still (0) with Snow off.
float clock(bool moving) { return moving ? float(std::floor(util::now() * kSnowHz) / kSnowHz) : 0.f; }

// The banner's box: the overlay doesn't clip, so every picture is kept inside it.
float g_bx = 0.f, g_by = 0.f, g_bw = 0.f, g_bh = 0.f;
// A picture `hh` tall (screen height units) whose source is aspect (w / h) wide, centred on cx, cy, moved in to stay
// inside the banner.
void sprite(int tex, float cx, float cy, float hh, float aspect, float opacity) {
    if (opacity <= 0.004f) return;
    const float ww = hh * aspect * (g_winH / g_winW);
    const float l = std::clamp(cx - ww * 0.5f, g_bx, std::max(g_bx, g_bx + g_bw - ww));
    const float t = std::clamp(cy - hh * 0.5f, g_by, std::max(g_by, g_by + g_bh - hh));
    drawImage(tex, l, t, ww, hh, std::min(1.f, opacity) * g_alpha);
}

// Behind the logo: bokeh lights drifting slowly, and stars twinkling.
void backdrop(float x, float y, float w, float bh, float t) {
    const Sprites& s = sprites();
    static const float kBokeh[6][4] = {  // x, y (of the banner), size (of its height), colour
        {0.10f, 0.55f, 0.70f, 1}, {0.33f, 0.35f, 0.55f, 0}, {0.52f, 0.62f, 0.62f, 2}, {0.70f, 0.38f, 0.50f, 1},
        {0.90f, 0.55f, 0.66f, 0}, {0.20f, 0.30f, 0.40f, 2}};
    for (int i = 0; i < 6; ++i) {
        const float* b = kBokeh[i];
        const float dx = 0.02f * std::sin(t * 0.11f + float(i) * 1.7f), dy = 0.05f * std::sin(t * 0.07f + float(i));
        const float a = 0.17f + 0.07f * std::sin(t * 0.35f + float(i) * 2.1f);
        sprite(s.bokeh[int(b[3])], x + (b[0] + dx) * w, y + (b[1] + dy) * bh, b[2] * bh, 1.f, a);
    }
    static const float kStars[8][3] = {{0.05f, 0.35f, 0.14f}, {0.16f, 0.18f, 0.10f}, {0.24f, 0.52f, 0.08f}, {0.38f, 0.20f, 0.09f},
                                       {0.63f, 0.16f, 0.10f}, {0.77f, 0.55f, 0.08f}, {0.86f, 0.22f, 0.13f}, {0.97f, 0.42f, 0.09f}};
    for (int i = 0; i < 8; ++i) {
        const float tw = std::max(0.f, std::sin(t * (0.9f + hash(i + 300) * 1.3f) + hash(i + 200) * 6.28f));
        const float a = t == 0.f ? 0.6f : 0.18f + 0.82f * tw * tw * tw;
        sprite(s.star, x + kStars[i][0] * w, y + kStars[i][1] * bh, kStars[i][2] * bh * (0.8f + 0.2f * tw), 1.f, a);
    }
}

// Snow: far soft flakes, and near crystal flakes turning as they fall (four drawings of a 60-degree turn).
void snowfall(float x, float y, float w, float bh, float t, bool nearLayer) {
    if (t == 0.f) return;
    const Sprites& s = sprites();
    const int n = nearLayer ? 9 : 24;
    for (int i = 0; i < n; ++i) {
        const int k = i + (nearLayer ? 100 : 0);
        const float speed = nearLayer ? 0.20f + hash(k * 3 + 1) * 0.12f : 0.07f + hash(k * 3 + 1) * 0.08f;
        const float fy = frac(hash(k) + t * speed);
        const float sway = (nearLayer ? 0.035f : 0.02f) * std::sin(t * (0.6f + hash(k) * 0.8f) + float(k));
        const float fx = frac(hash(k * 7 + 2) + sway);
        const float edge = fy < 0.12f ? fy / 0.12f : fy > 0.88f ? (1.f - fy) / 0.12f : 1.f;
        if (nearLayer) {
            const float size = (0.10f + hash(k * 5 + 3) * 0.06f) * bh;
            const int frame = int(t * (3.f + hash(k + 9) * 2.f) + float(k)) & 3;
            sprite(s.flake[frame], x + fx * w, y + size * 0.5f + fy * (bh - size), size, 1.f, 0.88f * edge);
        } else {
            const float size = (0.035f + hash(k * 5 + 3) * 0.03f) * bh;
            sprite(s.dot, x + fx * w, y + fy * bh, size, 1.f, 0.65f * edge);
        }
    }
}

// How a light shines: twinkling, chasing, then breathing, 7 s each; still (Snow off): lit.
float lit(int idx, float t) {
    switch (t == 0.f ? -1 : int(t / 7.f) % 3) {
        case 0: return hash(idx * 13 + int(t * 2.5f) * 7) > 0.35f ? 1.f : 0.15f;  // twinkle
        case 1: return ((idx + 100 - int(t * 6.f)) % 3) == 0 ? 1.f : 0.2f;         // chase
        case 2: return 0.55f + 0.45f * std::sin(t * 2.2f + float(idx) * 0.5f);      // breathe
        default: return 0.85f;
    }
}

// Two swags of string lights beside the logo, hung from holly at the top corners.
void lights(float x, float y, float w, float bh, float t) {
    const Sprites& s = sprites();
    constexpr int kPer = 5;
    constexpr float kBulbAspect = 28.f / 44.f;
    const float bulbH = 0.17f * bh, glowH = 0.46f * bh;
    const float wire = PY(1.6f) > 0.0012f * bh ? PY(1.6f) : 0.0012f * bh;
    int idx = 0;
    for (int side = 0; side < 2; ++side) {
        // beside the logo (the middle 52% of the banner), from holly at the top corners
        const float x0 = side ? 0.775f : 0.045f, x1 = side ? 0.955f : 0.225f, y0 = 0.17f, sag = 0.30f;
        // the wire: small squares along the curve
        constexpr int kDots = 26;
        for (int j = 0; j <= kDots; ++j) {
            const float u = float(j) / float(kDots), px = x + (x0 + (x1 - x0) * u) * w;
            const float py = y + (y0 + sag * 4.f * u * (1.f - u)) * bh;
            rect(px - PX(1.f), py - wire * 0.5f, PX(2.f), wire, 0x0E3A1CE6);
        }
        for (int j = 0; j < kPer; ++j, ++idx) {
            const float u = (float(j) + 0.5f) / float(kPer), px = x + (x0 + (x1 - x0) * u) * w;
            const float py = y + (y0 + sag * 4.f * u * (1.f - u)) * bh;
            const float on = lit(idx, t);
            const int c = idx % Colours;
            const float gcy = py + bulbH * 0.62f;
            sprite(s.glow[c], px, gcy, glowH, 1.f, 0.95f * on);
            sprite(s.bulb[c], px, py + bulbH * 0.5f, bulbH, kBulbAspect, 0.55f + 0.45f * on);
        }
    }
    constexpr float kHollyAspect = 144.f / 96.f;
    const float hollyH = 0.44f * bh;
    sprite(s.holly[0], x, y + 0.22f * bh, hollyH, kHollyAspect, 1.f);  // pushed in against the corners
    sprite(s.holly[1], x + w, y + 0.22f * bh, hollyH, kHollyAspect, 1.f);
}

// The snow and icicles on the top edge, and the candy cane along the bottom.
void edges(float x, float y, float w, float bh) {
    const Sprites& s = sprites();
    drawImage(s.cap, x, y, w, 0.21f * bh, g_alpha);
    const float sh = std::max(PY(3.f), 0.035f * bh), natural = sh * (512.f / 12.f) * (g_winH / g_winW);
    const int tiles = std::max(1, int(std::lround(w / natural)));  // whole tiles, a touch wider or narrower
    for (int i = 0; i < tiles; ++i) drawImage(s.stripe, x + w * float(i) / float(tiles), y + bh - sh, w / float(tiles), sh, g_alpha);
}
}  // namespace xmas

// Segoe UI Semibold's advances, space to "_", in thousandths of an em: section headings space every letter by its own width
// (with one average width the letters of AMMO ran into each other).
const short kCapAdv[] = {275, 304, 438, 591, 555, 840, 715, 258, 332, 332, 434, 694, 241, 402, 241, 414, 555, 402, 555, 555, 576, 555,
                         558, 536, 555, 558, 241, 241, 694, 694, 694, 444, 955, 671, 604, 621, 717, 518, 502, 697, 735, 292, 396, 611,
                         489, 924, 767, 756, 584, 756, 623, 544, 552, 703, 642, 966, 619, 577, 587, 332, 405, 332, 694, 415};
float heading(const std::string& s, float cx, float cy, float size, uint32_t col, float gapPx, bool draw = true) {
    float total = 0.f;
    std::vector<std::pair<std::string, float>> ch;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const size_t n = (c & 0x80) == 0 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
        const std::string one = s.substr(i, n);
        const float a = (c >= 32 && c < 96 ? kCapAdv[c - 32] * 0.001f * size * (g_winH / g_winW) : estW(one, size)) + PX(gapPx);
        ch.push_back({one, a});
        total += a;
        i += n;
    }
    total -= PX(gapPx);
    if (draw) {
        float px = cx - total * 0.5f;
        for (const auto& [one, a] : ch) {
            if (one != " ") text(one, px + (a - PX(gapPx)) * 0.5f, cy, size, col, 1);
            px += a;
        }
    }
    return total;
}

// Letter-spaced text ("V I C E", "G E N E R A L"), centred on cx. Returns its width.
float spaced(const std::string& s, float cx, float cy, float size, uint32_t col, float gapPx, bool draw = true) {
    float total = 0.f;
    std::vector<float> adv;
    for (char c : s) {
        const float a = estW(std::string(1, c), size) + PX(gapPx);
        adv.push_back(a);
        total += a;
    }
    total -= PX(gapPx);
    if (draw) {
        float px = cx - total * 0.5f;
        for (size_t i = 0; i < s.size(); ++i) {
            text(std::string(1, s[i]), px + adv[i] * 0.5f - PX(gapPx) * 0.5f, cy, size, col, 1);
            px += adv[i];
        }
    }
    return total;
}

void hairBox(float x, float y, float w, float h, uint32_t c) {
    rect(x, y, w, PY(1), c);
    rect(x, y + h - PY(1), w, PY(1), c);
    rect(x, y, PX(1), h, c);
    rect(x + w - PX(1), y, PX(1), h, c);
}

void keyChip(const char* k, float x, float cy, int align) {
    const float w = estW(k, th::TextFooter) + PX(10), h = PY(15);
    const float x0 = align == 0 ? x : x - w;
    hairBox(x0, cy - h * 0.5f, w, h, 0x26262BFF);
    text(k, x0 + w * 0.5f, cy, th::TextFooter - 0.001f, 0x6C6B73FF, 1);
}

// The Multi row's dropdown, as the demo's .drop: 62% of the row wide, right-aligned under it (above it when there's no
// room below), .3em padding, 1.8em rows with a 1em tick box; All on top with a rule under it.
void drawDrop(const Item& it, const Box& row) {
    const uint32_t acc = accent();
    const int n = int(it.opts.size());
    const float pad = uy(5.4f), oh = uy(32.4f);
    const float w = row.w * 0.5f, x = row.x + row.w - ux(16.2f) - w;
    const float h = pad * 2.f + oh * float(n);
    float y = row.y + row.h + uy(3.6f);
    if (y + h > 1.f - uy(8.f)) y = std::max(uy(8.f), row.y - uy(3.6f) - h);
    glowBox(x, y, w, h, 9.9f, 0.f, 36.f, 0x000000CC, 14.4f);
    rbox(x, y, w, h, 9.9f, 0x0C0C0EFF, 0x26262BFF);
    const float fs = th::TextRow * 0.94f, ox = x + ux(5.4f), ow = w - ux(10.8f);
    float ry = y + pad;
    for (int k = 1; k <= n; ++k) {
        const bool hl = g_drop.sel == k;
        if (hl) rbox(ox, ry, ow, oh, 6.3f, shade(acc, 0.13f), shade(acc, 0.4345f));
        const float cy = ry + oh * 0.5f, lx = ox + ux(12.6f);
        const bool lit = it.type == Type::Multi && it.bs[size_t(k - 1)] && *it.bs[size_t(k - 1)];
        const std::string& lab = it.opts[size_t(k - 1)];
        float rx = ox + ow - ux(12.6f);
        if (it.optExp[size_t(k - 1)] && it.badge != Badge::Exp) rx = badge(i18n::tr("EXP"), rx, cy, th::Exp ? th::Exp : acc, false) - ux(7.2f);
        text(fit(lab, rx - lx, fs), lx, cy, fs, lit ? (acc | 0xFF) : hl ? th::TextSel : 0x8A8992FF, 0);
        ry += oh;
    }
}

// The picker's images, each made once: the shades (laid over the plain hue: white from the left, black from the bottom,
// its corners cut in the popup's colour), the row of hues, the round knob and the cursor.
int shadeTex(int W, int H, float R) {
    return gfx::make(util::fmt("pkshade|%d|%d|%.2f", W, H, R), W, H, [=](int i, int j) {
        const float white = 1.f - (float(i) + 0.5f) / float(W), black = (float(j) + 0.5f) / float(H);
        float a = 1.f - (1.f - white) * (1.f - black), g = a > 0.f ? white * (1.f - black) / a : 0.f;
        const float px = std::min(float(i) + 0.5f, float(W - i) - 0.5f), py = std::min(float(j) + 0.5f, float(H - j) - 0.5f);
        const float out = px < R && py < R ? std::max(0.f, std::min(1.f, std::hypot(R - px, R - py) - R + 0.5f)) : 0.f;
        const float bgc[3] = {12.f / 255.f, 12.f / 255.f, 14.f / 255.f}, fa = out + a * (1.f - out);  // the popup over it
        uint32_t c = uint32_t(std::lround(fa * 255.f));
        for (int k = 0; k < 3; ++k) {
            const float v = fa > 0.f ? (bgc[k] * out + g * a * (1.f - out)) / fa : 0.f;
            c |= uint32_t(std::lround(std::min(1.f, v) * 255.f)) << (24 - 8 * k);
        }
        return c;
    });
}
int hueTex(int W, int H, float R) {
    return gfx::make(util::fmt("pkhue|%d|%d|%.2f", W, H, R), W, H, [=](int i, int j) {
        const float px = std::min(float(i) + 0.5f, float(W - i) - 0.5f), py = std::min(float(j) + 0.5f, float(H - j) - 0.5f);
        const float in = px < R && py < R ? std::max(0.f, std::min(1.f, R - std::hypot(R - px, R - py) + 0.5f)) : 1.f;
        return fromHsv((float(i) + 0.5f) / float(W) * 359.9f, 1.f, 1.f) << 8 | uint32_t(std::lround(in * 255.f));
    });
}
int knobTex(int S, float r0, float r1, float r2) {  // white from r0 to r1, a dark edge to r2
    return gfx::make(util::fmt("pkknob|%d|%.2f|%.2f|%.2f", S, r0, r1, r2), S, S, [=](int i, int j) {
        gfx::Acc a;
        for (int sy = 0; sy < 4; ++sy)
            for (int sx = 0; sx < 4; ++sx) {
                const float d = std::hypot(float(i) + (float(sx) + 0.5f) / 4.f - float(S) / 2.f, float(j) + (float(sy) + 0.5f) / 4.f - float(S) / 2.f);
                if (d >= r0 && d < r1) a.add(0xFFFFFFFF, 1.f);
                else if (d >= r1 && d < r2) a.add(0x000000AA, 1.f);
            }
        return a.get(16.f);
    });
}
int cursorTex(int W, int H) {  // the demo's arrow, 23 x 33 units, its tip at 1.5, 1.5
    return gfx::make(util::fmt("pkcursor|%d|%d", W, H), W, H, [=](int i, int j) {
        static const float P[7][2] = {{1.5f, 1.5f}, {1.5f, 26.5f}, {7.4f, 21.f}, {11.3f, 30.2f}, {15.6f, 28.4f}, {11.8f, 19.5f}, {20.f, 19.5f}};
        gfx::Acc a;
        for (int sy = 0; sy < 4; ++sy)
            for (int sx = 0; sx < 4; ++sx) {
                const float x = (float(i) + (float(sx) + 0.5f) / 4.f) * 23.f / float(W), y = (float(j) + (float(sy) + 0.5f) / 4.f) * 33.f / float(H);
                bool in = false;
                float d = 99.f;  // to the outline
                for (int k = 0, l = 6; k < 7; l = k++) {
                    const float x0 = P[l][0], y0 = P[l][1], x1 = P[k][0], y1 = P[k][1];
                    if ((y0 > y) != (y1 > y) && x < (x1 - x0) * (y - y0) / (y1 - y0) + x0) in = !in;
                    const float dx = x1 - x0, dy = y1 - y0, t = std::max(0.f, std::min(1.f, ((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy)));
                    d = std::min(d, std::hypot(x - x0 - dx * t, y - y0 - dy * t));
                }
                if (d <= 1.f) a.add(0x000000FF, 1.f);
                else if (in) a.add(0xFFFFFFFF, 1.f);
            }
        return a.get(16.f);
    });
}

// The Colour row's picker, as the demo's .pick, under the value box: the shades of the hue, the hues, the presets.
void drawPick(const Item& it, const Box& row) {
    const uint32_t acc = accent();
    const Pick& p = g_pick;
    const float padX = ux(10.9f), padY = uy(10.9f), gap = uy(10.8f), sh = uy(144.f), hh = uy(14.4f), ph = uy(17.64f);
    const float w = row.w * 0.5f, x = row.x + row.w - ux(16.2f) - w;
    const float h = padY * 2.f + sh + gap + hh + gap + ph;
    float y = row.y + row.h + uy(3.6f);
    if (y + h > 1.f - uy(8.f)) y = std::max(uy(8.f), row.y - uy(3.6f) - h);
    glowBox(x, y, w, h, 9.9f, 0.f, 36.f, 0x000000CC, 14.4f);
    rbox(x, y, w, h, 9.9f, 0x0C0C0EFF, 0x26262BFF);
    const float ix = x + padX, iw = w - padX * 2.f, sy = y + padY, hy = sy + sh + gap, py = hy + hh + gap;
    g_pickBox = {true, x, y, w, h, ix, iw, sy, sh, hy, hh, py, ph};
    auto ring = [&](float ry, float rh) {  // the part the keys are on
        for (float o : {3.6f, 2.6f}) rbox(ix - ux(o), ry - uy(o), iw + ux(o * 2.f), rh + uy(o * 2.f), 6.3f + o, 0, acc);
    };
    auto knob = [&](float cx, float cy, uint32_t fill) {
        const float r = upx(7.2f);
        const int S = int(std::ceil(upx(10.8f))) * 2 + 2, X = pxX(cx), Y = pxY(cy), n = int(std::ceil(r));
        for (int j = -n; j < n; ++j) {  // a disc of single rows; the white ring covers its edge
            const float dy = float(j) + 0.5f, rr = r + 0.7f;
            if (std::fabs(dy) >= rr) continue;
            const int half = int(std::sqrt(rr * rr - dy * dy));
            pxRect(X - half, Y + j, half * 2, 1, fill);
        }
        pxImg(knobTex(S, r, upx(9.18f), upx(10.8f)), X - S / 2, Y - S / 2, S, S);
    };
    if (!p.byMouse) ring(p.line == 0 ? sy : p.line == 1 ? hy : py, p.line == 0 ? sh : p.line == 1 ? hh : ph);
    const int X0 = pxX(ix), X1 = pxX(ix + iw), Y0 = pxY(sy), Y1 = pxY(sy + sh), H0 = pxY(hy), H1 = pxY(hy + hh);
    const uint32_t pure = rgba(fromHsv(p.h, 1.f, 1.f));
    pxRect(X0, Y0, X1 - X0, Y1 - Y0, pure);
    pxImg(shadeTex(X1 - X0, Y1 - Y0, upx(6.3f)), X0, Y0, X1 - X0, Y1 - Y0);
    pxImg(hueTex(X1 - X0, H1 - H0, upx(6.3f)), X0, H0, X1 - X0, H1 - H0);
    const float sq = 14.f, slot = (iw - ux(3.6f) - ux(sq)) / float(kPresetCount - 1), cy = py + ph * 0.5f;
    for (int i = 0; i < kPresetCount; ++i) {
        const float sx = ix + ux(1.8f) + slot * float(i);
        if (i == p.preset) rbox(sx - ux(2.8f), cy - uy(sq * 0.5f + 2.8f), ux(sq + 5.6f), uy(sq + 5.6f), 5.4f, 0, 0xFFFFFFFF);
        rbox(sx, cy - uy(sq * 0.5f), ux(sq), uy(sq), 3.6f, rgba(i == 0 ? rgbOf(-1) : kPresetRgb[i]), 0x00000066);
    }
    knob(ix + iw * p.h / 360.f, hy + hh * 0.5f, pure);
    knob(ix + iw * p.s, sy + sh * (1.f - p.v), rgba(rgbOf(*it.i)));
}
void drawCursor(const mouse::State& m) {
    if (!m.draw) return;
    const int W = int(std::lround(upx(20.7f))), H = int(std::lround(upx(29.7f)));
    pxImg(cursorTex(W, H), pxX(m.x) - int(std::lround(upx(1.35f))), pxY(m.y) - int(std::lround(upx(1.35f))), W, H);
}

// The VICE menu, drawn to the design demo's measurements at 1080p: an 11 px rounded box on pure black with an
// accent glow, the gridded banner, text tabs on Q / E, 36 px rows, a counter footer and the description box.
// Custom themes still set the colours, sizes and images.
void drawMenu() {
    if (g_nav.empty()) return;
    ensureTheme();
    watchTheme();
    const uint32_t acc = accent(), acc2 = accent2();
    const uint32_t selc = th::Sel ? th::Sel : acc;
    const float ease = 1.f - (1.f - g_fade) * (1.f - g_fade);
    g_alpha = ease;
    const float x = settings.x - (1.f - ease) * ux(12.f), w = settings.width;
    float y = settings.y;
    Frame& f = g_nav.back();
    Menu& m = get(f.menu);
    const int n = int(m.items.size());
    const float menuTop = y;
    const bool builtinXmas = settings.accent == kChristmasAccent;
    const bool snowOn = (builtinXmas || g_look.snow) && settings.snow;
    const float R = 10.8f, Rin = 9.8f;  // .menu border-radius .6em; the inside, within the 1 px border
    const uint32_t glowCol = (th::Glow & 0xFF) ? th::Glow : WithA(acc, 0x8C);  // --glow: the accent at 55 %
    const uint32_t border = (th::Border & 0xFF) ? th::Border : 0x1C1C20FF;
    const float bx = ux(1.f), by = uy(1.f);  // the border sits outside x / w

    // 0. Shadows under the box (its height is known from last frame): 0 1.2em 3em #000c, 0 0 2.5em -.6em glow
    static float s_lastH = 0.5f;
    if (th::GlowPx > 0.f) {
        glowBox(x - bx, y - by, w + bx * 2.f, s_lastH + by * 2.f, R, -10.8f, 45.f, glowCol);
        glowBox(x - bx, y - by, w + bx * 2.f, s_lastH + by * 2.f, R, 0.f, 54.f, 0x000000CC, 21.6f);
    }
    bool top = true;  // the first section takes the rounded top corners

    // 1. Banner: black, a faint grid, the accent glowing up from the bottom, the wordmark
    if (settings.showLogo) {
        const int vb = -1;  // the drawn VICE wordmark, as in the design demo (vice_banner.png is no longer used)
        const float bh = th::BannerH;
        g_bannerDrawnH = bh;
        const bool custom = builtinXmas || g_look.banner >= 0 || th::BannerTop != 0x000000FFu || th::BannerBottom != 0x000000FFu;
        if (custom) {
            rbox(x, y, w, bh, Rin, builtinXmas ? xmas::BannerTop : th::BannerTop, 0, 1);
            vgrad(x, y + uy(Rin), w, bh - uy(Rin), builtinXmas ? xmas::BannerTop : th::BannerTop, builtinXmas ? xmas::BannerBottom : th::BannerBottom);
            if (g_look.banner >= 0) drawImage(g_look.banner, x, y, w, bh, g_alpha * g_look.bannerAlpha);
            vgrad(x, y + bh * 0.45f, w, bh * 0.55f, WithA(acc2, 0x00), WithA(acc2, 0x2A));
        } else {
            const int X0 = pxX(x), Y0 = pxY(y), W = pxX(x + w) - X0, H = pxY(y + bh) - Y0;
            pxImg(bannerTex(W, H, acc, upx(Rin)), X0, Y0, W, H);
        }
        if (snowOn) xmas::snow(x, y, w, bh, 34, 0xC8);
        if (vb >= 0) {
            drawImage(vb, x, y, w, bh, g_alpha);
        } else if (g_look.logo >= 0) {
            float lh = bh * 0.62f * g_look.logoScale, lw = lh * g_look.logoAspect * (g_winH / g_winW);
            if (lw > w * 0.80f) { lw = w * 0.80f; lh = lw / (g_look.logoAspect * (g_winH / g_winW)); }
            drawImage(g_look.logo, SnapX(x + (w - lw) * 0.5f), SnapY(y + (bh - lh) * 0.5f), lw, lh, g_alpha);
        } else {
            // Sora 800 at 2.6em (46.8 px), tracking .32em; Segoe is narrower, so the gaps make up the width
            const float cx = x + w * 0.5f, cy = y + bh * 0.5f, size = uy(46.8f), gap = upx(15.f);
            for (int ring = 0; ring < 2; ++ring) {  // text-shadow: 0 0 .35em glow, 0 0 1.2em glow
                const float r = ring ? 9.f : 3.f;
                const uint32_t a = ring ? 0x07 : 0x14;
                for (int k = 0; k < 12; ++k) {
                    const float ang = float(k) * 0.5235988f;
                    spaced("VICE", cx + ux(r * std::cos(ang)), cy + uy(r * std::sin(ang)), size, WithA(acc, a), gap);
                }
            }
            for (float dx : {-0.8f, 0.f, 0.8f}) spaced("VICE", cx + ux(dx), cy, size, 0xFFFFFFFF, gap);  // heavier strokes
        }
        if (snowOn) xmas::snowCap(x, y, w);
        // ::after: a 1 px line 12% in from each side, transparent - accent - transparent, glowing
        const float lx = x + w * 0.12f, lw = w * 0.38f, ly = y + bh - by;
        hgrad(lx, ly - uy(3.f), lw, uy(3.f), WithA(acc, 0), WithA(acc, 0x1A));
        hgrad(lx + lw, ly - uy(3.f), lw, uy(3.f), WithA(acc, 0x1A), WithA(acc, 0));
        hgrad(lx, ly, lw, by, WithA(acc, 0), acc);
        hgrad(lx + lw, ly, lw, by, acc, WithA(acc, 0));
        y += bh;
        top = false;
    }

    // 2. Tabs: the section's pages on Q / E (LB / RB); deeper pages show "Parent › Page" as one tab
    const float tabsH = th::TitleH;
    if (top) rbox(x, y, w, tabsH, Rin, th::TitleBar, 0, 1);
    else rect(x, y, w, tabsH, th::TitleBar);
    top = false;
    rect(x, y + tabsH - by, w, by, th::CrumbBar);
    {
        const float cy = y + (tabsH - by) * 0.5f, ts = th::TextRow;
        const Tabs tabs = currentTabs();
        const float ubot = y + tabsH;  // the underline: 2 px, its bottom 1 px below the tab (over the hairline)
        auto underline = [&](float cx, float tabW) {  // the tab clips the lower half: a 1 px line, its glow above it
            const float uw = tabW * 0.56f, ly = ubot - by * 2.f;
            vgrad(cx - uw * 0.5f, ly - uy(6.f), uw, uy(6.f), WithA(acc, 0x0E), WithA(acc, 0x36));
            rect(cx - uw * 0.5f, ly, uw, by, acc);
        };
        const float pad = ux(5.4f);  // .tabs padding 0 .3em
        if (tabs.labels.size() >= 2 && tabs.active >= 0) {
            const char* kl = g_usingPad ? (util::padFamily() == 1 ? "L1" : util::padFamily() == 2 ? "L" : "LB") : "Q";
            const char* kr = g_usingPad ? (util::padFamily() == 1 ? "R1" : util::padFamily() == 2 ? "R" : "RB") : "E";
            // .kq: 600 .68em, #55545c on a #232328 outline
            const float wl = chip(kl, x + pad, cy, 0, 12.24f, 4.9f, 21.f, 3.7f, 0, 0x232328FF, 0x55545CFF);
            const float wr = chip(kr, x + w - pad, cy, 2, 12.24f, 4.9f, 21.f, 3.7f, 0, 0x232328FF, 0x55545CFF);
            const float l = x + pad + wl, r = x + w - pad - wr, avail = r - l;
            const int nt = int(tabs.labels.size());
            std::vector<float> tabW(static_cast<size_t>(nt), 0.f);
            for (int i = 0; i < nt; ++i) tabW[size_t(i)] = estW(tabs.labels[size_t(i)], ts) + ux(19.8f);  // padding .55em
            const int act = std::max(0, tabs.active);
            int a = 0, b = 0;
            auto widthOf = [&](int from, int to) { float s = 0.f; for (int i = from; i < to; ++i) s += tabW[size_t(i)]; return s; };
            for (a = 0; a <= act; ++a) {
                b = a;
                while (b < nt && widthOf(a, b + 1) <= avail) ++b;
                if (b > act) break;
            }
            a = std::min(a, act);
            if (b <= a) b = a + 1;
            const float used = widthOf(a, b), extra = (avail - used) / float(b - a);
            // where each tab belongs; the ones that don't fit stand past the ends, out of sight
            const float grow = std::max(0.f, extra);
            std::vector<TabSlide::Tab> goal(static_cast<size_t>(nt));
            float tx = l - x - widthOf(0, a);
            for (int i = 0; i < nt; ++i) {
                const float ww = tabW[size_t(i)] + (i >= a && i < b ? grow : 0.f);
                goal[size_t(i)] = {tx + ww * 0.5f, i == tabs.active ? 1.f : 0.f};
                tx += ww;
            }
            const float goalX = goal[size_t(act)].cx, goalW = tabW[size_t(act)] + grow;
            TabSlide& sl = g_tabSlide;
            if (sl.key != tabs.targets || sl.now.size() != goal.size()) {
                sl.key = tabs.targets;
                sl.t = 1.f;
            } else if (sl.active != tabs.active) {  // from wherever they are now, also in the middle of a slide
                sl.from = sl.now;
                sl.fromX = sl.nowX;
                sl.fromW = sl.nowW;
                sl.t = 0.f;
            }
            sl.active = tabs.active;
            if (sl.t >= 1.f) {
                sl.now = goal;
                sl.nowX = goalX;
                sl.nowW = goalW;
            } else {
                const float u = 1.f - sl.t, p = 1.f - u * u * u;
                auto mix = [p](float from, float to) { return from + (to - from) * p; };
                for (size_t i = 0; i < goal.size(); ++i) sl.now[i] = {mix(sl.from[i].cx, goal[i].cx), mix(sl.from[i].on, goal[i].on)};
                sl.nowX = mix(sl.fromX, goalX);
                sl.nowW = mix(sl.fromW, goalW);
            }
            for (int i = 0; i < nt; ++i) {
                const bool fits = i >= a && i < b;
                if (!fits && sl.t >= 1.f) continue;
                const TabSlide::Tab& tb = sl.now[size_t(i)];
                std::string lab = fit(tabs.labels[size_t(i)], tabW[size_t(i)] + (fits ? grow : 0.f) - ux(8.f), ts);
                float cx = x + tb.cx;
                if (sl.t < 1.f) {  // letters sliding past an end of the strip are left out: there's no clipping here
                    const float x0 = cx - estW(lab, ts) * 0.5f;
                    float pen = x0, from = x0, to = x0;
                    std::string in;
                    for (size_t k = 0; k < lab.size();) {
                        size_t len = 1;
                        while (k + len < lab.size() && (static_cast<unsigned char>(lab[k + len]) & 0xC0) == 0x80) ++len;
                        const std::string one = lab.substr(k, len);
                        const float end = pen + estW(one, ts);
                        if (pen >= l && end <= r) {
                            if (in.empty()) from = pen;
                            in += one;
                            to = end;
                        }
                        pen = end;
                        k += len;
                    }
                    if (in.empty()) continue;
                    lab = in;
                    cx = (from + to) * 0.5f;
                }
                text(lab, cx, cy, ts, LerpColor(0x77767EFF, th::TextSel, tb.on), 1);
            }
            underline(x + sl.nowX, sl.nowW);
            if (a > 0) text("\xE2\x80\xB9", l + ux(2.f), cy, ts, 0x55545CFF, 0);
            if (b < nt) text("\xE2\x80\xBA", r - ux(2.f), cy, ts, 0x55545CFF, 2);
        } else {
            g_tabSlide.key.clear();  // one tab: the next section starts in place
            std::string title;
            if (g_nav.size() == 1) title = i18n::tr("Main menu");
            else if (g_nav.size() == 2) title = i18n::tr(m.title);
            else {  // the last two pages of the path
                auto nm = [&](size_t i) { const Menu& pm = get(g_nav[i].menu); return i18n::tr(pm.tabName.empty() ? pm.title : pm.tabName); };
                title = nm(g_nav.size() - 2) + "  \xE2\x80\xBA  " + nm(g_nav.size() - 1);
            }
            const float tabW = w - pad * 2.f;
            text(fit(title, tabW - ux(16.f), ts), x + w * 0.5f, cy, ts, th::TextSel, 1);
            underline(x + w * 0.5f, tabW);
        }
        y += tabsH;
    }

    // 3. Rows: 36 px, sections 26 px, .35em of black above and below
    Box dropAt{};  // the open Multi row: its dropdown is drawn last, over everything
    if (!dropItem()) g_drop.on = false;
    if (g_pick.on && !pickItem()) pickClose();
    Box pickAt{};  // the open Colour row: its picker is drawn last too
    const int vis = std::min(n, th::MaxVisible);
    const float bodyPad = uy(6.3f), sepH = uy(25.92f);
    std::vector<float> off(static_cast<size_t>(std::max(vis, 1)) + 1, 0.f);
    for (int i = 0; i < vis; ++i) {
        const Item& it = m.items[size_t(f.top + i)];
        off[size_t(i) + 1] = off[size_t(i)] + (it.type == Type::Sep ? sepH : th::RowH);
    }
    const float rowsH = vis > 0 ? off[size_t(vis)] : th::RowH;
    const float listH = rowsH + bodyPad * 2.f;
    const bool scroll = n > th::MaxVisible;
    rect(x, y, w, listH, th::Panel);
    if (g_look.background >= 0) drawImage(g_look.background, x, y, w, listH, g_alpha * g_look.backgroundAlpha);
    const float ry = y + bodyPad;
    if (n == 0) {
        text(i18n::tr(m.filter.empty() ? "(empty)" : "(no matches)"), x + w * 0.5f, ry + th::RowH * 0.5f, th::TextRow, th::TextMuted, 1);
    } else {
        // .row: margin 0 .5em 0 .35em, padding 0 .9em 0 1em
        const float sx = x + ux(6.3f), sw = w - ux(6.3f) - ux(9.f);
        g_rowW = sw;
        {
            const int k = std::max(0, std::min(vis - 1, int(std::floor(g_hl))));
            const float t = std::max(0.f, std::min(1.f, g_hl - float(k)));
            const float hy = ry + off[size_t(k)] + t * (off[size_t(std::min(vis, k + 1))] - off[size_t(k)]);
            const float hh = th::RowH;
            if (g_look.selection >= 0) drawImage(g_look.selection, sx, hy, sw, hh, g_alpha * g_look.selectionAlpha);
            else rbox(sx, hy, sw, hh, 6.3f, shade(selc, 0.13f), shade(selc, 0.4345f));  // 13% fill, 35% inset line
            if (g_look.selBar) {  // ::before: 2 px at .3em, .45em from top and bottom, glowing
                const float bxx = sx + ux(5.4f), byy = hy + uy(8.1f), bhh = hh - uy(16.2f);
                halo(bxx, byy, ux(2.f), bhh, 1.f, WithA(selc, 0x5C), 5.f);
                rbox(bxx, byy, ux(2.f), bhh, 1.f, selc);
            }
        }
        const float right = sx + sw - ux(16.2f);
        for (int i = 0; i < vis; ++i) {
            const int idx = f.top + i;
            const Item& it = m.items[size_t(idx)];
            const bool sel = idx == f.sel;
            const float rowY = ry + off[size_t(i)], rh = off[size_t(i) + 1] - off[size_t(i)], cy = rowY + rh * 0.5f;
            if (it.type == Type::Sep) {  // .sep: 600 .72em, tracking .22em, hairlines either side, padding 0 1.3em
                const std::string lab = util::upper(it.label);
                const float fs = uy(12.96f), trk = upx(2.85f);
                const float lw = heading(lab, 0, 0, fs, 0, trk, false);
                const float cx = x + w * 0.5f, gap = ux(10.4f), l0 = x + ux(16.85f), r1 = x + w - ux(16.85f);
                heading(lab, cx, cy, fs, 0x5F5E66FF, trk);
                rect(l0, cy, std::max(0.f, cx - lw * 0.5f - gap - l0), by, 0x1D1D22FF);
                const float r0 = cx + lw * 0.5f + gap;
                rect(r0, cy, std::max(0.f, r1 - r0), by, 0x1D1D22FF);
                continue;
            }
            if (!sel && (idx & 1) && g_look.stripes && (th::RowStripe & 0xFF)) rect(sx, rowY, sw, rh, th::RowStripe);
            float lx = sx + ux(18.f);
            if (!it.icon.empty()) {
                const int ic = iconTex(it.icon);
                if (ic >= 0) {
                    const int S = int(std::lround(upx(20.7f)));
                    pxImgA(ic, pxX(lx), pxY(cy) - S / 2, S, S, sel ? 1.f : 0.54f);
                    lx = sx + ux(52.2f);
                }
            }
            const float end = drawValue(it, right, rowY, cy, sel);
            if (sel && it.drops() && g_drop.on) dropAt = {sx, rowY, sw, rh, 0.f, true};
            if (sel && it.type == Type::Colour && g_pick.on) pickAt = {sx, rowY, sw, rh, 0.f, true};
            uint32_t col = it.badge == Badge::NA ? 0x5B5A62FF : sel ? th::TextSel : th::Text;
            if (it.type == Type::Info && !sel) col = 0x8A8992FF;
            // NEW tags: an outlined pill after the name (the row, or the new page it opens), else a dot (something new further in).
            const bool linkTarget = it.type == Type::Link && it.target >= 0 && it.target < int(g_menus.size());
            const bool isNew = rowIsNew(f.menu, it) || (linkTarget && pageIsNew(it.target));
            const bool pill = isNew && estW(it.label, th::TextRow) + estW(i18n::tr("NEW"), uy(11.16f)) + ux(9.8f + 8.f) <= end - lx;  // no room: a dot
            const bool dot = !pill && (isNew || (linkTarget && tagsOn() && pageHasNewInside(it.target)));
            const std::string newTxt = pill ? i18n::tr("NEW") : std::string();
            const float tagW = pill ? estW(newTxt, uy(11.16f)) + ux(9.8f + 8.f) : dot ? ux(13.f) : 0.f;
            const std::string shown = fit(it.label, end - lx - tagW, th::TextRow);
            text(shown, lx, cy, th::TextRow, col, 0);
            if (pill) badge(newTxt, lx + estW(shown, th::TextRow) + tagW, cy, th::New ? th::New : acc, false);
            else if (dot) rbox(lx + estW(shown, th::TextRow) + ux(8.f), cy - uy(2.5f), ux(5.f), uy(5.f), 2.5f, th::New ? th::New : acc);
        }
        if (scroll) {  // .bar: 2 px, .18em from the right, .5em from the top and bottom; the thumb glows
            const float tx = x + w - ux(3.24f) - ux(2.f), ty = y + uy(9.f), tH = listH - uy(18.f);
            const float thumbH = std::max(uy(18.f), tH * float(vis) / float(n));
            const float thumbY = ty + (tH - thumbH) * float(f.top) / float(std::max(1, n - vis));
            rbox(tx, ty, ux(2.f), tH, 1.f, th::Track);
            halo(tx, thumbY, ux(2.f), thumbH, 1.f, WithA(acc, 0x70), 5.f);
            rbox(tx, thumbY, ux(2.f), thumbH, 1.f, acc);
        }
    }
    y += listH;

    // 4. Footer: the mark | VICE | version ... current / total (sections aren't counted)
    {
        const float fh = th::FooterRowH, cy = y + (fh + by) * 0.5f, fs = th::TextFooter;
        rbox(x, y, w, fh, Rin, th::FooterBg, 0, 2);
        if (g_look.footer >= 0) drawImage(g_look.footer, x, y, w, fh, g_alpha);
        rect(x, y, w, by, th::CrumbBar);
        float fx = x + ux(14.26f);
        const int S = int(std::lround(upx(18.2f)));
        pxImg(markTex(S, acc), pxX(fx), pxY(cy) - S / 2, S, S);
        fx += ux(18.2f) + ux(9.5f);
        rect(fx, cy - uy(7.92f), bx, uy(15.84f), 0x26262BFF);
        fx += bx + ux(9.5f);
        text("VICE", fx, cy, fs, 0x77767EFF, 0);
        fx += estW("VICE", fs) + ux(9.5f);
        int total = 0, at = 0;
        for (int i = 0; i < n; ++i)
            if (m.items[size_t(i)].type != Type::Sep) { ++total; if (i <= f.sel) ++at; }
        const std::string tot = util::fmt(" / %d", total), cur = util::fmt("%d", total ? at : 0);
        const float rx = x + w - ux(14.26f);
        text(tot, rx, cy, fs, th::TextSel, 2);
        text(cur, rx - estW(tot, fs) * 0.8f, cy, fs, acc, 2);
        y += fh;
    }
    s_lastH = y - menuTop;
    // the 1 px border, rounded, over the edges of the sections; then 0 0 0 1px #000 outside it
    rbox(x - bx, menuTop - by, w + bx * 2.f, s_lastH + by * 2.f, R, 0, border);
    rbox(x - bx * 2.f, menuTop - by * 2.f, w + bx * 4.f, s_lastH + by * 4.f, R + 1.f, 0, 0x000000FF);
    g_menuBox = {x - bx, menuTop - by, w + bx * 2.f, s_lastH + by * 2.f, R, true};

    // 5. Description, in its own box under the menu (.45em below), the keys on a second, muted line
    const Item* cur = n > 0 ? &m.items[size_t(f.sel)] : nullptr;
    std::string desc = cur ? cur->desc : i18n::tr("Nothing here yet.");
    const Item* dropIt = dropItem();
    if (dropIt) desc = dropIt->optDesc[size_t(std::max(g_drop.sel, 1) - 1)];
    const Item* pickIt = pickItem();
    if (pickIt) {
        static const char* const kPickDesc[2] = {"Shade: pale to full colour across, bright to dark down.", "Hue: where the colour sits on the rainbow."};
        if (g_pick.line < 2) desc = i18n::tr(kPickDesc[g_pick.line]);
        else if (g_pick.preset == 0) desc = i18n::tr("Theme Accent: follows the menu's accent colour.");
        else desc = i18n::tr("Presets") + (g_pick.preset > 0 ? ": " + i18n::tr(kPresetNames[g_pick.preset]) : std::string()) + ".";
    }
    const bool optExp = dropIt && dropIt->optExp[size_t(std::max(g_drop.sel, 1) - 1)];
    if (cur && (cur->badge == Badge::Exp || optExp))
        desc += settings.experimental ? "  [" + i18n::tr("EXP: built on natives not yet checked in game") + "]"
                                       : "  [" + i18n::tr("EXP: locked, see Settings") + "]";
    if (jobs::busy()) desc = i18n::tr("Working: ") + i18n::tr(jobs::current()) + "...   " + desc;
    const float dw = w + bx * 2.f, dx = x - bx, padX = ux(12.96f), padY = uy(8.91f);
    static std::string s_descKey;
    static float s_descW = -1.f;
    static std::vector<std::string> s_lines;
    const float descW = dw - bx * 2.f - padX * 2.f;
    if (desc != s_descKey || descW != s_descW) {
        s_lines = desc.empty() ? std::vector<std::string>{} : wrap(desc, descW, th::TextDesc, 6);
        s_descKey = desc;
        s_descW = descW;
    }
    std::string hint;
    if (settings.showHints) {
        const bool adj = cur && cur->adjustable(), alternate = cur && bool(cur->onRight);
        const Tabs ct = currentTabs();
        const bool tabs = ct.labels.size() >= 2 && ct.active >= 0;
        const std::string sp = "    ";
        std::vector<std::string> parts;  // no Enter / Backspace (or A / B): every row is selected and backed out of the same way
        if (tabs && !dropIt && !pickIt) parts.push_back((g_usingPad ? "LB / RB: " : "Q / E: ") + i18n::tr("Tabs"));
        if (dropIt) {
            if (!g_usingPad && dropIt->type == Type::Multi) parts.push_back(i18n::tr("Left/Right: Toggle"));
        } else if (pickIt) {
            if (!g_usingPad) parts.push_back(i18n::tr(g_pick.line ? "Left/Right: Adjust" : "Arrows: Adjust"));
            parts.push_back((g_usingPad ? "LB / RB: " : "Q / E: ") + i18n::tr("Next"));
        } else if (!g_usingPad) {
            if (g_rowPick) parts.push_back(i18n::tr("Enter: Bind This Row"));
            if (g_rowPick && cur && cur->type == Type::Link) parts.push_back(i18n::tr("Right") + ": " + i18n::tr("Bind This Page"));
            else if (alternate) parts.push_back(i18n::tr("Right") + ": " + i18n::tr(cur->rightHint));
            else if (adj) parts.push_back(i18n::tr("Left/Right: Adjust"));
            if (g_nav.size() == 1) parts.push_back(keyName(hotkey(Hotkey::Menu)) + ": " + i18n::tr("Close"));
        }
        for (const auto& p : parts) hint += (hint.empty() ? "" : sp) + p;
    }
    // a narrow menu wraps the keys onto a second line, as the demo does
    static std::string s_hintKey;
    static std::vector<std::string> s_hintLines;
    if (hint != s_hintKey || descW != s_descW) { // whole hints per line, the 4-space gaps kept
        s_hintLines.clear();
        size_t p = 0;
        while (p < hint.size()) {
            size_t e = hint.find("    ", p);
            const std::string part = hint.substr(p, e == std::string::npos ? std::string::npos : e - p);
            if (s_hintLines.empty() || estW(s_hintLines.back() + "    " + part, th::TextDesc) > descW) s_hintLines.push_back(part);
            else s_hintLines.back() += "    " + part;
            if (e == std::string::npos) break;
            p = e + 4;
        }
        if (s_hintLines.size() > 2) s_hintLines.resize(2);
        s_hintKey = hint;
    }
    const float lineH = uy(22.68f);
    const float descH = by * 2.f + padY * 2.f + lineH * float(s_lines.size()) + (s_hintLines.empty() ? 0.f : (s_lines.empty() ? 0.f : uy(2.43f)) + lineH * float(s_hintLines.size()));
    y += by + uy(7.29f);
    rbox(dx, y, dw, descH, 8.1f, th::DescBg, (th::Border & 0xFF) ? th::Border : 0x1C1C20FF);
    if (g_look.description >= 0) drawImage(g_look.description, dx, y, dw, descH, g_alpha);
    float ty = y + by + padY + lineH * 0.5f;
    for (const auto& l : s_lines) { text(l, dx + bx + padX, ty, th::TextDesc, th::Text, 0); ty += lineH; }
    if (!s_hintLines.empty()) ty += s_lines.empty() ? 0.f : uy(2.43f);
    for (const auto& l : s_hintLines) { text(l, dx + bx + padX, ty, th::TextDesc, th::TextMuted, 0); ty += lineH; }
    g_descBox = {dx, y, dw, descH, 8.1f, true};

    // 6. The key hint bar, bottom right (the demo's .hint)
    drawHintBar();
    // 7. The open Multi row's dropdown, over the rows below it
    if (dropIt && dropAt.on) drawDrop(*dropIt, dropAt);
    if (pickIt && pickAt.on) drawPick(*pickIt, pickAt);
    g_alpha = 1.f;
}
}  // namespace
void closeDrop() { g_drop.on = false; pickClose(); }

// ---------------------------------------------------------------------------------------------
//  Frame
// ---------------------------------------------------------------------------------------------
// ---- Hide From Capture -------------------------------------------------------------------------
namespace {
bool g_capWant = false;
int g_capState = 0;
double g_capNext = 0;
void displayCaptureTick(double now) {
    if (now < g_capNext) return;
    g_capNext = now + 2.0;
    // 0.11.1: nothing to do while Hide From Capture is off and Kerosene hasn't hidden the overlay itself (this listed every
    // window on the desktop every 2 s on the game's script thread for everyone). Off, it never shows the overlay to
    // capture on its own either: ViceHook 0.3.4 keeps it out of a scaler's capture (Lossless Scaling, Magpie, #61), and
    // putting it back would show the menu twice again.
    if (!g_capWant && g_capState == 0) return;
#ifdef _WIN32
    const DWORD kExclude = 0x00000011;  // WDA_EXCLUDEFROMCAPTURE (Windows 10 2004+)
    HWND w = overlayWindow(now);
    if (!w) { if (!g_capWant) g_capState = 0; return; }  // no overlay yet (nothing drawn so far): looked at again once it's there
    DWORD cur = 0;
    GetWindowDisplayAffinity(w, &cur);
    const DWORD want = g_capWant ? kExclude : 0;  // 0: WDA_NONE
    if (cur == want) { g_capState = g_capWant ? 1 : 0; return; }
    if (SetWindowDisplayAffinity(w, want)) {
        g_capState = g_capWant ? 1 : 0;
        util::log("capture: overlay %s screen capture", g_capWant ? "hidden from" : "visible to");
    } else if (g_capWant) {
        if (g_capState != -1) util::log("capture: Windows refused to hide the overlay from capture (error %lu)", GetLastError());
        g_capState = -1;
    }
#else
    g_capState = 0;
#endif
}
}  // namespace

void hideFromCapture(bool on) {
    g_capWant = on;
    g_capNext = 0;
    displayCaptureTick(util::now());
}
int captureState() { return g_capState; }

// ---------------------------------------------------------------------------------------------
//  VICE notifications and the keybinds list (drawn with the menu open or closed)
// ---------------------------------------------------------------------------------------------
namespace {
struct Note { std::string text; double t0; };
std::mutex g_noteMx;
std::deque<Note> g_notes;
constexpr double kNoteLife = 3.5, kNoteFade = 0.22;

// A small switch (the keybinds list size).
void miniSwitch(float right, float cy, bool on) { switchPill(right, cy, on, false, 11.52f); }

// "God Mode: On" -> ("God Mode", 1); "Noclip off" -> ("Noclip", 0); anything else -> (text, -1)
int splitState(std::string& s) {
    auto ends = [&](const char* w) {
        const size_t n = std::strlen(w);
        if (s.size() <= n) return false;
        for (size_t i = 0; i < n; ++i) {
            char a = s[s.size() - n + i], b = w[i];
            if (a >= 'A' && a <= 'Z') a = char(a + 32);
            if (a != b) return false;
        }
        const char before = s[s.size() - n - 1];
        return before == ' ' || before == ':';
    };
    static const struct { const char* w; int v; } kWords[] = {{"enabled", 1}, {"disabled", 0}, {"on", 1}, {"off", 0}};
    for (const auto& k : kWords)
        if (ends(k.w)) {
            s.resize(s.size() - std::strlen(k.w));
            while (!s.empty() && (s.back() == ' ' || s.back() == ':')) s.pop_back();
            return k.v;
        }
    return -1;
}

void hairRect(float x, float y, float w, float h, uint32_t c) {
    rect(x, y, w, PY(1), c); rect(x, y + h - PY(1), w, PY(1), c);
    rect(x, y, PX(1), h, c); rect(x + w - PX(1), y, PX(1), h, c);
}

void drawNotes(double now) {
    std::vector<Note> notes;
    {
        std::lock_guard<std::mutex> lk(g_noteMx);
        while (!g_notes.empty() && now - g_notes.front().t0 > kNoteLife) g_notes.pop_front();
        notes.assign(g_notes.begin(), g_notes.end());
    }
    if (notes.empty()) return;
    const uint32_t acc = accent();
    const bool menuLeft = settings.x + settings.width * 0.5f < 0.5f;
    // .toast: 17em wide (16 px), padding .6em .85em .75em, radius .5em; header 600 .66em tracked .3em; body .95em / 1.3
    const float w = ux(272.f), padX = ux(13.6f), padT = uy(9.6f), padB = uy(12.f), bodyFs = uy(15.2f), lineH = uy(19.76f);
    const float headFs = uy(10.56f), headH = uy(16.4f), headGap = uy(3.7f), swEm = 15.2f;
    float y = 1.f - 0.13f;
    for (auto it = notes.rbegin(); it != notes.rend(); ++it) {  // newest at the bottom
        const double age = now - it->t0;
        const float a = float(std::min({1.0, age / kNoteFade, (kNoteLife - age) / kNoteFade}));
        g_alpha = std::max(0.f, a);
        std::string body = it->text;
        const int state = splitState(body);
        const float bodyW = w - ux(2.f) - padX * 2.f - (state >= 0 ? ux(swEm * 2.05f + 11.f) : 0.f);
        const std::vector<std::string> lines = wrap(body, bodyW, bodyFs, 2);
        const float bodyH = lineH * float(std::max<size_t>(lines.size(), 1)) + (state >= 0 ? uy(16.f) : 0.f);
        const float h = uy(2.f) + padT + headH + headGap + bodyH + padB;
        y -= h;
        const float slide = (1.f - g_alpha) * ux(10.f);
        const float x = (menuLeft ? 1.f - 0.03f - w : 0.03f) + slide;
        glowBox(x, y, w, h, 8.f, -12.8f, 25.6f, WithA(acc, 0x8C));
        glowBox(x, y, w, h, 8.f, 0.f, 22.4f, 0x000000AA, 6.4f);
        rbox(x, y, w, h, 8.f, 0x000000FF, 0x1C1C20FF);
        // header: dot, V I C E, "now"
        const float hx = x + ux(1.f) + padX, hc = y + uy(1.f) + padT + headH * 0.5f;
        halo(hx, hc - uy(2.64f), ux(5.28f), uy(5.28f), 2.64f, WithA(acc, 0x60), 3.f);
        rbox(hx, hc - uy(2.64f), ux(5.28f), uy(5.28f), 2.64f, acc);
        const float vw = spaced("VICE", 0, 0, headFs, 0, upx(3.17f), false);
        spaced("VICE", hx + ux(10.56f) + vw * 0.5f, hc, headFs, acc, upx(3.17f));
        text(age < 1.0 ? i18n::tr("now") : util::fmt("%ds", int(age)), x + w - ux(1.f) - padX, hc, headFs, 0x55545CFF, 2);
        // body: the text, "Enabled" under it, the switch on the right
        const float by0 = y + uy(1.f) + padT + headH + headGap;
        float ly = by0 + lineH * 0.5f;
        for (const auto& l : lines) { text(l, hx, ly, bodyFs, 0xF2F1F4FF, 0); ly += lineH; }
        if (state >= 0) {
            text(i18n::tr(state ? "Enabled" : "Disabled"), hx, ly - lineH * 0.5f + uy(8.f), uy(12.92f), 0x77767EFF, 0);
            switchPill(x + w - ux(1.f) - padX, by0 + bodyH * 0.5f, state == 1, false, swEm);
        }
        // .tl: the time left, a glowing 2 px line along the bottom (inside the rounded corners)
        const float left = float(std::max(0.0, 1.0 - age / kNoteLife)), lx = x + ux(4.f), lw = (w - ux(8.f)) * left;
        halo(lx, y + h - uy(3.f), lw, uy(2.f), 1.f, WithA(acc, 0x50), 4.f);
        rect(lx, y + h - uy(3.f), lw, uy(2.f), acc);
        y -= uy(8.f);
    }
    g_alpha = 1.f;
}

void drawKeybinds() {
    struct Row { const char* label; Hotkey h; int state; };  // state: 1 on, 0 off, -1 none
    const Row rows[] = {
        {"Menu", Hotkey::Menu, g_open ? 1 : 0},
        {"Noclip", Hotkey::Noclip, noclip::active() ? 1 : 0},
        {"Ghost", Hotkey::Ghost, freecam::ghostOn() ? 1 : 0},
        {"First person", Hotkey::FirstPerson, firstperson::on() ? 1 : 0},
        {"Clean mode", Hotkey::CleanMode, settings.cleanMode ? 1 : 0},
    };
    const uint32_t acc = accent();
    const bool menuLeft = settings.x + settings.width * 0.5f < 0.5f;
    // .kbl: 16em at 16 px, radius .55em; header .66em tracked .32em; rows .9em with .28em .8em padding
    const float w = ux(256.f), headH = uy(24.5f), rowH = uy(30.4f), ulPad = uy(4.8f), bx = ux(1.f), by = uy(1.f);
    int n = 0;
    for (const auto& r : rows) if (!keyName(hotkey(r.h)).empty()) ++n;
    const float h = by + headH + by + ulPad * 2.f + rowH * float(n) + by;
    const float x = menuLeft ? 1.f - 0.03f - w : 0.03f, y = 0.12f;
    g_alpha = 1.f;
    glowBox(x, y, w, h, 8.8f, -14.4f, 25.6f, WithA(acc, 0x8C));
    glowBox(x, y, w, h, 8.8f, 0.f, 22.4f, 0x000000AA, 6.4f);
    rbox(x, y, w, h, 8.8f, 0x000000FF, 0x1C1C20FF);
    const float hx = x + bx + ux(8.45f), hc = y + by + headH * 0.5f, hfs = uy(10.56f);
    halo(hx, hc - uy(2.64f), ux(5.28f), uy(5.28f), 2.64f, WithA(acc, 0x60), 3.f);
    rbox(hx, hc - uy(2.64f), ux(5.28f), uy(5.28f), 2.64f, acc);
    const std::string kt = i18n::tr("KEYBINDS");
    const float kw = spaced(kt, 0, 0, hfs, 0, upx(3.38f), false);
    spaced(kt, hx + ux(11.6f) + kw * 0.5f, hc, hfs, 0xA9A8B0FF, upx(3.38f));
    text(util::fmt("%d", n), x + w - bx - ux(8.45f), hc, hfs, acc, 2);
    rect(x + bx, y + by + headH, w - bx * 2.f, by, 0x16161AFF);
    float ry = y + by + headH + by + ulPad;
    for (const auto& r : rows) {
        const std::string key = keyName(hotkey(r.h));
        if (key.empty()) continue;
        const float cy = ry + rowH * 0.5f;
        const bool on = r.state == 1;
        text(i18n::tr(r.label), x + bx + ux(11.52f), cy, uy(14.4f), on ? 0xFFFFFFFF : 0xA9A8B0FF, 0);
        const float right = x + w - bx - ux(11.52f);
        const float tw = switchPill(right, cy, on, false, 11.52f);
        chip(key, right - tw - ux(8.64f), cy, 2, 10.08f, 4.03f, 15.f, 2.52f, 0, 0x2C2C32FF, 0xC9C8CFFF, 22.2f);
        ry += rowH;
    }
    g_kblBox = {x, y, w, h, 8.8f, true};
}
}  // namespace

// ---------------------------------------------------------------------------------------------
//  VICE: favourites (F pins the selected row) and the search palette (/ in the menu)
// ---------------------------------------------------------------------------------------------
namespace {
std::vector<std::pair<std::string, std::string>> g_favs;  // (menu title, row label)
int g_favMenu = -1;
bool g_favsLoaded = false;
std::vector<size_t> g_favRow;  // Favourites page row -> g_favs index

std::wstring favPath() { return util::dataDir() + L"favourites.txt"; }
void loadFavs() {
    if (g_favsLoaded) return;
    g_favsLoaded = true;
    std::ifstream in(favPath());
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        if (tab == std::string::npos) continue;
        std::pair<std::string, std::string> fav{line.substr(0, tab), line.substr(tab + 1)};
        // renamed since VICE 1.0: a favourite follows its page and row
        static const char* const kPages[][2] = {{"Menu Settings", "Settings"}, {"Vehicle Mods", "Paint & Nitrous"}, {"Saved Locations", "Teleport & Bookmarks"}};
        static const char* const kRows[][2] = {{"Bring Other Protagonist", "Other Protagonist"}, {"Auto-Drive", "Auto Drive"}, {"Delete Current Vehicle", "Delete Spawned"},
                                               {"Vehicle Mods", "Paint & Nitrous"}};
        for (const auto& r : kPages) if (fav.first == r[0]) { fav.first = r[1]; break; }
        for (const auto& r : kRows) if (fav.second == r[0]) { fav.second = r[1]; break; }
        g_favs.push_back(std::move(fav));
    }
}
void saveFavs() {
    std::ofstream out(favPath(), std::ios::trunc);
    for (const auto& f : g_favs) out << f.first << '\t' << f.second << '\n';
}
const Item* findItem(const std::string& title, const std::string& label, int* menuOut = nullptr, int* idxOut = nullptr) {
    for (size_t m = 0; m < g_menus.size(); ++m) {
        if (int(m) == g_favMenu || g_menus[m].title != title) continue;
        const auto& items = g_menus[m].items;
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].type != Type::Sep && items[i].label == label) {
                if (menuOut) *menuOut = int(m);
                if (idxOut) *idxOut = int(i);
                return &items[i];
            }
    }
    return nullptr;
}
// A page's own switch is just "Enable"; away from its page (pinned) it goes by the page's name.
bool isPageSwitch(const Item& it) { return it.type == Type::Toggle && it.label == i18n::tr("Enable"); }
std::string rowName(const std::string& title, const Item& it) { return isPageSwitch(it) ? i18n::tr(title) : it.label; }
void pinSelected() {
    if (g_nav.empty()) return;
    Frame& f = g_nav.back();
    Menu& m = get(f.menu);
    if (f.sel < 0 || f.sel >= int(m.items.size())) return;
    loadFavs();
    if (f.menu == g_favMenu) {  // on the Favourites page: F takes the row off
        if (f.sel < int(g_favRow.size())) {
            const size_t k = g_favRow[size_t(f.sel)];
            const std::string label = m.items[size_t(f.sel)].label;
            g_favs.erase(g_favs.begin() + std::ptrdiff_t(k));
            saveFavs();
            util::toast("Unpinned %s", label.c_str());
            refresh();
        }
        return;
    }
    const Item& it = m.items[size_t(f.sel)];
    if (it.type == Type::Sep || it.type == Type::Info) return;
    const std::pair<std::string, std::string> key{m.title, it.label};
    auto found = std::find(g_favs.begin(), g_favs.end(), key);
    if (found != g_favs.end()) { g_favs.erase(found); util::toast("Unpinned %s", rowName(m.title, it).c_str()); }
    else { g_favs.push_back(key); util::toast("Pinned %s", rowName(m.title, it).c_str()); }
    saveFavs();
}

// ---- search palette
struct Hit { int menu, idx; std::string path; bool page; int rank; int opt = -1; };  // opt: an option of a Multi row
struct Palette {
    bool on = false;
    std::string q, lastQ = "\x01";
    int sel = 0;
    std::vector<Hit> hits;
} g_pal;
std::map<int, std::string> g_paths;  // menu -> "Player › Wanted Level"

void indexPaths() {
    g_paths.clear();
    std::vector<int> queue{0};
    g_paths[0] = "";
    for (size_t k = 0; k < queue.size(); ++k) {
        const int id = queue[k];
        for (int tgt : g_menus[size_t(id)].tabList) {
            if (tgt < 0 || tgt >= int(g_menus.size()) || g_paths.count(tgt)) continue;
            const std::string& base = g_paths[id];
            g_paths[tgt] = (base.empty() ? i18n::tr(g_menus[size_t(id)].title) : base) + "  \xE2\x80\xBA  " + i18n::tr(g_menus[size_t(tgt)].tabName.empty() ? g_menus[size_t(tgt)].title : g_menus[size_t(tgt)].tabName);
            queue.push_back(tgt);
        }
        for (const Item& it : g_menus[size_t(id)].items) {
            if (it.type != Type::Link || it.target < 0 || it.target >= int(g_menus.size()) || g_paths.count(it.target)) continue;
            if (it.target == g_favMenu) continue;
            const std::string& base = g_paths[id];
            const Menu& tm = g_menus[size_t(it.target)];  // a tab is named as its tab (Options, not Vehicle Options)
            g_paths[it.target] = (base.empty() ? "" : base + "  \xE2\x80\xBA  ") + i18n::tr(id == 0 || tm.tabName.empty() ? it.label : tm.tabName);
            queue.push_back(it.target);
        }
    }
}
std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
void palSearch() {
    g_pal.hits.clear();
    g_pal.sel = 0;
    const std::string q = lower(util::trim(g_pal.q));
    if (q.empty()) return;
    std::set<int> linked;  // pages a row links to: found through that row
    for (const Menu& m : g_menus)
        for (const Item& it : m.items)
            if (it.type == Type::Link) linked.insert(it.target);
    for (const auto& [id, path] : g_paths) {
        const auto& items = g_menus[size_t(id)].items;
        for (size_t i = 0; i < items.size(); ++i) {
            const Item& it = items[i];
            if (it.type == Type::Sep || it.badge == Badge::NA) continue;
            if (it.drops())  // its options are found too, as "Ped ESP › Ped Types"
                for (size_t k = 0; k < it.opts.size(); ++k) {
                    const size_t oa = lower(it.opts[k]).find(q);
                    if (oa == std::string::npos) continue;
                    const std::string where = (path.empty() ? i18n::tr("Main menu") : path) + "  \xE2\x80\xBA  " + it.label;
                    g_pal.hits.push_back({id, int(i), where, false, oa == 0 ? 0 : 2, int(k)});
                }
            const std::string l = lower(i18n::tr(it.label));
            size_t at = l.find(q);
            if (at == std::string::npos && isPageSwitch(it) && lower(i18n::tr(g_menus[size_t(id)].title)).find(q) != std::string::npos) at = 1;  // "crosshair" finds its Enable
            if (at == std::string::npos) continue;
            const bool page = it.type == Type::Link;
            g_pal.hits.push_back({id, int(i), path.empty() ? i18n::tr("Main menu") : path, page, (at == 0 ? 0 : 2) - (page ? 1 : 0)});
        }
        // a tab no row links to (VICE: Ped ESP's Colours & Style) is found as a page too; idx -1: the page itself
        for (int tgt : g_menus[size_t(id)].tabList) {
            if (tgt < 0 || tgt >= int(g_menus.size()) || linked.count(tgt)) continue;
            const Menu& tm = g_menus[size_t(tgt)];
            const size_t at = lower(i18n::tr(tm.tabName.empty() ? tm.title : tm.tabName)).find(q);
            if (at == std::string::npos) continue;
            g_pal.hits.push_back({tgt, -1, path.empty() ? i18n::tr(g_menus[size_t(id)].title) : path, true, (at == 0 ? 0 : 2) - 1});
        }
    }
    std::stable_sort(g_pal.hits.begin(), g_pal.hits.end(), [](const Hit& a, const Hit& b) { return a.rank < b.rank; });
    if (g_pal.hits.size() > 60) g_pal.hits.resize(60);
}
// The rows the palette shows, in order: the best match, then up to 5 pages, then up to 5 options.
std::vector<int> palShown() {
    std::vector<int> v;
    if (g_pal.hits.empty()) return v;
    v.push_back(0);
    int pages = 0, opts = 0;
    for (int i = 1; i < int(g_pal.hits.size()); ++i)
        if (g_pal.hits[size_t(i)].page && pages < 5) { v.push_back(i); ++pages; }
    for (int i = 1; i < int(g_pal.hits.size()); ++i)
        if (!g_pal.hits[size_t(i)].page && opts < 5) { v.push_back(i); ++opts; }
    return v;
}
// The row a hit shows: its item, or for a tab page (idx -1) a link to that page.
Item hitItem(const Hit& h) {
    if (h.idx >= 0) return g_menus[size_t(h.menu)].items[size_t(h.idx)];
    Item it;
    const Menu& m = g_menus[size_t(h.menu)];
    it.type = Type::Link;
    it.label = m.tabName.empty() ? m.title : m.tabName;
    it.target = h.menu;
    return it;
}
void palGo(const Hit& h) {
    // the way there: the chain of links from the main menu
    std::vector<int> chain{h.menu};
    for (int guard = 0; chain.front() != 0 && guard < 16; ++guard) {
        int parent = -1;
        for (const auto& [id, path] : g_paths) {
            for (int tgt : g_menus[size_t(id)].tabList)
                if (tgt == chain.front()) { parent = id; break; }
            if (parent >= 0) break;
            for (const Item& it : g_menus[size_t(id)].items)
                if (it.type == Type::Link && it.target == chain.front() && g_paths[id].size() < g_paths[chain.front()].size()) { parent = id; break; }
            if (parent >= 0) break;
        }
        if (parent < 0) break;
        chain.insert(chain.begin(), parent);
    }
    const Item target = hitItem(h);
    g_nav.clear();
    for (int id : chain) push(id);
    if (h.idx < 0) { g_snap = true; return; }  // a tab page: it's open
    if (!g_nav.empty()) {
        Frame& f = g_nav.back();
        const auto& items = get(f.menu).items;
        for (size_t i = 0; i < items.size(); ++i)
            if (items[i].label == target.label) { f.sel = int(i); break; }
        clampScroll(f, int(items.size()));
        g_snap = true;
    }
    if (target.type == Type::Link) activate(get(g_nav.back().menu).items[size_t(g_nav.back().sel)]);
    else if (target.drops() && h.opt >= 0) openDrop(h.opt);
}
void palFrame() {
    const bool shift = g_down[VK_SHIFT] || g_down[VK_LSHIFT] || g_down[VK_RSHIFT];
    const std::vector<int> shown = palShown();
    for (int vk = 1; vk < 256; ++vk) {
        if (!g_pressedNow[vk]) continue;
        if (vk == VK_ESCAPE || vk == VK_GAMEPAD_B) { g_pal.on = false; return; }
        if (g_pal.q.empty()) {  // the "Try" list
            if (vk == VK_UP) { g_pal.sel = (g_pal.sel + 4) % 5; continue; }
            if (vk == VK_DOWN) { g_pal.sel = (g_pal.sel + 1) % 5; continue; }
            if (vk == VK_RETURN || vk == VK_GAMEPAD_A) { g_pal.q = kPalTry[std::max(0, std::min(4, g_pal.sel))]; g_pal.sel = 0; continue; }
        }
        if (vk == VK_UP && !shown.empty()) { g_pal.sel = (g_pal.sel + int(shown.size()) - 1) % int(shown.size()); continue; }
        if (vk == VK_DOWN && !shown.empty()) { g_pal.sel = (g_pal.sel + 1) % int(shown.size()); continue; }
        if (vk == VK_RETURN || vk == VK_GAMEPAD_A) {
            if (!shown.empty()) { const Hit h = g_pal.hits[size_t(shown[size_t(g_pal.sel)])]; g_pal.on = false; palGo(h); }
            return;
        }
        if (vk == VK_BACK) { if (!g_pal.q.empty()) g_pal.q.pop_back(); continue; }
        const char c = charFor(vk, shift);
        if (c && g_pal.q.size() < 40) g_pal.q += c;
    }
    if (g_pal.q != g_pal.lastQ) { g_pal.lastQ = g_pal.q; palSearch(); }
}

// .pal kbd / .k: 500 .78em on #141417, #2c2c32 outline, radius .35em
float palChip(const std::string& k, float x, float cy, int align, float fontPx = 13.26f, float hPx = 20.5f) {
    return chip(k, x, cy, align, fontPx, fontPx * 0.45f, hPx, fontPx * 0.35f, 0x141417FF, 0x2C2C32FF, 0x8A8992FF, fontPx * 1.6f);
}
void palIcon(const std::string& name, float x, float cy, float sizePx, float alpha) {
    const int t = iconTex(name);
    const int S = int(std::lround(upx(sizePx)));
    if (t >= 0) pxImgA(t, pxX(x), pxY(cy) - S / 2, S, S, alpha);
}

// The search palette's frame (the demo's .pal at 17 px): dims the menu, draws the box and the input row.
// Returns the y under the input row. x / w out.
struct PalFrame { float x, y, w, inner, top; };
PalFrame palShell(float contentH, bool searchIcon, const std::string& value, const std::string& placeholder) {
    const uint32_t acc = accent();
    g_alpha = 1.f;
    for (const Box* b : {&g_menuBox, &g_descBox, &g_kblBox, &g_hintBox}) dimBox(*b);  // brightness .4
    const float w = ux(766.4f), x = 0.5f - w * 0.5f, y = uy(155.f), bx = ux(1.f), by = uy(1.f);
    const float pinH = uy(57.1f), footH = uy(44.1f);
    const float h = by + pinH + by + contentH + footH + by;
    glowBox(x, y, w, h, 15.3f, -20.4f, 51.f, WithA(acc, 0x8C));
    glowBox(x, y, w, h, 15.3f, 0.f, 85.f, 0x000000CC, 34.f);
    rbox(x - bx, y - by, w + bx * 2.f, h + by * 2.f, 16.3f, 0, 0x000000FF);
    rbox(x, y, w, h, 15.3f, 0x0A0A0CFF, 0x26262BFF);
    // input: the icon, the text (or the placeholder) and its caret, esc on the right
    const float cy = y + by + pinH * 0.5f, ts = uy(19.04f);
    float tx = x + bx + ux(20.4f);
    if (searchIcon) { palIcon("search", tx, cy, 19.2f, 0.47f); tx = x + ux(53.5f); }
    const float maxW = w - (tx - x) - ux(80.f);
    const std::string shown = fit(value, maxW, ts);
    if (value.empty()) text(fit(placeholder, maxW, ts), tx, cy, ts, 0x55545CFF, 0);
    else text(shown, tx, cy, ts, 0xFFFFFFFF, 0);
    if (std::fmod(util::now(), 1.0) < 0.55)
        rect(tx + (value.empty() ? 0.f : estW(shown, ts)) + ux(1.f), cy - uy(11.f), ux(2.f), uy(22.f), acc);
    palChip("esc", x + w - bx - ux(20.4f), cy, 2);
    rect(x + bx, y + by + pinH, w - bx * 2.f, by, 0x1C1C20FF);
    return {x, y, w, y + by + pinH + by, y + h - footH - by};
}
// .pf: the keys along the bottom, .85em, 1.2em apart
void palFooter(const PalFrame& p, const std::vector<std::pair<std::string, std::string>>& keys) {
    const float bx = ux(1.f), by = uy(1.f), fs = uy(14.45f), footH = uy(44.1f);
    rect(p.x + bx, p.top, p.w - bx * 2.f, by, 0x1C1C20FF);
    const float cy = p.top + (footH + by) * 0.5f;
    float fx = p.x + bx + ux(17.34f);
    for (const auto& [k, what] : keys) {
        fx += palChip(k, fx, cy, 0, 11.27f, 18.f) + ux(6.5f);
        const std::string s = i18n::tr(what);
        text(s, fx, cy, fs, 0x77767EFF, 0);
        fx += estW(s, fs) + ux(17.34f);
    }
}

void drawPalette() {
    const uint32_t acc = accent();
    const float bx = ux(1.f);
    const std::vector<int> shown = palShown();
    int pages = 0, opts = 0;
    for (size_t k = 1; k < shown.size(); ++k) (g_pal.hits[size_t(shown[k])].page ? pages : opts)++;
    int totalPages = 0, totalOpts = 0;
    for (size_t k = 1; k < g_pal.hits.size(); ++k) (g_pal.hits[k].page ? totalPages : totalOpts)++;
    // .pl: .25em above, .4em below, at most 24em tall; .gh 37.5 px, .it 45.8 px, the top hit 81 px
    const float plTop = uy(4.25f), plBot = uy(6.8f), ghH = uy(37.5f), rowH = uy(45.8f), topH = uy(81.1f), noneH = uy(73.95f), maxH = uy(408.f);
    float contentH;
    if (g_pal.q.empty()) contentH = ghH + rowH * 5.f;
    else if (shown.empty()) contentH = noneH;
    else contentH = std::min(maxH, topH + (pages ? ghH + rowH * float(pages) : 0.f) + (opts ? ghH + rowH * float(opts) : 0.f));
    contentH += plTop + plBot;
    const PalFrame p = palShell(contentH, true, g_pal.q, i18n::tr("Search every page, option and vehicle\xE2\x80\xA6"));
    const float x = p.x, w = p.w, padL = x + bx + ux(20.4f), right = x + w - bx - ux(20.4f);
    float ry = p.inner + plTop;
    const float limit = p.inner + plTop + maxH;
    auto groupHead = [&](const std::string& name, const std::string& count) {
        const float cy = ry + uy(22.2f), fs = uy(13.94f);
        text(name, padL, cy, fs, 0x55545CFF, 0);
        if (!count.empty()) text(count, right, cy, fs, 0x55545CFF, 2);
        ry += ghH;
    };
    auto rowBg = [&](bool on) { if (on) rect(x + bx, ry, w - bx * 2.f, rowH, 0x17171BFF); };
    if (g_pal.q.empty()) {  // "Try": a few searches to start from
        groupHead(i18n::tr("Try"), "");
        for (int k = 0; k < 5; ++k) {
            const bool on = g_pal.sel == k;
            rowBg(on);
            const float cy = ry + rowH * 0.5f;
            palIcon("search", padL, cy, 21.25f, on ? 1.f : 0.47f);
            text(kPalTry[k], padL + ux(21.25f + 14.45f), cy, uy(17.f), 0xF2F1F4FF, 0);
            ry += rowH;
        }
    } else if (shown.empty()) {
        text(i18n::tr("Nothing called \xE2\x80\x9C") + g_pal.q + "\xE2\x80\x9D.", padL, ry + noneH * 0.5f, uy(17.f), 0x6C6B73FF, 0);
    } else {
        // the best match: bigger, with where it is and what it does
        const Hit& top = g_pal.hits[size_t(shown[0])];
        const Item ti = hitItem(top);
        const bool on0 = g_pal.sel == 0;
        rect(x + bx, ry, w - bx * 2.f, topH, on0 ? 0x1B1B20FF : 0x121215FF);
        const float tcy = ry + topH * 0.5f;
        palIcon(!ti.icon.empty() ? ti.icon : top.page ? "page" : "opt", padL, tcy, 21.25f, on0 ? 1.f : 0.47f);
        const float tx = padL + ux(21.25f + 14.45f);
        float r = right;
        r -= palChip("\xE2\x86\xB5", r, tcy, 2) + ux(8.f);
        const bool topOpt = top.opt >= 0 && top.opt < int(ti.opts.size()) && ti.drops();
        if (topOpt && ti.type == Type::Multi) r -= switchPill(r, tcy, *ti.bs[size_t(top.opt)], on0, 14.96f) + ux(8.f);
        else if (ti.type == Type::Toggle && ti.b) r -= switchPill(r, tcy, *ti.b, on0, 14.96f) + ux(8.f);
        else { const std::string o = i18n::tr("Open"); text(o, r, tcy, uy(14.96f), 0x77767EFF, 2); r -= estW(o, uy(14.96f)) + ux(8.f); }
        text(fit(topOpt ? ti.opts[size_t(top.opt)] : i18n::tr(ti.label), r - tx - ux(8.f), uy(17.f)), tx, ry + uy(15.3f + 13.2f), uy(17.f), 0xFFFFFFFF, 0);
        const std::string tdesc = topOpt ? ti.optDesc[size_t(top.opt)] : i18n::tr(ti.desc);
        const std::string sub = top.path + (tdesc.empty() ? "" : "  \xC2\xB7  " + tdesc);
        text(fit(sub, r - tx - ux(8.f), uy(13.94f)), tx, ry + uy(15.3f + 26.35f + 2.55f + 10.8f), uy(13.94f), 0x6C6B73FF, 0);
        rect(x + bx, ry + topH - uy(1.f), w - bx * 2.f, uy(1.f), 0x1C1C20FF);
        ry += topH;
        auto group = [&](const char* name, bool wantPage, int count, int total) {
            if (!count || ry + ghH > limit) return;
            groupHead(i18n::tr(name), util::fmt("%d of %d", count, total));
            for (size_t k = 1; k < shown.size(); ++k) {
                const Hit& hh = g_pal.hits[size_t(shown[k])];
                if (hh.page != wantPage) continue;
                if (ry + rowH > limit) break;
                const Item it = hitItem(hh);
                const bool on = g_pal.sel == int(k);
                rowBg(on);
                const float rcy = ry + rowH * 0.5f;
                if (on) halo(padL, rcy - uy(10.6f), ux(21.25f), uy(21.25f), 6.f, WithA(acc, 0x40), 4.f);
                palIcon(!it.icon.empty() ? it.icon : wantPage ? "page" : "opt", padL, rcy, 21.25f, on ? 1.f : 0.47f);
                const float lx = padL + ux(21.25f + 14.45f);
                const bool isOpt = hh.opt >= 0 && hh.opt < int(it.opts.size()) && it.drops();
                const std::string lab = fit(isOpt ? it.opts[size_t(hh.opt)] : i18n::tr(it.label), w * 0.42f, uy(17.f));
                text(lab, lx, rcy, uy(17.f), 0xF2F1F4FF, 0);
                const float px0 = lx + estW(lab, uy(17.f)) + ux(14.45f);
                float rr = right;
                if (isOpt && it.type == Type::Multi) rr -= switchPill(rr, rcy, *it.bs[size_t(hh.opt)], on, 14.96f) + ux(8.f);
                else if (it.type == Type::Toggle && it.b) rr -= switchPill(rr, rcy, *it.b, on, 14.96f) + ux(8.f);
                else if (it.type == Type::Colour) {
                    rbox(rr - ux(17.2f), rcy - uy(8.6f), ux(17.2f), uy(17.2f), 4.5f, rgba(rgbOf(it.i ? *it.i : -1)), 0xFFFFFF2E);
                    rr -= ux(17.2f + 8.f);
                } else {
                    const std::string v = it.type == Type::Link ? i18n::tr("page") : it.type == Type::Step ? (it.value ? it.value() : "") : it.adjustable() ? valueText(it) : it.type == Type::Action || isOpt ? i18n::tr("run") : "";
                    if (!v.empty()) {
                        const std::string vv = fit(v, ux(120.f), uy(14.96f));
                        text(vv, rr, rcy, uy(14.96f), 0x77767EFF, 2);
                        rr -= estW(vv, uy(14.96f)) + ux(8.f);
                    }
                }
                if (rr - px0 > ux(40.f)) text(fit(hh.path, rr - px0 - ux(8.f), uy(13.94f)), px0, rcy, uy(13.94f), 0x5F5E66FF, 0);
                ry += rowH;
            }
        };
        group("Pages", true, pages, totalPages);
        group("Options", false, opts, totalOpts);
    }
    palFooter(p, {{"\xE2\x86\x91\xE2\x86\x93", "navigate"}, {"\xE2\x86\xB5", "open"}, {"esc", "close"}});
}

// Typing a name or a search (Name this location, Search vehicles...): the same box as the search palette.
void drawTextEntry() {
    std::string prompt = g_text.prompt;
    while (!prompt.empty() && (prompt.back() == ':' || prompt.back() == ' ')) prompt.pop_back();
    const bool search = prompt.find("earch") != std::string::npos;
    const float rowH = uy(45.8f);
    if (g_text.listing()) {  // what matches so far, like the search palette's rows
        const Suggestions& s = g_text.live;
        const int n = int(s.rows.size()), shown = std::min(n, kLiveRows);
        const float ghH = uy(37.5f), noneH = uy(73.95f), bx = ux(1.f), by = uy(1.f);
        const PalFrame p = palShell(uy(4.25f) + (n ? ghH + rowH * float(shown) : noneH) + (s.typed.empty() ? 0.f : rowH) + uy(6.8f), true, g_text.value, "");
        const float padL = p.x + bx + ux(20.4f), right = p.x + p.w - bx - ux(20.4f), lx = padL + ux(21.25f + 14.45f);
        float ry = p.inner + uy(4.25f);
        if (n) {
            text(i18n::tr(s.group), padL, ry + uy(22.2f), uy(13.94f), 0x55545CFF, 0);
            text(util::fmt("%d of %d", std::min(g_text.sel + 1, n), n), right, ry + uy(22.2f), uy(13.94f), 0x55545CFF, 2);
            ry += ghH;
        } else {
            text(i18n::tr("Nothing called \xE2\x80\x9C") + util::trim(g_text.value) + "\xE2\x80\x9D.", padL, ry + noneH * 0.5f, uy(17.f), 0x6C6B73FF, 0);
            ry += noneH;
        }
        auto row = [&](bool on, const std::string& icon, const std::string& label, const std::string& detail, uint32_t col) {
            const float cy = ry + rowH * 0.5f;
            if (on) rect(p.x + bx, ry, p.w - bx * 2.f, rowH, 0x17171BFF);
            if (on) halo(padL, cy - uy(10.6f), ux(21.25f), uy(21.25f), 6.f, WithA(accent(), 0x40), 4.f);
            palIcon(icon, padL, cy, 21.25f, on ? 1.f : 0.47f);
            float r = right;
            if (on) {
                r -= palChip("\xE2\x86\xB5", r, cy, 2) + ux(8.f);
                if (!detail.empty()) {  // a result: what Enter does, as the palette's "Open"
                    std::string v = s.verb;
                    if (!v.empty()) v[0] = char(std::toupper(static_cast<unsigned char>(v[0])));
                    v = i18n::tr(v);
                    text(v, r, cy, uy(14.96f), 0x77767EFF, 2);
                    r -= estW(v, uy(14.96f)) + ux(8.f);
                }
            }
            const std::string lab = fit(label, (r - lx) * (detail.empty() ? 1.f : 0.6f), uy(17.f));
            text(lab, lx, cy, uy(17.f), on ? 0xFFFFFFFF : col, 0);
            const float dx = lx + estW(lab, uy(17.f)) + ux(14.45f);
            if (!detail.empty() && r - dx > ux(40.f)) text(fit(detail, r - dx - ux(8.f), uy(13.94f)), dx, cy, uy(13.94f), 0x5F5E66FF, 0);
            ry += rowH;
        };
        for (int i = g_text.top; i < g_text.top + shown; ++i) row(i == g_text.sel, s.icon, s.rows[size_t(i)].label, s.rows[size_t(i)].detail, 0xF2F1F4FF);
        if (!s.typed.empty()) {
            rect(p.x + bx, ry, p.w - bx * 2.f, by, 0x1C1C20FF);
            row(g_text.sel == n, "opt", s.typed, "", 0xA9A8B0FF);
        }
        palFooter(p, {{"\xE2\x86\x91\xE2\x86\x93", "navigate"}, {"\xE2\x86\xB5", g_text.sel < n || s.typedVerb.empty() ? s.verb : s.typedVerb}, {"esc", "cancel"}});
        return;
    }
    const PalFrame p = palShell(uy(4.25f) + rowH + uy(6.8f), true, g_text.value, prompt + "\xE2\x80\xA6");
    // the line under the input says what is being typed
    const float bx = ux(1.f), padL = p.x + bx + ux(20.4f), cy = p.inner + uy(4.25f) + rowH * 0.5f;
    palIcon(search ? "page" : "opt", padL, cy, 21.25f, 0.47f);
    text(fit(prompt, p.w - ux(120.f), uy(17.f)), padL + ux(21.25f + 14.45f), cy, uy(17.f), 0x8A8992FF, 0);
    palFooter(p, {{"\xE2\x86\xB5", search ? "search" : "save"}, {"esc", "cancel"}});
}
}  // namespace

void openSearch() {
    if (!g_open) open();
    indexPaths();
    // pages that build their rows when opened (the spawner, the vehicle lists...) are built now, so their rows are found too
    for (int pass = 0; pass < 2; ++pass) {
        bool built = false;
        for (const auto& [id, path] : std::map<int, std::string>(g_paths))
            if (g_menus[size_t(id)].items.empty() && g_menus[size_t(id)].rebuild) { runRebuild(id); built = true; }
        if (!built) break;
        indexPaths();
    }
    g_pal = Palette{};
    g_pal.on = true;
}
bool searchOpen() { return g_pal.on; }

int favourites() {
    if (g_favMenu >= 0) return g_favMenu;
    g_favMenu = create("Favourites");
    get(g_favMenu).rebuild = [](Menu& m) {
        loadFavs();
        m.items.clear();
        g_favRow.clear();
        for (size_t k = 0; k < g_favs.size(); ++k) {
            const auto& f = g_favs[k];
            if (const Item* it = findItem(f.first, f.second)) {
                g_favRow.push_back(k);
                Item copy = *it;
                copy.label = rowName(f.first, *it);
                copy.desc = f.first + "  \xC2\xB7  " + (copy.desc.empty() ? "" : copy.desc) + "   (F: unpin)";
                m.items.push_back(std::move(copy));
            }
        }
        if (m.items.empty()) m.info("Nothing pinned yet", "Select any row in the menu and press F to pin it here.");
    };
    return g_favMenu;
}

void note(const std::string& text) {
    std::lock_guard<std::mutex> lk(g_noteMx);
    g_notes.push_back({text, util::now()});
    while (g_notes.size() > 4) g_notes.pop_front();
}

// ---------------------------------------------------------------------------------------------
//  Menu dump: with KEROSENE_DUMP=<file> set, the whole menu tree is written there once as JSON
//  (used to keep the VICE design demo identical to the mod). Does nothing otherwise.
// ---------------------------------------------------------------------------------------------
namespace {
std::string js(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += char(c); }
        else if (c == '\n') o += "\\n";
        else if (c < 0x20) o += ' ';
        else o += char(c);
    }
    return o + "\"";
}
void dumpMenus() {
    static bool done = false;
    if (done || g_menus.empty()) return;
    done = true;
    char path[512] = {};
    if (!GetEnvironmentVariableA("KEROSENE_DUMP", path, sizeof(path))) return;
    for (size_t id = 0; id < g_menus.size() && id < 4000; ++id) runRebuild(int(id));
    std::ofstream out(path, std::ios::trunc | std::ios::binary);
    out << "[";
    for (size_t id = 0; id < g_menus.size(); ++id) {
        const Menu& m = g_menus[id];
        out << (id ? ",\n" : "") << "{\"t\":" << js(i18n::tr(m.title)) << ",\"tn\":" << js(m.tabName) << ",\"tl\":[";
        for (size_t k = 0; k < m.tabList.size(); ++k) out << (k ? "," : "") << m.tabList[k];
        out << "],\"it\":[";
        for (size_t i = 0; i < m.items.size(); ++i) {
            const Item& it = m.items[i];
            out << (i ? "," : "") << "{\"y\":" << int(it.type) << ",\"l\":" << js(i18n::tr(it.label)) << ",\"d\":" << js(i18n::tr(it.desc));
            if (it.badge != Badge::None) out << ",\"x\":" << int(it.badge);
            if (!it.icon.empty()) out << ",\"ic\":" << js(it.icon);
            if (rowIsNew(int(id), it) || (it.type == Type::Link && it.target >= 0 && pageIsNew(it.target))) out << ",\"nw\":1";
            if (opensMore(it) && it.rightHint != i18n::tr("Versions")) {  // where Right goes: pushed, read and taken back
                const auto fn = it.onRight;
                const auto nav = g_nav;
                fn();
                if (g_nav.size() > nav.size()) out << ",\"rt\":" << g_nav.back().menu;
                g_nav = nav;
            }
            switch (it.type) {
            case Type::Toggle:
                out << ",\"b\":" << (it.b && *it.b ? 1 : 0);
                if (it.i) out << ",\"v\":" << *it.i << ",\"mn\":" << it.imin << ",\"mx\":" << it.imax << ",\"st\":" << it.istep << ",\"f\":" << js(it.fmt ? it.fmt : "%d");
                else if (it.f) out << ",\"v\":" << *it.f << ",\"mn\":" << it.fmin << ",\"mx\":" << it.fmax << ",\"st\":" << it.fstep << ",\"f\":" << js(it.fmt ? it.fmt : "%.2f");
                break;
            case Type::Int:
                if (it.i) out << ",\"v\":" << *it.i << ",\"mn\":" << it.imin << ",\"mx\":" << it.imax << ",\"st\":" << it.istep << ",\"f\":" << js(it.fmt ? it.fmt : "%d");
                break;
            case Type::Float:
                if (it.f) out << ",\"v\":" << *it.f << ",\"mn\":" << it.fmin << ",\"mx\":" << it.fmax << ",\"st\":" << it.fstep << ",\"f\":" << js(it.fmt ? it.fmt : "%.2f");
                break;
            case Type::List: {
                out << ",\"o\":[";
                for (size_t k = 0; k < it.opts.size(); ++k) out << (k ? "," : "") << js(i18n::tr(it.opts[k]));
                out << "],\"v\":" << (it.i && !it.opts.empty() ? (*it.i % int(it.opts.size())) : 0);
                if (it.enter) out << ",\"en\":1";
                break;
            }
            case Type::Multi:
            case Type::Acts: {
                out << ",\"o\":[";
                for (size_t k = 0; k < it.opts.size(); ++k) out << (k ? "," : "") << js(it.opts[k]);
                out << "],\"bs\":[";
                for (size_t k = 0; k < it.bs.size(); ++k) out << (k ? "," : "") << (it.bs[k] && *it.bs[k] ? 1 : 0);
                out << "],\"od\":[";
                for (size_t k = 0; k < it.optDesc.size(); ++k) out << (k ? "," : "") << js(it.optDesc[k]);
                out << "],\"ox\":[";
                for (size_t k = 0; k < it.optExp.size(); ++k) out << (k ? "," : "") << int(it.optExp[k]);
                out << "]";
                break;
            }
            case Type::Colour: out << ",\"c\":" << (it.i ? *it.i : -1); break;
            case Type::Link: out << ",\"to\":" << it.target; [[fallthrough]];
            default:
                if (it.value) { std::string v; try { v = it.value(); } catch (...) {} if (!v.empty()) out << ",\"val\":" << js(v); }
            }
            out << "}";
        }
        out << "]}";
    }
    out << "]\n";
    util::log("menu dump written");
}
}  // namespace

void tick(double now, float dt) {
    dumpMenus();
    displayCaptureTick(now);
    updateInput(now);
    captureTick(now);

    if (g_pal.on) {
        palFrame();
        pads::block(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);  // searching: every key
    } else if (g_text.active) {
        textInputFrame();
        pads::block(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV);  // typing: every key
    } else {
        if (g_btn[B_TOGGLE].pressed) { if (g_open) close(); else open(); }
        else if (g_open) navigate();
        newTick(now);
        // Every key while a hotkey is being set, and (0.11.0) while the Esc that cleared one is held and half a second
        // after: Esc is the game's pause menu.
        if (g_swallowUp == VK_ESCAPE && g_down[VK_ESCAPE]) g_keepAllUntil = std::max(g_keepAllUntil, now + 0.25);
        const bool keepAll = g_capturing || now < g_keepAllUntil;
        if (g_open || keepAll || (g_blockLinger && anyMenuKeyHeld())) {
            // Only the menu's own keys (WASD still walks and drives), every key while a hotkey is being set; the pad's
            // d-pad, A and B whichever way the layer reads the pad (pads.cpp).
            pads::block((keepAll ? VH_BLOCK_KEYBOARD : pads::kBlockMenuKeys) | VH_BLOCK_PAD_NAV | (g_open && g_pick.on ? pads::kBlockMouse : 0));
        } else {
            g_blockLinger = false;
        }
    }

    // Animation
    float target = g_open ? 1.f : 0.f, step = dt / 0.14f;
    g_tabSlide.t = std::min(1.f, g_tabSlide.t + dt / kTabSlideTime);
    g_fade = g_fade < target ? std::min(target, g_fade + step) : std::max(target, g_fade - step);
    if (!g_nav.empty()) {
        Frame& f = g_nav.back();
        clampScroll(f, int(get(f.menu).items.size()));
        float hlT = float(f.sel - f.top);
        if (g_snap) { g_hl = hlT; g_snap = false; }
        else g_hl += (hlT - g_hl) * (1.f - std::exp(-dt * 24.f));
        if (std::fabs(hlT - g_hl) < 0.002f) g_hl = hlT;
    }
    static double nextMetrics = 0;
    if (now >= nextMetrics) { updateWindowMetrics(); nextMetrics = now + 0.5; }
    g_menuBox.on = g_descBox.on = g_kblBox.on = g_hintBox.on = false;
    if (g_fade > 0.001f) drawMenu();
    if (!settings.cleanMode || g_open) {
        ensureTheme();
        if (settings.keybindsList) drawKeybinds();
        drawNotes(now);
    }
    if (g_pal.on && g_open) drawPalette();
    else if (g_text.active && g_open) drawTextEntry();
    // the mouse cursor, while the colour picker is open: it starts in the middle of the shades
    if (g_open && g_pick.on && g_pickBox.on && !g_pal.on && !g_text.active) {
        mouse::hold(g_pickBox.ix + g_pickBox.iw * 0.5f, g_pickBox.sy + g_pickBox.sh * 0.5f);
        drawCursor(mouse::peek());
    } else mouse::release();
}

}  // namespace ui
