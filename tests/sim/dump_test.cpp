// Prints the whole menu tree, from the main menu through every link (KEROSENE_SIM_DUMP=1): pages, rows, their kind,
// EXP / N/A / NEW, and where links lead. For reviewing the menu's layout.
#include <cstdlib>
#include "kerosene.h"

#include <cstdio>
#include <functional>
#include <set>

void menuDump() {
    std::set<int> seen;
    const char* types[] = {"action", "toggle", "int", "real", "list", "link", "info"};
    std::function<void(int, int)> walk = [&](int id, int depth) {
        if (seen.count(id) || depth > 8) return;
        seen.insert(id);
        ui::rebuildMenu(id);
        const size_t n = ui::get(id).items.size();
        for (size_t i = 0; i < n && i < 60; ++i) {
            const ui::Item it = ui::get(id).items[i];
            const int t = int(it.type);
            std::string to;
            if (it.type == ui::Type::Link && it.target >= 0) to = " -> " + ui::get(it.target).title;
            printf("%*s- %s [%s%s%s]%s\n", depth * 2, "", it.label.c_str(), t >= 0 && t < 7 ? types[t] : "?",
                   it.badge == ui::Badge::Exp ? ",EXP" : it.badge == ui::Badge::NA ? ",N/A" : "", it.newIn ? ",NEW" : "", to.c_str());
            if (const char* d = getenv("KEROSENE_SIM_DUMP"); d && std::string(d) == "desc" && !it.desc.empty())
                printf("DESC\t%s\t%s\t%s\n", ui::get(id).title.c_str(), it.label.c_str(), it.desc.c_str());
            if (it.type == ui::Type::Link && it.target >= 0) {
                if (seen.count(it.target)) printf("%*s  (already listed)\n", depth * 2 + 2, "");
                else walk(it.target, depth + 1);
            }
        }
        if (n > 60) printf("%*s  ... %zu rows in all\n", depth * 2, "", n);
    };
    printf("MAIN MENU\n");
    walk(0, 0);
    printf("pages reached: %zu of %d\n", seen.size(), ui::menuCount());
    for (int i = 0; i < ui::menuCount(); ++i)
        if (!seen.count(i)) printf("  unreached: %s (%zu rows)\n", ui::get(i).title.c_str(), ui::get(i).items.size());
    // Remember Options keys of every row reached (KEROSENE_SIM_DUMP=keys): a reorganization must keep them.
    if (const char* d = getenv("KEROSENE_SIM_DUMP"); d && std::string(d) == "keys")
        remember::eachKey([](const std::string& k) { printf("KEY %s\n", k.c_str()); });
}

// ---- the menu tree as JSON (KEROSENE_SIM_DUMP=json, 0.12.0): the website's menu replica is built from this file, so it
// shows the menu exactly as the code builds it (tools/export_menu.sh writes docs/menu.json). Every page reachable from
// the main menu, with each row's English label and description, kind, value (on / off, the list's options and the one
// chosen, a number row's steps), right-hand text, EXP / N/A, NEW (this release series only) and where a link leads. A
// link that sets something up before its page opens (a category, a saved item) gets that page as it is then, its own
// copy (up to 40 per page; past that the first copy is reused).
#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace {
std::string jstr(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': break;
        case '\t': o += "\\t"; break;
        default:
            if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += char(c);
        }
    }
    return o + "\"";
}
std::string fmtNum(const char* fmt, double v, bool isInt) {
    char b[96];
    if (isInt) snprintf(b, sizeof b, fmt && *fmt ? fmt : "%d", int(v));
    else snprintf(b, sizeof b, fmt && *fmt ? fmt : "%.2f", v);
    return b;
}
// The release series the menu's NEW tags belong to ("0.12." for 0.12.x).
std::string series() {
    std::string v = KEROSENE_VERSION_STRING;
    const size_t d = v.find('.', v.find('.') + 1);
    return v.substr(0, d == std::string::npos ? v.find('-') : d + 1);
}
}  // namespace

