// See unpack.h.
#include "unpack.h"

#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

#include "third_party/miniz/miniz.h"

namespace fs = std::filesystem;

namespace unpack
{
    namespace
    {
        std::wstring wide(const std::string &s)
        {
            if (s.empty())
                return {};
            const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
            std::wstring w(size_t(n), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
            return w;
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

        std::string winError(DWORD code)
        {
            wchar_t *msg = nullptr;
            FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                           nullptr, code, 0, reinterpret_cast<wchar_t *>(&msg), 0, nullptr);
            std::wstring text = msg ? msg : L"";
            LocalFree(msg);
            while (!text.empty() && (text.back() == L'\n' || text.back() == L'\r' || text.back() == L' ' ||
                                     text.back() == L'.'))
                text.pop_back();
            return utf8(text) + " (Windows error " + std::to_string(code) + ")";
        }

        // An archive name (UTF-8, / or \) as a path under `root`; false for absolute names, drives and "..".
        bool safeJoin(const fs::path &root, const std::string &name, fs::path &out)
        {
            out = root;
            bool any = false;
            size_t i = 0;
            while (i <= name.size())
            {
                size_t j = name.find_first_of("/\\", i);
                if (j == std::string::npos)
                    j = name.size();
                const std::string part = name.substr(i, j - i);
                i = j + 1;
                if (part.empty() || part == ".")
                    continue;
                if (part == ".." || part.find(':') != std::string::npos)
                    return false;
                out /= wide(part);
                any = true;
            }
            return any;
        }

        bool makeDirs(const fs::path &dir, std::string &err)
        {
            std::error_code ec;
            fs::create_directories(longPath(dir), ec);
            if (ec && !fs::is_directory(longPath(dir)))
            {
                err = "could not create " + utf8(dir.wstring()) + ": " + ec.message();
                return false;
            }
            return true;
        }

        struct OutFile
        {
            HANDLE h = INVALID_HANDLE_VALUE;
            ~OutFile()
            {
                if (h != INVALID_HANDLE_VALUE)
                    CloseHandle(h);
            }
            bool open(const fs::path &p, std::string &err)
            {
                if (!makeDirs(p.parent_path(), err))
                    return false;
                h = CreateFileW(longPath(p).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                                nullptr);
                if (h == INVALID_HANDLE_VALUE)
                {
                    err = "could not create " + utf8(p.wstring()) + ": " + winError(GetLastError());
                    return false;
                }
                return true;
            }
            bool write(const void *data, size_t n)
            {
                const char *c = static_cast<const char *>(data);
                while (n)
                {
                    DWORD done = 0;
                    const DWORD chunk = DWORD(n > (1u << 30) ? (1u << 30) : n);
                    if (!WriteFile(h, c, chunk, &done, nullptr) || !done)
                        return false;
                    c += done;
                    n -= done;
                }
                return true;
            }
        };

        // ---- zip -------------------------------------------------------------------------------------------------

        size_t zipWrite(void *opaque, mz_uint64, const void *data, size_t n)
        {
            return static_cast<OutFile *>(opaque)->write(data, n) ? n : 0;
        }

        bool unzip(const fs::path &file, const fs::path &into, const Progress &progress, const Cancelled &cancelled,
                   std::string &err)
        {
            FILE *f = nullptr;
            if (_wfopen_s(&f, longPath(file).c_str(), L"rb") || !f)
            {
                err = "could not open " + utf8(file.filename().wstring());
                return false;
            }
            mz_zip_archive zip{};
            if (!mz_zip_reader_init_cfile(&zip, f, 0, 0))
            {
                err = "not a zip archive (" + std::string(mz_zip_get_error_string(mz_zip_get_last_error(&zip))) + ")";
                std::fclose(f);
                return false;
            }
            bool ok = true;
            const mz_uint count = mz_zip_reader_get_num_files(&zip);
            for (mz_uint i = 0; ok && i < count; ++i)
            {
                if (cancelled && cancelled())
                {
                    err = "stopped";
                    ok = false;
                    break;
                }
                mz_zip_archive_file_stat st{};
                if (!mz_zip_reader_file_stat(&zip, i, &st))
                {
                    err = "a damaged zip entry";
                    ok = false;
                    break;
                }
                fs::path out;
                if (!safeJoin(into, st.m_filename, out))
                {
                    if (st.m_is_directory) // "./" and the like
                        continue;
                    err = "an entry outside the folder: " + std::string(st.m_filename);
                    ok = false;
                    break;
                }
                if (st.m_is_directory)
                {
                    ok = makeDirs(out, err);
                    continue;
                }
                OutFile o;
                if (!o.open(out, err))
                {
                    ok = false;
                    break;
                }
                if (!mz_zip_reader_extract_to_callback(&zip, i, zipWrite, &o, 0))
                {
                    err = "could not unpack " + std::string(st.m_filename) + " (" +
                          mz_zip_get_error_string(mz_zip_get_last_error(&zip)) + ")";
                    ok = false;
                }
                if (progress && (i & 63) == 0)
                    progress(double(i) / double(count));
            }
            mz_zip_reader_end(&zip);
            std::fclose(f);
            return ok;
        }

        // ---- tar.gz ----------------------------------------------------------------------------------------------

        // Reads a file, through gzip's deflate when it is .gz, as a stream.
        class Source
        {
        public:
            ~Source()
            {
                if (inflating_)
                    mz_inflateEnd(&z_);
                if (h_ != INVALID_HANDLE_VALUE)
                    CloseHandle(h_);
            }

            bool open(const fs::path &file, std::string &err)
            {
                h_ = CreateFileW(longPath(file).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
                if (h_ == INVALID_HANDLE_VALUE)
                {
                    err = "could not open " + utf8(file.filename().wstring()) + ": " + winError(GetLastError());
                    return false;
                }
                LARGE_INTEGER size{};
                GetFileSizeEx(h_, &size);
                size_ = double(size.QuadPart);
                if (!fill())
                    return true; // empty: read() reports the end
                if (end_ - pos_ >= 2 && in_[pos_] == 0x1f && in_[pos_ + 1] == 0x8b)
                    return gzipHeader(err);
                return true;
            }

            // Fills exactly n bytes; false at the end or on an error (err set on an error).
            bool read(void *dst, size_t n, std::string &err)
            {
                unsigned char *d = static_cast<unsigned char *>(dst);
                while (n)
                {
                    if (!inflating_)
                    {
                        if (pos_ == end_ && !fill())
                            return false;
                        const size_t k = std::min(n, end_ - pos_);
                        std::memcpy(d, in_.data() + pos_, k);
                        pos_ += k;
                        d += k;
                        n -= k;
                        continue;
                    }
                    if (done_)
                        return false;
                    if (pos_ == end_ && !fill())
                    {
                        err = "the archive ends too early";
                        return false;
                    }
                    z_.next_in = in_.data() + pos_;
                    z_.avail_in = unsigned(end_ - pos_);
                    z_.next_out = d;
                    z_.avail_out = unsigned(std::min<size_t>(n, 1u << 30));
                    const int r = mz_inflate(&z_, MZ_NO_FLUSH);
                    pos_ = end_ - z_.avail_in;
                    const size_t got = size_t(z_.next_out - d);
                    d += got;
                    n -= got;
                    if (r == MZ_STREAM_END)
                        done_ = true;
                    else if (r != MZ_OK && !(r == MZ_BUF_ERROR && got))
                    {
                        err = "the archive is damaged (deflate error " + std::to_string(r) + ")";
                        return false;
                    }
                }
                return true;
            }

            double fraction() const { return size_ > 0 ? readTotal_ / size_ : 0.0; }

        private:
            bool fill()
            {
                // Keep unread bytes, then read more behind them.
                if (pos_ < end_)
                    std::memmove(in_.data(), in_.data() + pos_, end_ - pos_);
                end_ -= pos_;
                pos_ = 0;
                DWORD got = 0;
                if (!ReadFile(h_, in_.data() + end_, DWORD(in_.size() - end_), &got, nullptr) || !got)
                    return false;
                end_ += got;
                readTotal_ += got;
                return true;
            }

            bool need(size_t n)
            {
                while (end_ - pos_ < n)
                    if (!fill())
                        return false;
                return true;
            }

            bool gzipHeader(std::string &err)
            {
                err = "a damaged gzip header";
                if (!need(10) || in_[pos_ + 2] != 8)
                    return false;
                const unsigned flags = in_[pos_ + 3];
                pos_ += 10;
                if (flags & 4) // FEXTRA
                {
                    if (!need(2))
                        return false;
                    const size_t len = in_[pos_] | (size_t(in_[pos_ + 1]) << 8);
                    pos_ += 2;
                    if (!need(len))
                        return false;
                    pos_ += len;
                }
                for (unsigned bit : {8u, 16u}) // FNAME, FCOMMENT: zero-terminated
                    if (flags & bit)
                        for (;;)
                        {
                            if (!need(1))
                                return false;
                            if (in_[pos_++] == 0)
                                break;
                        }
                if (flags & 2) // FHCRC
                {
                    if (!need(2))
                        return false;
                    pos_ += 2;
                }
                if (mz_inflateInit2(&z_, -MZ_DEFAULT_WINDOW_BITS) != MZ_OK)
                    return false;
                inflating_ = true;
                err.clear();
                return true;
            }

            HANDLE h_ = INVALID_HANDLE_VALUE;
            std::vector<unsigned char> in_ = std::vector<unsigned char>(1 << 20);
            size_t pos_ = 0, end_ = 0;
            double size_ = 0, readTotal_ = 0;
            mz_stream z_{};
            bool inflating_ = false, done_ = false;
        };

        unsigned long long tarNumber(const unsigned char *f, size_t n)
        {
            if (f[0] & 0x80) // base-256 (GNU, for sizes of 8 GB and more)
            {
                unsigned long long v = f[0] & 0x7f;
                for (size_t i = 1; i < n; ++i)
                    v = (v << 8) | f[i];
                return v;
            }
            unsigned long long v = 0;
            for (size_t i = 0; i < n && f[i]; ++i)
                if (f[i] >= '0' && f[i] <= '7')
                    v = v * 8 + (f[i] - '0');
            return v;
        }

        std::string tarText(const unsigned char *f, size_t n)
        {
            size_t len = 0;
            while (len < n && f[len])
                ++len;
            return std::string(reinterpret_cast<const char *>(f), len);
        }

        // The "path" (or "linkpath") record of a pax extended header.
        std::string paxValue(const std::string &data, const std::string &key)
        {
            size_t i = 0;
            while (i < data.size())
            {
                const size_t space = data.find(' ', i);
                if (space == std::string::npos)
                    break;
                const size_t len = size_t(std::strtoull(data.c_str() + i, nullptr, 10));
                if (!len || i + len > data.size())
                    break;
                const std::string rec = data.substr(space + 1, i + len - space - 2); // without the newline
                const size_t eq = rec.find('=');
                if (eq != std::string::npos && rec.substr(0, eq) == key)
                    return rec.substr(eq + 1);
                i += len;
            }
            return {};
        }

        bool untar(const fs::path &file, const fs::path &into, const Progress &progress, const Cancelled &cancelled,
                   std::string &err)
        {
            Source src;
            if (!src.open(file, err))
                return false;
            std::string longName, longLink;
            std::vector<char> buf(1 << 20);
            unsigned long long entries = 0;
            unsigned zeroBlocks = 0;
            for (;;)
            {
                if (cancelled && cancelled())
                {
                    err = "stopped";
                    return false;
                }
                unsigned char h[512];
                err.clear();
                if (!src.read(h, sizeof(h), err))
                {
                    if (!err.empty())
                        return false;
                    break; // the end without the two zero blocks: accepted, as tar does
                }
                bool zero = true;
                for (unsigned char c : h)
                    zero = zero && !c;
                if (zero)
                {
                    if (++zeroBlocks == 2)
                        break;
                    continue;
                }
                zeroBlocks = 0;
                unsigned sum = 0;
                for (size_t i = 0; i < 512; ++i)
                    sum += (i >= 148 && i < 156) ? ' ' : h[i];
                if (sum != tarNumber(h + 148, 8))
                {
                    err = "the archive is damaged (a tar header checksum is wrong)";
                    return false;
                }
                const char type = char(h[156]);
                const unsigned long long size = tarNumber(h + 124, 12);
                const unsigned long long padded = (size + 511) & ~511ull;

                // Headers whose data is read whole: long names and pax records.
                if (type == 'L' || type == 'K' || type == 'x' || type == 'g')
                {
                    if (size > (16u << 20))
                    {
                        err = "the archive has an oversized header";
                        return false;
                    }
                    std::string data(size_t(padded), '\0');
                    if (!src.read(data.data(), data.size(), err))
                    {
                        if (err.empty())
                            err = "the archive ends too early";
                        return false;
                    }
                    data.resize(size_t(size));
                    if (type == 'L')
                        longName = data.c_str();
                    else if (type == 'K')
                        longLink = data.c_str();
                    else if (type == 'x')
                    {
                        if (std::string p = paxValue(data, "path"); !p.empty())
                            longName = p;
                        if (std::string p = paxValue(data, "linkpath"); !p.empty())
                            longLink = p;
                    }
                    continue;
                }

                std::string name = longName;
                if (name.empty())
                {
                    name = tarText(h, 100);
                    const std::string prefix = std::memcmp(h + 257, "ustar", 5) == 0 ? tarText(h + 345, 155) : "";
                    if (!prefix.empty())
                        name = prefix + "/" + name;
                }
                std::string link = longLink.empty() ? tarText(h + 157, 100) : longLink;
                longName.clear();
                longLink.clear();

                fs::path out;
                const bool inside = safeJoin(into, name, out);
                if (!inside && type != '5')
                {
                    err = "an entry outside the folder: " + name;
                    return false;
                }
                unsigned long long left = padded;
                if (type == '0' || type == '\0' || type == '7')
                {
                    OutFile o;
                    if (!o.open(out, err))
                        return false;
                    unsigned long long toWrite = size;
                    while (left)
                    {
                        const size_t k = size_t(std::min<unsigned long long>(left, buf.size()));
                        if (!src.read(buf.data(), k, err))
                        {
                            if (err.empty())
                                err = "the archive ends too early";
                            return false;
                        }
                        const size_t w = size_t(std::min<unsigned long long>(toWrite, k));
                        if (w && !o.write(buf.data(), w))
                        {
                            err = "could not write " + utf8(out.wstring()) + ": " + winError(GetLastError());
                            return false;
                        }
                        toWrite -= w;
                        left -= k;
                    }
                }
                else
                {
                    if (type == '5' && inside && !makeDirs(out, err))
                        return false;
                    if (type == '1' || type == '2') // links: a copy of what they name, when it is unpacked already
                    {
                        fs::path target;
                        const std::string from = type == '1' ? link : name.substr(0, name.find_last_of('/') + 1) + link;
                        std::error_code ec;
                        if (safeJoin(into, from, target) && fs::is_regular_file(longPath(target), ec))
                            fs::copy_file(longPath(target), longPath(out), fs::copy_options::overwrite_existing, ec);
                    }
                    while (left) // other types (devices, fifos): their data, if any, is skipped
                    {
                        const size_t k = size_t(std::min<unsigned long long>(left, buf.size()));
                        if (!src.read(buf.data(), k, err))
                        {
                            if (err.empty())
                                err = "the archive ends too early";
                            return false;
                        }
                        left -= k;
                    }
                }
                if (progress && (++entries & 63) == 0)
                    progress(src.fraction());
            }
            return true;
        }

        bool endsWith(const std::wstring &s, const wchar_t *tail)
        {
            const size_t n = wcslen(tail);
            return s.size() >= n && _wcsicmp(s.c_str() + s.size() - n, tail) == 0;
        }
    }

    fs::path longPath(const fs::path &p)
    {
        std::wstring s = p.wstring();
        if (s.rfind(L"\\\\?\\", 0) == 0)
            return p;
        std::error_code ec;
        s = fs::absolute(p, ec).lexically_normal().wstring();
        for (auto &c : s)
            if (c == L'/')
                c = L'\\';
        if (s.rfind(L"\\\\", 0) == 0)
            return L"\\\\?\\UNC\\" + s.substr(2);
        return L"\\\\?\\" + s;
    }

    bool archive(const fs::path &file, const fs::path &into, const Progress &progress, const Cancelled &cancelled,
                 std::string &err)
    {
        const std::wstring name = file.filename().wstring();
        if (endsWith(name, L".zip"))
            return unzip(file, into, progress, cancelled, err);
        if (endsWith(name, L".tar.gz") || endsWith(name, L".tgz") || endsWith(name, L".tar"))
            return untar(file, into, progress, cancelled, err);
        err = "unknown archive type: " + utf8(name);
        return false;
    }

    bool moveFolder(const fs::path &from, const fs::path &to, const Log &log, std::string &err)
    {
        std::error_code ec;
        // A virus scanner or the search indexer opens new files for a moment; waiting usually lets the rename work.
        const int waitsMs[] = {0, 250, 500, 1000, 2000, 3000, 5000};
        DWORD last = 0;
        for (int ms : waitsMs)
        {
            if (ms)
                std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            if (MoveFileExW(longPath(from).c_str(), longPath(to).c_str(), 0))
            {
                if (ms && log)
                    log("Moved after waiting for the files to be let go");
                return true;
            }
            last = GetLastError();
            if (last != ERROR_ACCESS_DENIED && last != ERROR_SHARING_VIOLATION && last != ERROR_LOCK_VIOLATION)
                break;
        }
        if (log)
            log("Could not rename " + utf8(from.filename().wstring()) + " (" + winError(last) +
                "); copying it instead");

        // Copy, then delete the source; a held file can be read but not moved.
        fs::copy(longPath(from), longPath(to), fs::copy_options::recursive, ec);
        if (ec)
        {
            std::string why = ec.message();
            while (!why.empty() && (why.back() == '.' || why.back() == ' ' || why.back() == '\n' || why.back() == '\r'))
                why.pop_back();
            fs::remove_all(longPath(to), ec);
            err = why + ". Something on this PC (often a virus scanner, or Windows Search) is holding the new files. "
                        "Wait a minute and press Try again; if it repeats, add the DoC Recomp folder to the virus "
                        "scanner's exclusions.";
            return false;
        }
        if (!removeTree(from) && log)
            log("Left part of " + utf8(from.filename().wstring()) + " to delete on a later start (a file is held)");
        return true;
    }

    bool removeTree(const fs::path &dir)
    {
        // std::filesystem::remove_all stops at the first file it cannot delete; this deletes all it can.
        std::error_code ec;
        const fs::path root = longPath(dir);
        if (!fs::exists(root, ec))
            return true;
        std::vector<fs::path> dirs;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
             !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        {
            if (it->is_directory(ec) && !it->is_symlink(ec))
                dirs.push_back(it->path());
            else
            {
                SetFileAttributesW(it->path().c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(it->path().c_str());
            }
        }
        for (auto d = dirs.rbegin(); d != dirs.rend(); ++d)
            RemoveDirectoryW(d->c_str());
        RemoveDirectoryW(root.c_str());
        return !fs::exists(root, ec);
    }
}
