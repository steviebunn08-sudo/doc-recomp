// Add to Steam (stop 77): see steam_shortcut.h.
//
// shortcuts.vdf is Valve's binary KeyValues: a node is <type byte><key, NUL-terminated><value>; type 0x00 is a map
// (its children, then 0x08), 0x01 a NUL-terminated string, 0x02 a 32-bit int, 0x07 a 64-bit int; the file is one map
// whose only child is "shortcuts", a map of entries keyed "0", "1", ... Keys are matched without regard to case
// (Steam itself has written both "AppName" and "appname"). Every node is read and written back as it was, so other
// tools' shortcuts are kept byte for byte.
#include "steam_shortcut.h"
#include "themed_box.h"

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

namespace steam
{
    namespace
    {
        struct Node
        {
            uint8_t type = 0;
            std::string key;
            std::string str;            // 0x01
            std::string raw;            // 0x02 (4 bytes), 0x07 (8 bytes), kept as they are
            std::vector<Node> kids;     // 0x00
        };

        bool parseMap(const std::string &d, size_t &p, std::vector<Node> &out)
        {
            while (p < d.size())
            {
                const uint8_t t = uint8_t(d[p++]);
                if (t == 0x08)
                    return true;
                Node n;
                n.type = t;
                const size_t k = d.find('\0', p);
                if (k == std::string::npos)
                    return false;
                n.key = d.substr(p, k - p);
                p = k + 1;
                if (t == 0x00)
                {
                    if (!parseMap(d, p, n.kids))
                        return false;
                }
                else if (t == 0x01)
                {
                    const size_t e = d.find('\0', p);
                    if (e == std::string::npos)
                        return false;
                    n.str = d.substr(p, e - p);
                    p = e + 1;
                }
                else if (t == 0x02 || t == 0x07)
                {
                    const size_t len = t == 0x02 ? 4 : 8;
                    if (p + len > d.size())
                        return false;
                    n.raw = d.substr(p, len);
                    p += len;
                }
                else
                    return false; // a type Steam does not write here: leave the file alone
                out.push_back(std::move(n));
            }
            return false;
        }

        void write(std::string &o, const std::vector<Node> &nodes)
        {
            for (const Node &n : nodes)
            {
                o += char(n.type);
                o += n.key;
                o += '\0';
                if (n.type == 0x00)
                    write(o, n.kids);
                else if (n.type == 0x01)
                {
                    o += n.str;
                    o += '\0';
                }
                else
                    o += n.raw;
            }
            o += char(0x08);
        }

        bool same(const std::string &a, const std::string &b)
        {
            return a.size() == b.size() && _strnicmp(a.c_str(), b.c_str(), a.size()) == 0;
        }

        Node *child(std::vector<Node> &v, const char *key)
        {
            for (Node &n : v)
                if (same(n.key, key))
                    return &n;
            return nullptr;
        }

        Node str(const char *key, const std::string &v)
        {
            Node n;
            n.type = 0x01;
            n.key = key;
            n.str = v;
            return n;
        }

        Node i32(const char *key, uint32_t v)
        {
            Node n;
            n.type = 0x02;
            n.key = key;
            n.raw.assign(reinterpret_cast<const char *>(&v), 4); // little-endian, as on every PC Steam runs on
            return n;
        }

        void set(std::vector<Node> &v, Node n)
        {
            if (Node *old = child(v, n.key.c_str()))
            {
                n.key = old->key; // keep the spelling the file has
                *old = std::move(n);
            }
            else
                v.push_back(std::move(n));
        }

        std::string utf8(const std::wstring &w)
        {
            if (w.empty())
                return {};
            const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
            std::string s(size_t(n), '\0');
            WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
            return s;
        }

        std::string readFile(const fs::path &p)
        {
            std::ifstream f(p, std::ios::binary);
            std::ostringstream s;
            s << f.rdbuf();
            return s.str();
        }

        uint32_t crc32(const std::string &s)
        {
            uint32_t c = 0xFFFFFFFFu;
            for (unsigned char b : s)
            {
                c ^= b;
                for (int k = 0; k < 8; ++k)
                    c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
            }
            return ~c;
        }