void menuExportJson(const char* path) {
    const std::string ser = series();
    auto isNew = [&](const char* v) { return v && std::string(v).rfind(ser, 0) == 0; };
    std::map<std::string, std::string> pages;  // id -> JSON
    std::vector<std::string> order;
    std::map<int, std::string> firstId;        // menu id -> the id of its first copy
    std::map<int, int> copies;
    int hotkeysPage = -1;
    for (int i = 0; i < ui::menuCount(); ++i)
        if (ui::get(i).title == "Hotkeys") hotkeysPage = i;
    auto baseId = [&](int id) -> std::string {
        if (id == 0) return "main";
        std::string t = ui::get(id).title;
        if (t == "Settings") return "settings";
        if (t == "Hotkeys") return "hotkeys";
        return "m" + std::to_string(id);
    };
    std::function<std::string(int, bool)> walk = [&](int id, bool ownCopy) -> std::string {
        std::string pid = baseId(id);
        if (firstId.count(id)) {
            if (!ownCopy || copies[id] >= 40) return firstId[id];
            pid += "_" + std::to_string(++copies[id]);
        } else {
            firstId[id] = pid;
            copies[id] = 0;
        }
        if (pages.count(pid)) return pid;
        pages[pid] = "";  // reserved: a link back to it while it's being written
        order.push_back(pid);
        ui::rebuildMenu(id);
        // Copy the rows first: walking a link can rebuild this page (a shared page set up for another item).
        const std::vector<ui::Item> rows = ui::get(id).items;
        const std::string title = ui::get(id).title;
        std::string items;
        for (const ui::Item& it : rows) {
            std::string j = "{\"label\":" + jstr(it.label) + ",\"desc\":" + jstr(it.desc);
            switch (it.type) {
            case ui::Type::Action: j += ",\"type\":\"action\""; break;
            case ui::Type::Toggle: j += ",\"type\":\"toggle\",\"on\":" + std::string(it.b && *it.b ? "true" : "false"); break;
            case ui::Type::Info: j += ",\"type\":\"info\""; break;
            case ui::Type::Link: j += ",\"type\":\"link\""; break;
            default: {  // Int, Float, List: the options as the menu shows them
                std::vector<std::string> vals;
                int cur = 0;
                if (it.type == ui::Type::List) {
                    vals = it.opts;
                    cur = it.i ? std::clamp(*it.i, 0, std::max(0, int(vals.size()) - 1)) : 0;
                } else if (it.type == ui::Type::Int) {
                    const int step = std::max(1, it.istep), n = (it.imax - it.imin) / step + 1;
                    const int at = it.i ? (*it.i - it.imin) / step : 0;
                    const int from = n <= 401 ? 0 : std::clamp(at - 200, 0, n - 401), to = n <= 401 ? n : from + 401;
                    for (int k = from; k < to; ++k) vals.push_back(fmtNum(it.fmt, it.imin + k * step, true));
                    cur = std::clamp(at - from, 0, int(vals.size()) - 1);
                } else {
                    const float step = it.fstep > 0 ? it.fstep : 0.1f;
                    const int n = int((it.fmax - it.fmin) / step + 0.5f) + 1;
                    const int at = it.f ? int((*it.f - it.fmin) / step + 0.5f) : 0;
                    const int from = n <= 401 ? 0 : std::clamp(at - 200, 0, n - 401), to = n <= 401 ? n : from + 401;
                    for (int k = from; k < to; ++k) vals.push_back(fmtNum(it.fmt, it.fmin + k * step, false));
                    cur = std::clamp(at - from, 0, int(vals.size()) - 1);
                }
                if (vals.empty()) vals.push_back("-");
                j += ",\"type\":\"list\",\"values\":[";
                for (size_t k = 0; k < vals.size(); ++k) j += (k ? "," : "") + jstr(vals[k]);
                j += "],\"value\":" + std::to_string(cur);
            }
            }
            if (it.value) {
                const std::string v = it.value();
                if (!v.empty()) j += ",\"info\":" + jstr(v);
            }
            if (it.badge == ui::Badge::Exp) j += ",\"badge\":\"exp\"";
            if (it.badge == ui::Badge::NA) j += ",\"badge\":\"na\"";
            if (isNew(it.newIn)) j += ",\"isNew\":true";
            if (id == hotkeysPage)
                for (int h = 0; h < int(ui::Hotkey::ReloadPlugins); ++h)  // Reload Plugins is ViceHook's key, not one of these
                    if (it.label == ui::hotkeyLabel(ui::Hotkey(h))) j += ",\"hotkey\":" + std::to_string(h);
            if (it.type == ui::Type::Link && it.target >= 0) {
                const bool own = bool(it.fn) && bool(ui::get(it.target).rebuild);
                if (it.fn) it.fn();  // what entering it sets up (a category, a saved item)
                std::string to = walk(it.target, own);
                j += ",\"to\":" + jstr(to);
                if (isNew(ui::get(it.target).newIn)) j += ",\"isNew\":true";
            }
            items += (items.empty() ? "" : ",\n") + j + "}";
        }
        pages[pid] = jstr(pid) + ":{\"title\":" + jstr(title) + ",\"items\":[\n" + items + "]}";
        return pid;
    };
    walk(0, false);
    FILE* f = fopen(path, "w");
    if (!f) { printf("menu json: can't write %s\n", path); return; }
    fprintf(f, "{\"version\":%s,\"pages\":{\n", jstr(KEROSENE_VERSION_STRING).c_str());
    for (size_t i = 0; i < order.size(); ++i) fprintf(f, "%s%s\n", pages[order[i]].c_str(), i + 1 < order.size() ? "," : "");
    fprintf(f, "}}\n");
    fclose(f);
    size_t rows = 0;
    for (auto& [k, v] : pages) rows += std::count(v.begin(), v.end(), '\n');
    printf("menu json: %zu pages, about %zu rows -> %s\n", order.size(), rows, path);
}
