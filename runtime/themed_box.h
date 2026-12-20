// A message box in the port's look (stop 77, the playtester's ask): the settings window's and the installer's dark
// crimson and brass, a dark title bar and frame, drawn buttons. A drop-in for MessageBoxW with the flags this project
// uses: MB_OK, MB_OKCANCEL, MB_YESNO, MB_YESNOCANCEL; MB_ICONERROR / MB_ICONWARNING / MB_ICONQUESTION / MB_ICONINFORMATION;
// MB_DEFBUTTON2. Returns IDOK, IDCANCEL, IDYES or IDNO like MessageBoxW. Header-only, Win32 only, used by the
// launcher (launcher/) and the game's settings window (runtime/launcher.cpp); needs nothing extra to link (dwmapi is
// looked up at run time).
#pragma once

#include <windows.h>

#include <algorithm>
#include <string>
#include <vector>

namespace themed
{
    // Set by a program whose boxes are translated: gives the buttons' texts (OK, Cancel, Yes, No) in its language.
    inline std::wstring (*g_buttonText)(const wchar_t *english) = nullptr;

    namespace detail
    {
        constexpr COLORREF kBg = RGB(18, 8, 8), kPanel = RGB(46, 16, 15), kPanelHi = RGB(74, 24, 21),
                           kLine = RGB(128, 42, 34), kText = RGB(234, 228, 222), kGold = RGB(216, 178, 76),
                           kCoral = RGB(222, 108, 84), kRed = RGB(232, 64, 56);

        struct Box
        {
            std::wstring text, title;
            UINT type = 0;
            int result = IDCANCEL;
            bool done = false;
            int dpi = 96;
            HFONT font = nullptr, markFont = nullptr;
            HBRUSH bg = nullptr;
            RECT textRect{}, markRect{};
            std::vector<std::pair<int, HWND>> buttons; // id, window
        };

        inline int px(const Box &b, int v) { return MulDiv(v, b.dpi, 96); }

        inline void darkFrame(HWND h)
        {
            using SetAttr = HRESULT(WINAPI *)(HWND, DWORD, LPCVOID, DWORD);
            static SetAttr set = []() -> SetAttr {
                HMODULE m = LoadLibraryW(L"dwmapi.dll");
                return m ? reinterpret_cast<SetAttr>(reinterpret_cast<void *>(GetProcAddress(m, "DwmSetWindowAttribute")))
                         : nullptr;
            }();
            if (!set)
                return;
            const BOOL dark = TRUE;
            const COLORREF caption = kBg, border = RGB(60, 22, 20), text = kText;
            set(h, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
            set(h, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));
            set(h, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof(border));
            set(h, 36 /* DWMWA_TEXT_COLOR */, &text, sizeof(text));
        }

        // The mark at the left: a red cross, an amber !, a brass ? or i (Segoe UI Symbol).
        inline void mark(UINT type, const wchar_t *&glyph, COLORREF &colour)
        {
            switch (type & MB_ICONMASK)
            {
            case MB_ICONERROR: glyph = L"\x2718"; colour = kRed; break;
            case MB_ICONWARNING: glyph = L"!"; colour = kGold; break;
            case MB_ICONQUESTION: glyph = L"?"; colour = kGold; break;
            case MB_ICONINFORMATION: glyph = L"i"; colour = kGold; break;
            default: glyph = nullptr; colour = kText; break;
            }
        }

