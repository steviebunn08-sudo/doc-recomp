// See update_check.h.
#include "update_check.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <utility>

namespace
{
    // A small JSON reader: enough for GitHub's answer, strict enough to refuse anything broken.
    struct Json
    {
        enum class Kind { Null, Bool, Number, String, Array, Object } kind = Kind::Null;
        bool boolean = false;
        double number = 0;
        std::string text;
        std::vector<Json> items;
        std::vector<std::pair<std::string, Json>> members;

        const Json *get(const char *name) const
        {
            for (const auto &m : members)
                if (m.first == name)
                    return &m.second;
            return nullptr;
        }
        std::string str(const char *name) const
        {
            const Json *j = get(name);
            return j && j->kind == Kind::String ? j->text : std::string();
        }
        bool flag(const char *name) const
        {
            const Json *j = get(name);
            return j && j->kind == Kind::Bool && j->boolean;
        }
    };

    class Reader
    {
    public:
        explicit Reader(const std::string &s) : s_(s) {}
        bool read(Json &out)
        {
            if (!value(out, 0))
                return false;
            space();
            return at_ == s_.size();
        }

    private:
        void space()
        {
            while (at_ < s_.size() && (s_[at_] == ' ' || s_[at_] == '\t' || s_[at_] == '\r' || s_[at_] == '\n'))
                ++at_;
        }
        bool word(const char *w)
        {
            const size_t n = std::char_traits<char>::length(w);
            if (s_.compare(at_, n, w) != 0)
                return false;
            at_ += n;
            return true;
        }
        static void addUtf8(std::string &out, uint32_t c)
        {
            if (c < 0x80)
                out += char(c);
            else if (c < 0x800)
            {
                out += char(0xC0 | (c >> 6));
                out += char(0x80 | (c & 63));
            }
            else if (c < 0x10000)
            {
                out += char(0xE0 | (c >> 12));
                out += char(0x80 | ((c >> 6) & 63));
                out += char(0x80 | (c & 63));
            }
            else
            {
                out += char(0xF0 | (c >> 18));
                out += char(0x80 | ((c >> 12) & 63));
                out += char(0x80 | ((c >> 6) & 63));
                out += char(0x80 | (c & 63));
            }
        }
        bool hex4(uint32_t &c)
        {
            if (at_ + 4 > s_.size())
                return false;
            c = 0;
            for (int i = 0; i < 4; ++i)
            {
                const unsigned char h = static_cast<unsigned char>(s_[at_++]);
                if (!std::isxdigit(h))
                    return false;
                c = c * 16 + uint32_t(std::isdigit(h) ? h - '0' : std::tolower(h) - 'a' + 10);
            }
            return true;
        }
        bool string(std::string &out)
        {
            if (at_ >= s_.size() || s_[at_] != '"')
                return false;
            ++at_;
            while (at_ < s_.size())
            {
                const char c = s_[at_++];
                if (c == '"')
                    return true;
                if (c != '\\')
                {
                    out += c;
                    continue;
                }
                if (at_ >= s_.size())
                    return false;
                const char e = s_[at_++];
                switch (e)
                {
                case '"': case '\\': case '/': out += e; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u':
                {
                    uint32_t u = 0, low = 0;
                    if (!hex4(u))
                        return false;
                    if (u >= 0xD800 && u < 0xDC00)
                    {
                        if (!word("\\u") || !hex4(low) || low < 0xDC00 || low > 0xDFFF)
                            return false;
                        u = 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
                    }
                    addUtf8(out, u);
                    break;
                }
                default: return false;
                }
            }
            return false;
        }
        bool value(Json &out, int depth)
        {
            if (depth > 40)
                return false;
            space();
            if (at_ >= s_.size())
                return false;
            const char c = s_[at_];
            if (c == '"')
            {
                out.kind = Json::Kind::String;
                return string(out.text);
            }
            if (c == '{' || c == '[')
            {
                const bool object = c == '{';
                const char close = object ? '}' : ']';
                out.kind = object ? Json::Kind::Object : Json::Kind::Array;
                ++at_;
                space();
                if (at_ < s_.size() && s_[at_] == close)
                {
                    ++at_;
                    return true;
                }
                for (;;)
                {
                    Json item;
                    std::string name;
                    if (object)
                    {
                        space();
                        if (!string(name))
                            return false;
                        space();
                        if (at_ >= s_.size() || s_[at_++] != ':')
                            return false;
                    }
                    if (!value(item, depth + 1))
                        return false;
                    if (object)
                        out.members.emplace_back(std::move(name), std::move(item));
                    else
                        out.items.push_back(std::move(item));
                    space();
                    if (at_ >= s_.size())
                        return false;
                    const char next = s_[at_++];
                    if (next == close)
                        return true;
                    if (next != ',')
                        return false;
                }
            }
            if (word("true") || word("false"))
            {
                out.kind = Json::Kind::Bool;
                out.boolean = c == 't';
                return true;
            }
            if (word("null"))
                return true;
            const size_t start = at_;
            while (at_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[at_])) || s_[at_] == '-' ||
                                       s_[at_] == '+' || s_[at_] == '.' || s_[at_] == 'e' || s_[at_] == 'E'))
                ++at_;
            if (at_ == start)
                return false;
            out.kind = Json::Kind::Number;
            out.number = std::strtod(s_.substr(start, at_ - start).c_str(), nullptr);
            return true;
        }

        const std::string &s_;
        size_t at_ = 0;
    };

    std::vector<int> numbers(const std::string &v)
    {
        std::vector<int> n;
        size_t i = !v.empty() && (v[0] == 'v' || v[0] == 'V') ? 1 : 0;
        while (i < v.size() && std::isdigit(static_cast<unsigned char>(v[i])))
        {
            int x = 0;
            while (i < v.size() && std::isdigit(static_cast<unsigned char>(v[i])))
                x = (std::min)(x * 10 + (v[i++] - '0'), 99999999);
            n.push_back(x);
            if (i < v.size() && v[i] == '.')
                ++i;
            else
                break;
        }
        return n;
    }

    std::string lower(std::string s)
    {
        for (char &c : s)
            c = char(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    bool startsWith(const std::string &s, const char *with) { return s.rfind(with, 0) == 0; }
    bool endsWith(const std::string &s, const std::string &with)
    {
        return s.size() >= with.size() && s.compare(s.size() - with.size(), with.size(), with) == 0;
    }

    // One line without Markdown's marks: **bold**, `code`, [text](address).
    std::string plain(const std::string &line)
    {
        std::string out;
        for (size_t i = 0; i < line.size(); ++i)
        {
            if (line[i] == '*' && i + 1 < line.size() && line[i + 1] == '*')
            {
                ++i;
                continue;
            }
            if (line[i] == '`')
                continue;
            if (line[i] == '[')
            {
                const size_t mid = line.find("](", i), end = mid == std::string::npos ? mid : line.find(')', mid);
                if (end != std::string::npos)
                {
                    out += line.substr(i + 1, mid - i - 1);
                    i = end;
                    continue;
                }
            }
            out += line[i];
        }
        return out;
    }
}

namespace update
{
    int compareVersions(const std::string &a, const std::string &b)
    {
        const std::vector<int> x = numbers(a), y = numbers(b);
        for (size_t i = 0; i < (std::max)(x.size(), y.size()); ++i)
        {
            const int p = i < x.size() ? x[i] : 0, q = i < y.size() ? y[i] : 0;
            if (p != q)
                return p < q ? -1 : 1;
        }
        return 0;
    }

    bool newestRelease(const std::string &json, Release &out)
    {
        Json root;
        if (!Reader(json).read(root) || root.kind != Json::Kind::Array)
            return false;
        bool found = false;
        for (const Json &r : root.items)
        {
            std::string tag = r.str("tag_name");
            if (r.flag("draft") || numbers(tag).empty())
                continue;
            if (tag[0] == 'v' || tag[0] == 'V')
                tag.erase(0, 1);
            const Json *assets = r.get("assets");
            if (!assets || (found && compareVersions(tag, out.version) <= 0))
                continue;
            for (const Json &a : assets->items)
            {
                const std::string name = a.str("name"), digest = lower(a.str("digest"));
                // A plain file name, so it can only land in the updates folder.
                if (!startsWith(name, "DoC-Recomp-Setup-") || !endsWith(lower(name), ".exe") ||
                    name.find_first_of("/\\:") != std::string::npos || !startsWith(digest, "sha256:") ||
                    digest.size() != 7 + 64)
                    continue;
                const Json *size = a.get("size");
                out = Release{};
                out.version = tag;
                out.notes = r.str("body");
                out.url = a.str("browser_download_url");
                out.file = name;
                out.sha256 = digest.substr(7);
                out.size = size && size->number > 0 ? static_cast<unsigned long long>(size->number) : 0;
                found = true;
                break;
            }
        }
        return found;
    }

    std::string whatIsNew(const std::string &markdown, size_t maxChars)
    {
        std::vector<std::string> all, section;
        std::istringstream in(markdown);
        std::string line;
        bool inside = false, had = false;
        while (std::getline(in, line))
        {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
                line.pop_back();
            if (!line.empty() && line[0] == '#')
            {
                inside = !had && lower(line).find("new") != std::string::npos;
                had = had || inside;
                if (inside)
                    continue;
                line.erase(0, (std::min)(line.find_first_not_of("# "), line.size()));
            }
            const std::string p = plain(line);
            all.push_back(p);
            if (inside)
                section.push_back(p);
        }
        std::string out;
        for (const std::string &l : had ? section : all)
            if (!l.empty() || (!out.empty() && !endsWith(out, "\n\n"))) // no blank lines first, never two in a row
                out += l + "\n";
        while (!out.empty() && out.back() == '\n')
            out.pop_back();
        if (out.size() > maxChars)
        {
            size_t cut = out.find_last_of(" \n", maxChars);
            if (cut == std::string::npos || cut == 0)
                cut = maxChars;
            while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80) // not inside a character
                --cut;
            out = out.substr(0, cut) + "...";
        }
        return out;
    }
}