        std::wstring regString(const wchar_t *name)
        {
            wchar_t buf[MAX_PATH * 2]{};
            DWORD size = sizeof(buf);
            if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", name, RRF_RT_REG_SZ, nullptr, buf, &size) !=
                ERROR_SUCCESS)
                return {};
            std::wstring s = buf;
            std::replace(s.begin(), s.end(), L'/', L'\\');
            return s;
        }

        bool steamRunning()
        {
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            if (snap == INVALID_HANDLE_VALUE)
                return false;
            PROCESSENTRY32W e{sizeof(e)};
            bool found = false;
            for (BOOL ok = Process32FirstW(snap, &e); ok && !found; ok = Process32NextW(snap, &e))
                found = _wcsicmp(e.szExeFile, L"steam.exe") == 0;
            CloseHandle(snap);
            return found;
        }

        // The account folders to change: the one last signed in (config\loginusers.vdf, "MostRecent" "1"), else all.
        std::vector<fs::path> accounts(const fs::path &steamDir, bool all)
        {
            std::vector<fs::path> out;
            std::error_code ec;
            for (const auto &e : fs::directory_iterator(steamDir / L"userdata", ec))
            {
                const std::wstring n = e.path().filename().wstring();
                if (e.is_directory(ec) && n != L"0" && !n.empty() &&
                    std::all_of(n.begin(), n.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; }))
                    out.push_back(e.path());
            }
            if (all || out.size() <= 1)
                return out;
            std::istringstream in(readFile(steamDir / L"config" / L"loginusers.vdf"));
            // The account Steam has open now, else the one marked most recent, else the only one it remembers.
            DWORD active = 0, size = sizeof(active);
            if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"ActiveUser", RRF_RT_REG_DWORD,
                             nullptr, &active, &size) == ERROR_SUCCESS &&
                active && fs::is_directory(steamDir / L"userdata" / std::to_wstring(active), ec))
                return {steamDir / L"userdata" / std::to_wstring(active)};
            std::string line, id, recent;
            std::vector<std::string> ids;
            while (std::getline(in, line))
            {
                std::string t;
                for (char c : line)
                    if (c != '"' && c != '\t' && c != ' ' && c != '\r')
                        t += c;
                if (t.size() == 17 && std::all_of(t.begin(), t.end(), [](char c) { return c >= '0' && c <= '9'; }))
                    ids.push_back(id = t);
                else if (_stricmp(t.c_str(), "MostRecent1") == 0 && !id.empty())
                    recent = id;
            }
            if (recent.empty() && ids.size() == 1)
                recent = ids[0];
            if (!recent.empty())
            {
                const unsigned long long account = std::stoull(recent) - 76561197960265728ull;
                const fs::path p = steamDir / L"userdata" / std::to_wstring(account);
                if (fs::is_directory(p, ec))
                    return {p};
            }
            return out;
        }

        bool load(const fs::path &file, std::vector<Node> &root)
        {
            std::error_code ec;
            if (!fs::exists(file, ec))
            {
                Node s;
                s.type = 0x00;
                s.key = "shortcuts";
                root = {s};
                return true;
            }
            const std::string d = readFile(file);
            size_t p = 0;
            root.clear();
            return parseMap(d, p, root) && child(root, "shortcuts") && child(root, "shortcuts")->type == 0x00;
        }

        bool save(const fs::path &file, const std::vector<Node> &root)
        {
            std::error_code ec;
            fs::create_directories(file.parent_path(), ec);
            if (fs::exists(file, ec))
                fs::copy_file(file, fs::path(file) += L".doc-recomp.bak", fs::copy_options::overwrite_existing, ec);
            std::string o;
            write(o, root);
            const fs::path tmp = fs::path(file) += L".doc-recomp.tmp";
            {
                std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
                f.write(o.data(), std::streamsize(o.size()));
                if (!f)
                    return false;
            }
            return MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
        }

        // The library art next to the launcher (steam\, from the payload) as Steam names it in config\grid: the cover
        // "<id>p", the wide capsule "<id>", the hero "<id>_hero" and the logo "<id>_logo", <id> the shortcut's appid.
        struct Art
        {
            const wchar_t *source, *suffix;
        };
        constexpr Art kArt[] = {{L"steam_cover_600x900.png", L"p.png"},
                                {L"steam_capsule_920x430.png", L".png"},
                                {L"steam_hero_1920x620.png", L"_hero.png"},
                                {L"steam_logo_1280x400.png", L"_logo.png"}};

        uint32_t appidOf(Node &entry)
        {
            Node *a = child(entry.kids, "appid");
            uint32_t v = 0;
            if (a && a->type == 0x02 && a->raw.size() == 4)
                memcpy(&v, a->raw.data(), 4);
            return v;
        }

        // Copies the art in, keeping any the player has set for the shortcut already.
        void addArt(const fs::path &account, uint32_t appid, const fs::path &launcherDir)
        {
            std::error_code ec;
            const fs::path grid = account / L"config" / L"grid";
            fs::create_directories(grid, ec);
            for (const Art &a : kArt)
            {
                const fs::path src = launcherDir / L"steam" / a.source, dst = grid / (std::to_wstring(appid) + a.suffix);
                if (fs::exists(src, ec) && !fs::exists(dst, ec))
                    fs::copy_file(src, dst, ec);
            }
        }

        void removeArt(const fs::path &account, uint32_t appid)
        {
            std::error_code ec;
            for (const Art &a : kArt)
                fs::remove(account / L"config" / L"grid" / (std::to_wstring(appid) + a.suffix), ec);
        }

        bool isOurs(Node &entry, const std::string &exeQuoted)
        {
            Node *exe = child(entry.kids, "exe");
            return exe && exe->type == 0x01 && same(exe->str, exeQuoted);
        }

        // Closes Steam if it is open (asking first unless quiet). wasOpen: start it again after.
        bool closeSteam(const std::wstring &steamExe, bool quiet, bool &wasOpen, std::wstring &message)
        {
            wasOpen = steamRunning();
            if (!wasOpen)
                return true;
            if (quiet || themed::box(nullptr,
                                     L"Steam is open. It has to be closed while DoC Recomp changes your Steam library, "
                                     L"or it puts its old list back when it closes.\n\nClose Steam now and start it "
                                     L"again afterwards?",
                                     L"DoC Recomp: Steam", MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
            {
                message = L"Steam is open: nothing was changed. Close Steam and try again.";
                return false;
            }
            ShellExecuteW(nullptr, L"open", steamExe.c_str(), L"-shutdown", nullptr, SW_SHOWNORMAL);
            for (int i = 0; i < 120 && steamRunning(); ++i)
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            if (steamRunning())
            {
                message = L"Steam did not close within a minute: nothing was changed. Close Steam and try again.";
                return false;
            }
            std::this_thread::sleep_for(std::chrono::seconds(1)); // its last writes
            return true;
        }

        bool findSteam(std::wstring &dir, std::wstring &exe, std::wstring &message)
        {
            dir = regString(L"SteamPath");
            exe = regString(L"SteamExe");
            std::error_code ec;
            if (dir.empty() || !fs::is_directory(fs::path(dir) / L"userdata", ec))
            {
                message = L"Steam was not found on this PC (or nobody has signed in to it yet).";
                return false;
            }
            if (exe.empty())
                exe = (fs::path(dir) / L"steam.exe").wstring();
            return true;
        }
    }

    int addShortcut(const fs::path &launcher, const std::wstring &name, bool quiet, std::wstring &message)
    {
        std::wstring steamDir, steamExe;
        if (!findSteam(steamDir, steamExe, message))
            return 1;
        const auto users = accounts(steamDir, false);
        if (users.empty())
        {
            message = L"No Steam account was found on this PC. Sign in to Steam once, then try again.";
            return 1;
        }
        bool wasOpen = false;
        if (!closeSteam(steamExe, quiet, wasOpen, message))
            return 1;

        const std::string exeQuoted = "\"" + utf8(launcher.wstring()) + "\"";
        const std::string dirQuoted = "\"" + utf8(launcher.parent_path().wstring()) + "\"";
        const std::string appName = utf8(name);
        const uint32_t appid = crc32(exeQuoted + appName) | 0x80000000u; // how Steam itself numbers non-Steam games
        int added = 0, updated = 0, failed = 0;
        for (const fs::path &u : users)
        {
            const fs::path file = u / L"config" / L"shortcuts.vdf";
            std::vector<Node> root;
            if (!load(file, root))
            {
                ++failed;
                continue;
            }
            Node &list = *child(root, "shortcuts");
            Node *entry = nullptr;
            int next = 0;
            for (Node &e : list.kids)
            {
                next = std::max(next, atoi(e.key.c_str()) + 1);
                if (!entry && e.type == 0x00 && isOurs(e, exeQuoted))
                    entry = &e;
            }
            if (!entry)
            {
                Node e;
                e.type = 0x00;
                e.key = std::to_string(next);
                e.kids = {i32("appid", appid),
                          str("AppName", appName),
                          str("Exe", exeQuoted),
                          str("StartDir", dirQuoted),
                          str("icon", utf8(launcher.wstring())),
                          str("ShortcutPath", ""),
                          str("LaunchOptions", ""),
                          i32("IsHidden", 0),
                          i32("AllowDesktopConfig", 1),
                          i32("AllowOverlay", 1),
                          i32("OpenVR", 0),
                          i32("Devkit", 0),
                          str("DevkitGameID", ""),
                          i32("DevkitOverrideAppID", 0),
                          i32("LastPlayTime", 0),
                          str("FlatpakAppID", "")};
                Node tags;
                tags.type = 0x00;
                tags.key = "tags";
                e.kids.push_back(tags);
                list.kids.push_back(std::move(e));
                ++added;
            }
            else
            {
                // Already there: the folder or name may have changed; keep the player's own launch options, tags
                // and play time.
                set(entry->kids, str("AppName", appName));
                set(entry->kids, str("StartDir", dirQuoted));
                set(entry->kids, str("icon", utf8(launcher.wstring())));
                ++updated;
            }
            if (!save(file, root))
                ++failed;
            else
                addArt(u, entry ? appidOf(*entry) : appid, launcher.parent_path());
        }
        if (wasOpen)
            ShellExecuteW(nullptr, L"open", steamExe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (failed && !added && !updated)
        {
            message = L"Steam's list of non-Steam games could not be read or written: nothing was changed.";
            return 1;
        }
        message = added ? L"DoC Recomp is now in your Steam library (under Non-Steam games)."
                        : L"DoC Recomp was already in your Steam library; its entry is up to date.";
        if (wasOpen)
            message += L"\n\nSteam is starting again.";
        return 0;
    }

    int removeShortcut(const fs::path &launcher, bool quiet, std::wstring &message)
    {
        std::wstring steamDir, steamExe;
        if (!findSteam(steamDir, steamExe, message))
        {
            message.clear(); // no Steam: nothing to take out, nothing to say
            return 0;
        }
        const std::string exeQuoted = "\"" + utf8(launcher.wstring()) + "\"";
        const auto users = accounts(steamDir, true);
        // Only close Steam when there is something to take out.
        bool any = false;
        for (const fs::path &u : users)
        {
            std::vector<Node> root;
            if (load(u / L"config" / L"shortcuts.vdf", root))
                for (Node &e : child(root, "shortcuts")->kids)
                    any = any || (e.type == 0x00 && isOurs(e, exeQuoted));
        }
        if (!any)
        {
            message.clear(); // nothing to say on an uninstall that never added it
            return 0;
        }
        bool wasOpen = false;
        if (!closeSteam(steamExe, quiet, wasOpen, message))
            return 1;
        int removed = 0;
        for (const fs::path &u : users)
        {
            const fs::path file = u / L"config" / L"shortcuts.vdf";
            std::vector<Node> root;
            if (!load(file, root))
                continue;
            auto &kids = child(root, "shortcuts")->kids;
            const size_t before = kids.size();
            for (Node &e : kids)
                if (e.type == 0x00 && isOurs(e, exeQuoted))
                    removeArt(u, appidOf(e));
            kids.erase(std::remove_if(kids.begin(), kids.end(),
                                      [&](Node &e) { return e.type == 0x00 && isOurs(e, exeQuoted); }),
                       kids.end());
            if (kids.size() == before)
                continue;
            for (size_t i = 0; i < kids.size(); ++i) // Steam expects "0", "1", ... with no gaps
                kids[i].key = std::to_string(i);
            removed += save(file, root) ? int(before - kids.size()) : 0;
        }
        if (wasOpen)
            ShellExecuteW(nullptr, L"open", steamExe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        message = removed ? L"DoC Recomp was taken out of your Steam library." : L"Steam's list could not be changed.";
        return removed ? 0 : 1;
    }
}