        inline LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
        {
            Box *b = reinterpret_cast<Box *>(GetWindowLongPtrW(h, GWLP_USERDATA));
            switch (msg)
            {
            case WM_NCCREATE:
                SetWindowLongPtrW(h, GWLP_USERDATA,
                                  reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW *>(lp)->lpCreateParams));
                break;
            case WM_ERASEBKGND:
            {
                RECT r;
                GetClientRect(h, &r);
                FillRect(HDC(wp), &r, b->bg);
                return 1;
            }
            case WM_PAINT:
            {
                PAINTSTRUCT ps;
                HDC dc = BeginPaint(h, &ps);
                SetBkMode(dc, TRANSPARENT);
                const wchar_t *glyph;
                COLORREF colour;
                mark(b->type, glyph, colour);
                if (glyph)
                {
                    HGDIOBJ oldPen = SelectObject(dc, CreatePen(PS_SOLID, px(*b, 2), colour));
                    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
                    Ellipse(dc, b->markRect.left, b->markRect.top, b->markRect.right, b->markRect.bottom);
                    DeleteObject(SelectObject(dc, oldPen));
                    SelectObject(dc, oldBrush);
                    SelectObject(dc, b->markFont);
                    SetTextColor(dc, colour);
                    RECT m = b->markRect;
                    DrawTextW(dc, glyph, -1, &m, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                }
                SelectObject(dc, b->font);
                SetTextColor(dc, kText);
                RECT t = b->textRect;
                DrawTextW(dc, b->text.c_str(), -1, &t, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
                EndPaint(h, &ps);
                return 0;
            }
            case WM_DRAWITEM:
            {
                const auto &d = *reinterpret_cast<const DRAWITEMSTRUCT *>(lp);
                RECT r = d.rcItem;
                const bool pressed = (d.itemState & ODS_SELECTED) != 0, focus = (d.itemState & ODS_FOCUS) != 0;
                const bool primary = int(d.CtlID) == IDOK || int(d.CtlID) == IDYES;
                HBRUSH fill = CreateSolidBrush(pressed ? kPanelHi : primary ? RGB(150, 46, 36) : kPanel);
                FillRect(d.hDC, &r, fill);
                DeleteObject(fill);
                HBRUSH f = CreateSolidBrush(focus ? kGold : kLine);
                FrameRect(d.hDC, &r, f);
                if (focus)
                {
                    InflateRect(&r, -1, -1);
                    FrameRect(d.hDC, &r, f);
                }
                DeleteObject(f);
                wchar_t label[32] = L"";
                GetWindowTextW(d.hwndItem, label, 32);
                SelectObject(d.hDC, b->font);
                SetBkMode(d.hDC, TRANSPARENT);
                SetTextColor(d.hDC, kText);
                r = d.rcItem;
                DrawTextW(d.hDC, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                return TRUE;
            }
            case WM_COMMAND:
                if (HIWORD(wp) == BN_CLICKED)
                {
                    const int id = LOWORD(wp);
                    // Escape arrives as IDCANCEL: with Yes / No it means No.
                    b->result = id == IDCANCEL && (b->type & MB_TYPEMASK) == MB_YESNO ? IDNO : id;
                    b->done = true;
                    return 0;
                }
                break;
            case WM_CLOSE:
                b->result = (b->type & MB_TYPEMASK) == MB_YESNO ? IDNO : (b->type & MB_TYPEMASK) == MB_OK ? IDOK : IDCANCEL;
                b->done = true;
                return 0;
            }
            return DefWindowProcW(h, msg, wp, lp);
        }
    }

    inline int box(HWND owner, const std::wstring &text, const std::wstring &title, UINT type)
    {
        using namespace detail;
        Box b;
        b.text = text;
        b.title = title;
        b.type = type;
        HDC screen = GetDC(nullptr);
        b.dpi = GetDeviceCaps(screen, LOGPIXELSY);
        NONCLIENTMETRICSW ncm{sizeof(ncm)};
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
        b.font = CreateFontIndirectW(&ncm.lfMessageFont);
        LOGFONTW mf = ncm.lfMessageFont;
        mf.lfHeight = -px(b, 20);
        mf.lfWeight = FW_BOLD;
        wcscpy_s(mf.lfFaceName, L"Segoe UI Symbol");
        b.markFont = CreateFontIndirectW(&mf);
        b.bg = CreateSolidBrush(kBg);

        // Lay out: the mark, the text wrapped at about 440 px, the buttons under it on the right.
        const wchar_t *glyph;
        COLORREF colour;
        mark(type, glyph, colour);
        const int pad = px(b, 20), markSize = glyph ? px(b, 36) : 0, gap = glyph ? px(b, 16) : 0;
        RECT measure{0, 0, px(b, 440), 0};
        HGDIOBJ old = SelectObject(screen, b.font);
        DrawTextW(screen, text.c_str(), -1, &measure, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_CALCRECT);
        SelectObject(screen, old);
        ReleaseDC(nullptr, screen);
        const int textW = (std::max)(int(measure.right), px(b, 240)), textH = int(measure.bottom);
        const int bodyH = (std::max)(textH, markSize);
        const int bw = px(b, 96), bh = px(b, 30), bgap = px(b, 10);
        const int clientW = pad + markSize + gap + textW + pad, clientH = pad + bodyH + pad + bh + pad;
        b.markRect = {pad, pad, pad + markSize, pad + markSize};
        b.textRect = {pad + markSize + gap, pad + (bodyH - textH) / 2, pad + markSize + gap + textW,
                      pad + (bodyH - textH) / 2 + textH};

        static const bool registered = [] {
            WNDCLASSEXW wc{sizeof(wc)};
            wc.lpfnWndProc = detail::proc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)) /* IDC_ARROW, wide also without UNICODE */;
            wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
            wc.lpszClassName = L"DocRecompThemedBox";
            return RegisterClassExW(&wc) != 0;
        }();
        (void)registered;

        const DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
        RECT wr{0, 0, clientW, clientH};
        AdjustWindowRectEx(&wr, style, FALSE, WS_EX_DLGMODALFRAME);
        const int w = wr.right - wr.left, h = wr.bottom - wr.top;
        RECT area{};
        if (owner && IsWindowVisible(owner))
            GetWindowRect(owner, &area);
        else
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
        HWND wnd = CreateWindowExW(WS_EX_DLGMODALFRAME | (owner ? 0 : WS_EX_TOPMOST), L"DocRecompThemedBox",
                                   title.c_str(), style, area.left + (area.right - area.left - w) / 2,
                                   area.top + (area.bottom - area.top - h) / 2, w, h, owner, nullptr,
                                   GetModuleHandleW(nullptr), &b);
        if (!wnd)
        {
            DeleteObject(b.font);
            DeleteObject(b.markFont);
            DeleteObject(b.bg);
            return MessageBoxW(owner, text.c_str(), title.c_str(), type); // the plain one rather than nothing
        }
        darkFrame(wnd);

        std::vector<std::pair<int, const wchar_t *>> labels;
        switch (type & MB_TYPEMASK)
        {
        case MB_OKCANCEL: labels = {{IDOK, L"OK"}, {IDCANCEL, L"Cancel"}}; break;
        case MB_YESNO: labels = {{IDYES, L"Yes"}, {IDNO, L"No"}}; break;
        case MB_YESNOCANCEL: labels = {{IDYES, L"Yes"}, {IDNO, L"No"}, {IDCANCEL, L"Cancel"}}; break;
        default: labels = {{IDOK, L"OK"}}; break;
        }
        int x = clientW - pad - int(labels.size()) * bw - (int(labels.size()) - 1) * bgap;
        for (const auto &[id, label] : labels)
        {
            HWND btn = CreateWindowExW(0, L"BUTTON", g_buttonText ? g_buttonText(label).c_str() : label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, x,
                                       clientH - pad - bh, bw, bh, wnd, HMENU(INT_PTR(id)), GetModuleHandleW(nullptr),
                                       nullptr);
            SendMessageW(btn, WM_SETFONT, WPARAM(b.font), TRUE);
            b.buttons.push_back({id, btn});
            x += bw + bgap;
        }
        const size_t def = (type & MB_DEFMASK) == MB_DEFBUTTON2 && b.buttons.size() > 1 ? 1 : 0;

        if (owner)
            EnableWindow(owner, FALSE);
        ShowWindow(wnd, SW_SHOW);
        SetForegroundWindow(wnd);
        SetFocus(b.buttons[def].second);
        MSG m;
        while (!b.done && GetMessageW(&m, nullptr, 0, 0) > 0)
        {
            if (m.message == WM_KEYDOWN && (m.hwnd == wnd || IsChild(wnd, m.hwnd)))
            {
                if (m.wParam == VK_ESCAPE)
                {
                    SendMessageW(wnd, WM_CLOSE, 0, 0);
                    continue;
                }
                if (m.wParam == VK_RETURN)
                {
                    HWND f = GetFocus();
                    for (const auto &[id, btn] : b.buttons)
                        if (btn == f)
                            SendMessageW(wnd, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), LPARAM(btn));
                    continue;
                }
                if (m.wParam == VK_LEFT || m.wParam == VK_RIGHT || m.wParam == VK_TAB)
                {
                    HWND f = GetFocus();
                    for (size_t i = 0; i < b.buttons.size(); ++i)
                        if (b.buttons[i].second == f)
                        {
                            const bool back = m.wParam == VK_LEFT || (m.wParam == VK_TAB && GetKeyState(VK_SHIFT) < 0);
                            SetFocus(b.buttons[(i + (back ? b.buttons.size() - 1 : 1)) % b.buttons.size()].second);
                            break;
                        }
                    continue;
                }
            }
            if (m.message == WM_QUIT)
                break;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (m.message == WM_QUIT)
            PostQuitMessage(int(m.wParam));
        if (owner)
        {
            EnableWindow(owner, TRUE);
            SetForegroundWindow(owner);
        }
        DestroyWindow(wnd);
        DeleteObject(b.font);
        DeleteObject(b.markFont);
        DeleteObject(b.bg);
        return b.result;
    }
}
