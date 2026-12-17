// SPDX-License-Identifier: GPL-3.0-only
// The launcher's window, drawn with GDI+ on a 1000 by 570 canvas that is scaled to the window. Its pictures are
// drawn here from lines and shapes: nothing of the game is in them. Adapted from the launcher of Command Mission
// Recomp (github.com/desmou/MMXCMRecomp, GPL-3.0-only), by the same maintainer.
#define NOMINMAX
#include "LauncherView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <objidl.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include "channel.h"

namespace launcher_view {
namespace {
using namespace Gdiplus;
constexpr int canvas_w = 1000, canvas_h = 570;
constexpr int left = 322;
constexpr COLORREF background = RGB(9, 17, 36), panel = RGB(13, 25, 48), input = RGB(20, 36, 62);
constexpr COLORREF white = RGB(234, 242, 250), secondary = RGB(163, 183, 204), cyan = RGB(96, 214, 244);
constexpr COLORREF gold = RGB(255, 196, 84), ink = RGB(23, 27, 33), footer = RGB(15, 28, 52);
struct Element {
    HWND window;
    Page page;
    int id, x, y, w, h;
    bool combo;
};
std::vector<Element> elements;
HWND main_window;
Page page = Page::Home;
State state;
bool high_contrast;
int offset_x, offset_y;
double scale = 1, font_scale;
HBRUSH panel_brush, input_brush, footer_brush;
HFONT body_font, action_font, title_font, heading_font, mono_font;
ULONG_PTR graphics_token;

// Optional pictures a packager supplies (resources 204 and 205). Without them the view draws its own.
struct Artwork {
    struct Release { void operator()(IStream* stream) const { stream->Release(); } };
    // GDI+ may read from the stream for the lifetime of the image.
    std::unique_ptr<IStream, Release> stream;
    std::unique_ptr<Image> image;

    void load(int id) {
        HMODULE module = GetModuleHandleW(nullptr);
        HRSRC entry = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
        if (!entry) return;
        const auto* bytes = static_cast<const BYTE*>(LockResource(LoadResource(module, entry)));
        if (!bytes) return;
        stream.reset(SHCreateMemStream(bytes, SizeofResource(module, entry)));
        if (stream) image.reset(Image::FromStream(stream.get()));
        if (!image || image->GetLastStatus() != Ok || !image->GetWidth() || !image->GetHeight())
            clear();
    }
    void clear() {
        image.reset();
        stream.reset();
    }
};
Artwork backdrop, title_logo;

int px(int n) { return static_cast<int>(std::lround(n * scale)); }
RECT place(int x, int y, int w, int h) {
    return {offset_x + px(x), offset_y + px(y), offset_x + px(x + w), offset_y + px(y + h)};
}
COLORREF color(COLORREF normal, int system) { return high_contrast ? GetSysColor(system) : normal; }
Color tint(COLORREF c, BYTE a = 255) { return Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); }

void text(HDC dc, RECT bounds, HFONT font, const wchar_t* value, COLORREF fg,
          UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
    auto old = SelectObject(dc, font);
    SetTextColor(dc, fg);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, value, -1, &bounds, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}
void print(HDC dc, int x, int y, int w, int h, HFONT font, const wchar_t* value, COLORREF fg,
           UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS) {
    text(dc, place(x, y, w, h), font, value, color(fg, COLOR_WINDOWTEXT), flags);
}
void fill(Gdiplus::Graphics& g, const Color& c, float x, float y, float w, float h) {
    SolidBrush b(c);
    g.FillRectangle(&b, x, y, w, h);
}
void line(Gdiplus::Graphics& g, const Color& c, float width, float x, float y, float xx, float yy) {
    Pen pen(c, width);
    g.DrawLine(&pen, x, y, xx, yy);
}
void shape(Gdiplus::Graphics& g, const Color& c, std::initializer_list<PointF> points) {
    SolidBrush b(c);
    g.FillPolygon(&b, points.begin(), static_cast<INT>(points.size()));
}

// The Home page's picture: a lock-on reticle over a ground of dots and lines.
void hero(Gdiplus::Graphics& g) {
    const auto zone = g.Save();
    g.SetClip(RectF(345, 19, 630, 474));
    LinearGradientBrush wash(RectF(345, 19, 630, 475), Color(255, 16, 34, 66), Color(255, 9, 18, 40), 35.0f);
    g.FillRectangle(&wash, 345, 19, 630, 474);
    for (int x = 345; x < 975; x += 28)
        for (int y = 25; y < 493; y += 28)
            fill(g, Color(64, 96, 132, 176), float(x), float(y), 1.2f, 1.2f);
    for (int x = 115; x < 1240; x += 55)
        line(g, Color(70, 46, 82, 128), 1, 670.0f + (x - 670) * .26f, 330, float(x), 495);
    for (int y : {342, 358, 382, 416, 458})
        line(g, Color(70, 46, 82, 128), 1, 345, float(y), 975, float(y));
    // (a few stars, where the same numbers always put them)
    unsigned seed = 8;
    for (int i = 0; i < 46; ++i) {
        seed = seed * 1103515245u + 12345u;
        const float x = 352 + float(seed >> 8 & 0x3ff) * 616 / 1023;
        seed = seed * 1103515245u + 12345u;
        const float y = 26 + float(seed >> 8 & 0x3ff) * 280 / 1023;
        const float size = i % 7 == 0 ? 2.4f : 1.4f;
        SolidBrush star(Color(BYTE(i % 3 == 0 ? 220 : 130), 205, 232, 255));
        g.FillEllipse(&star, x, y, size, size);
    }

    // (a lock-on reticle, as the icon has it: launcher/launcher_icon.py)
    const float cx = 668, cy = 176;
    GraphicsPath glow_path;
    glow_path.AddEllipse(cx - 215, cy - 170, 430.f, 340.f);
    PathGradientBrush glow(&glow_path);
    glow.SetCenterColor(Color(120, 30, 104, 170));
    Color edge(0, 14, 40, 78);
    INT count = 1;
    glow.SetSurroundColors(&edge, &count);
    g.FillPath(&glow, &glow_path);
    SolidBrush shadow(Color(70, 30, 104, 170));
    g.FillEllipse(&shadow, cx - 96, 310.f, 192.f, 20.f);

    // (the lock box's four corners)
    Pen bracket(Color(255, 96, 214, 244), 2.5f);
    for (float sx : {-1.f, 1.f})
        for (float sy : {-1.f, 1.f}) {
            const float x = cx + sx * 132, y = cy + sy * 132;
            g.DrawLine(&bracket, x, y, x - sx * 28, y);
            g.DrawLine(&bracket, x, y, x, y - sy * 28);
        }
    // (the rings: a thin whole one with four thick arcs on it, between the cross hairs, and an inner one)
    Pen thin(Color(150, 190, 238, 252), 1.2f), arc(Color(255, 96, 214, 244), 6.0f), inner(Color(200, 190, 238, 252), 1.6f);
    g.DrawEllipse(&thin, cx - 96, cy - 96, 192.f, 192.f);
    for (int i = 0; i < 4; ++i)
        g.DrawArc(&arc, cx - 96, cy - 96, 192.f, 192.f, 15.f + i * 90.f, 60.f);
    g.DrawEllipse(&inner, cx - 58, cy - 58, 116.f, 116.f);
    // (the cross hairs, from inside the inner ring to beyond the outer one)
    Pen hair(Color(255, 150, 226, 250), 2.0f);
    for (const auto& [dx, dy] : {std::pair{0.f, -1.f}, {0.f, 1.f}, {-1.f, 0.f}, {1.f, 0.f}})
        g.DrawLine(&hair, cx + dx * 40, cy + dy * 40, cx + dx * 120, cy + dy * 120);
    // (at its heart a gold diamond: the target, locked)
    const Color gold_tint(255, 255, 196, 84);
    const PointF diamond[] = {{cx, cy - 22}, {cx + 15, cy}, {cx, cy + 22}, {cx - 15, cy}};
    shape(g, gold_tint, {diamond[0], diamond[1], diamond[2], diamond[3]});
    Pen rim(Color(200, 255, 236, 190), 1.2f);
    g.DrawPolygon(&rim, diamond, 4);
    // (and two chevrons closing in from the sides)
    shape(g, gold_tint, {{cx - 176, cy - 13}, {cx - 156, cy}, {cx - 176, cy + 13}});
    shape(g, gold_tint, {{cx + 176, cy - 13}, {cx + 156, cy}, {cx + 176, cy + 13}});
    g.Restore(zone);
}

void frame(Gdiplus::Graphics& g) {
    Color edge = tint(color(RGB(44, 64, 96), COLOR_WINDOWTEXT)), accent = tint(color(cyan, COLOR_HIGHLIGHT));
    fill(g, tint(color(panel, COLOR_WINDOW)), 345, 19, 630, 474);
    if (page == Page::Home && !high_contrast) {
        if (backdrop.image)
            g.DrawImage(backdrop.image.get(), RectF(345, 19, 630, 630 * 9.f / 16));
        else
            hero(g);
    }
    Pen outline(edge, 1);
    g.DrawRectangle(&outline, 345, 19, 630, 474);
    line(g, accent, 2, 345, 41, 345, 19);
    line(g, accent, 2, 345, 19, 386, 19);
    line(g, edge, 1, 956, 493, 975, 474);
    if (page != Page::Home)
        line(g, edge, 1, 373, 103, 947, 103);
    if (page == Page::Controls)
        for (int row = 0; row <= 5; ++row)
            line(g, edge, 1, 373, 160.f + row * 34, 947, 160.f + row * 34);
    if (page == Page::Home && state.progress >= 0) {
        fill(g, tint(color(RGB(30, 50, 82), COLOR_BTNFACE)), 375, 480, 572, 4);
        fill(g, tint(color(gold, COLOR_HIGHLIGHT)), 375, 480, float(572 * std::min(1.0, state.progress)), 4);
    }
}
const wchar_t* name_of(Page which) {
    switch (which) {
    case Page::Home:
        return L"Home";
    case Page::Options:
        return L"Options";
    case Page::Controls:
        return L"Controls";
    case Page::Build:
        return L"Build";
    default:
        return L"";
    }
}
bool active(int id) {
    return (id == Home && page == Page::Home) || (id == Options && page == Page::Options) ||
           (id == Controls && page == Page::Controls) || (id == Build && page == Page::Build);
}
bool primary_button(int id) { return id == Play || id == ChooseDisc || id == BuildGame || id == InstallUser; }
bool visible(const Element& e) {
    if (e.id == InstallUser || e.id == InstallHere)
        return state.choosing;
    if (state.choosing && (e.id == Play || e.id == BuildGame || e.id == ChooseDisc))
        return false;
    if (e.id == Play)
        return state.has_disc && state.current;
    if (e.id == BuildGame)
        return state.has_disc && !state.current;
    if (e.id == ChooseDisc)
        return !state.has_disc;
    if (e.id == Cancel)
        return state.preparing;
    return e.page == Page::All || e.page == page;
}

LRESULT CALLBACK hover_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_MOUSEMOVE && !GetPropW(h, L"VOCT.Hover")) {
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, h, 0};
        if (TrackMouseEvent(&track))
            SetPropW(h, L"VOCT.Hover", reinterpret_cast<HANDLE>(1));
        InvalidateRect(h, nullptr, FALSE);
    } else if (msg == WM_MOUSELEAVE) {
        RemovePropW(h, L"VOCT.Hover");
        InvalidateRect(h, nullptr, FALSE);
    } else if (msg == WM_NCDESTROY) {
        RemovePropW(h, L"VOCT.Hover");
        RemoveWindowSubclass(h, hover_proc, id);
    }
    return DefSubclassProc(h, msg, wp, lp);
}

void refresh_fonts() {
    if (font_scale == scale)
        return;
    auto make = [](const wchar_t* face, int height, int weight, bool italic = false) {
        return CreateFontW(-px(height), 0, 0, 0, weight, italic, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                           CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
    };
    HFONT old[] = {body_font, action_font, title_font, heading_font, mono_font};
    body_font = make(L"Segoe UI", 15, FW_NORMAL);
    action_font = make(L"Bahnschrift", 19, FW_BOLD);
    title_font = make(L"Segoe UI", 48, FW_BLACK, true);
    heading_font = make(L"Bahnschrift", 31, FW_BOLD);
    mono_font = make(L"Consolas", 14, FW_NORMAL);
    for (auto& e : elements)
        SendMessageW(e.window, WM_SETFONT, reinterpret_cast<WPARAM>(body_font), FALSE);
    for (auto h : old)
        if (h)
            DeleteObject(h);
    font_scale = scale;
}
HWND add(Page which, const wchar_t* cls, const wchar_t* title, int id, DWORD style, int x, int y, int w, int h,
         bool combo = false) {
    HWND child =
        CreateWindowExW(0, cls, title, WS_CHILD | style, 0, 0, 1, 1, main_window,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    if (!child)
        throw std::runtime_error("Windows could not create a launcher control.");
    elements.push_back({child, which, id, x, y, w, h, combo});
    if (body_font)
        SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(body_font), FALSE);
    return child;
}
void copy_text(HWND h, std::wstring& value) {
    const int n = GetWindowTextLengthW(h);
    value.resize(n + 1);
    GetWindowTextW(h, value.data(), n + 1);
    value.resize(n);
}

void combo_text(HWND h, HDC dc, RECT bounds, int index, COLORREF fg) {
    const auto n = SendMessageW(h, CB_GETLBTEXTLEN, index, 0);
    if (index == CB_ERR || n < 0)
        return;
    std::wstring value(static_cast<size_t>(n) + 1, 0);
    SendMessageW(h, CB_GETLBTEXT, index, reinterpret_cast<LPARAM>(value.data()));
    bounds.left += px(10);
    text(dc, bounds, body_font, value.c_str(), fg, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}
LRESULT CALLBACK field_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(h, field_proc, id);
    if (!high_contrast && (msg == WM_PAINT || msg == WM_PRINTCLIENT)) {
        PAINTSTRUCT ps{};
        HDC dc = msg == WM_PAINT ? BeginPaint(h, &ps) : reinterpret_cast<HDC>(wp);
        RECT r{};
        GetClientRect(h, &r);
        FillRect(dc, &r, input_brush);
        const bool enabled = IsWindowEnabled(h), focus = GetFocus() == h;
        {
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            Pen edge(tint(focus ? cyan : RGB(52, 76, 108)), float(focus ? std::max(2, px(2)) : 1));
            g.DrawRectangle(&edge, 0, 0, int(r.right - 1), int(r.bottom - 1));
            const float x = float(r.right - px(17)), y = float(r.bottom) / 2;
            Pen arrow(tint(enabled ? cyan : secondary), float(std::max(1, px(1))));
            g.DrawLine(&arrow, x - px(4), y - px(2), x, y + px(2));
            g.DrawLine(&arrow, x, y + px(2), x + px(4), y - px(2));
        }
        r.right -= px(31);
        combo_text(h, dc, r, int(SendMessageW(h, CB_GETCURSEL, 0, 0)), enabled ? white : secondary);
        if (msg == WM_PAINT)
            EndPaint(h, &ps);
        return 0;
    }
    auto result = DefSubclassProc(h, msg, wp, lp);
    if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS || msg == CB_SETCURSEL || msg == WM_ENABLE)
        InvalidateRect(h, nullptr, FALSE);
    return result;
}

// What each Saturn button is on a keyboard and on a gamepad, as the port has them until the player changes them.
constexpr std::array<std::array<const wchar_t*, 3>, 5> controls_table{{
    {L"Directions", L"Arrow keys", L"D-pad"},
    {L"Start", L"Enter", L"Start"},
    {L"A, B, C", L"Z, X, C", L"West, south and east buttons"},
    {L"X, Y, Z", L"A, S, D", L"Left shoulder, north, right shoulder"},
    {L"L, R", L"Q, E", L"Triggers"},
}};

void draw_surface(HDC dc) {
    const bool show_logo = title_logo.image && !high_contrast;
    {
        Gdiplus::Graphics g(dc);
        g.Clear(tint(color(background, COLOR_WINDOW)));
        g.TranslateTransform(float(offset_x), float(offset_y));
        g.ScaleTransform(float(scale), float(scale));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        if (!high_contrast) {
            LinearGradientBrush side(RectF(0, 0, left, 512), Color(255, 20, 40, 74), Color(255, 12, 22, 44),
                                     72.0f);
            g.FillRectangle(&side, 0, 0, left, 512);
            shape(g, Color(255, 21, 42, 78), {{0, 0}, {202, 0}, {0, 199}});
            for (int n = 0; n < 4; ++n)
                line(g, Color(110, 53, 86, 128), 1, 7 + n * 18.f, 0, 0, 7 + n * 18.f);
        }
        line(g, tint(color(RGB(43, 62, 94), COLOR_WINDOWTEXT)), 1, left, 0, left, 512);
        if (show_logo) {
            const float w = float(title_logo.image->GetWidth()), h = float(title_logo.image->GetHeight());
            const float fit = std::min(272.f / w, 145.f / h);
            g.DrawImage(title_logo.image.get(), RectF((left - w * fit) / 2, 91 - h * fit / 2, w * fit, h * fit));
        } else {
            fill(g, tint(color(cyan, COLOR_HIGHLIGHT)), 29, 31, 30, 3);
            fill(g, tint(color(gold, COLOR_WINDOWTEXT)), 63, 31, 15, 3);
        }
        frame(g);
        fill(g, tint(color(footer, COLOR_WINDOW)), 0, 512, canvas_w, 58);
        line(g, tint(color(RGB(50, 72, 104), COLOR_WINDOWTEXT)), 1, 0, 512, canvas_w, 512);
        fill(g, tint(color(state.has_disc && state.current ? cyan : gold, COLOR_HIGHLIGHT)), 28, 535, 7, 7);
    }
    if (show_logo)
        text(dc, place(28, 169, 265, 19), mono_font, L"WINDOWS x64   /   v" VOCT_VERSION_W, secondary,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    else {
        print(dc, 29, 40, 260, 22, action_font, L"SATURN RECOMPILATION", cyan);
        print(dc, 25, 64, 291, 53, title_font, L"VIRTUAL ON", gold);
        print(dc, 27, 116, 291, 36, heading_font, L"CYBER TROOPERS", white);
        print(dc, 30, 169, 264, 19, mono_font, L"RECOMP   /   v" VOCT_VERSION_W, secondary);
    }
    if (page == Page::Home) {
        print(dc, 375, 381, 400, 25, mono_font, VOCT_DISC_PRODUCT_W L"   /   SEGA SATURN", cyan);
        print(dc, 374, 407, 577, 38, heading_font, state.heading.c_str(), white);
        print(dc, 375, 448, 574, 23, body_font, state.detail.c_str(), secondary, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
    } else {
        print(dc, 374, 49, 554, 45, heading_font, name_of(page), white);
        if (page == Page::Controls) {
            print(dc, 376, 128, 150, 30, mono_font, L"SATURN", cyan);
            print(dc, 536, 128, 150, 30, mono_font, L"KEYBOARD", cyan);
            print(dc, 696, 128, 250, 30, mono_font, L"GAMEPAD", cyan);
            for (size_t row = 0; row < controls_table.size(); ++row) {
                const int y = 162 + int(row) * 34;
                print(dc, 376, y, 150, 30, body_font, controls_table[row][0], secondary);
                print(dc, 536, y, 150, 30, body_font, controls_table[row][1], white);
                print(dc, 696, y, 250, 30, body_font, controls_table[row][2], white);
            }
        }
    }
}

int encoder(const wchar_t* format, CLSID& id) {
    UINT count = 0, size = 0;
    GetImageEncodersSize(&count, &size);
    if (!size) return -1;
    std::vector<BYTE> buffer(size);
    auto* list = reinterpret_cast<ImageCodecInfo*>(buffer.data());
    if (GetImageEncoders(count, size, list) != Ok) return -1;
    for (UINT i = 0; i < count; ++i)
        if (!wcscmp(list[i].MimeType, format)) {
            id = list[i].Clsid;
            return int(i);
        }
    return -1;
}
} // namespace

void enable_dpi() {
    auto set = reinterpret_cast<BOOL(WINAPI*)(HANDLE)>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"));
    if (!set || !set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
        SetProcessDPIAware();
}
int window_dpi(HWND window) {
    auto get =
        reinterpret_cast<UINT(WINAPI*)(HWND)>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    if (window && get)
        return get(window);
    HDC dc = GetDC(window);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc)
        ReleaseDC(window, dc);
    return dpi;
}
RECT initial_bounds(DWORD style) {
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const RECT work = monitor.rcWork;
    const UINT dpi = window_dpi(nullptr);
    const double factor = std::min(
        {dpi / 96.0, (work.right - work.left - 24.0) / canvas_w, (work.bottom - work.top - 72.0) / canvas_h});
    RECT r{0, 0, int(canvas_w * factor), int(canvas_h * factor)};
    auto adjust = reinterpret_cast<BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT)>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi"));
    if (!adjust || !adjust(&r, style, FALSE, 0, dpi))
        AdjustWindowRectEx(&r, style, FALSE, 0);
    OffsetRect(&r, work.left + (work.right - work.left - (r.right - r.left)) / 2 - r.left,
               work.top + (work.bottom - work.top - (r.bottom - r.top)) / 2 - r.top);
    return r;
}
void initialize(HWND window) {
    main_window = window;
    GdiplusStartupInput setup;
    if (GdiplusStartup(&graphics_token, &setup, nullptr) != Ok)
        throw std::runtime_error("Windows graphics initialization failed.");
    backdrop.load(204);
    title_logo.load(205);
    theme_changed();
}
void theme_changed() {
    HIGHCONTRASTW flags{sizeof(flags)};
    high_contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(flags), &flags, 0) &&
                    (flags.dwFlags & HCF_HIGHCONTRASTON);
    BOOL dark = !high_contrast;
    DwmSetWindowAttribute(main_window, 20, &dark, sizeof(dark));
    if (panel_brush)
        DeleteObject(panel_brush);
    if (input_brush)
        DeleteObject(input_brush);
    if (footer_brush)
        DeleteObject(footer_brush);
    panel_brush = CreateSolidBrush(color(panel, COLOR_WINDOW));
    input_brush = CreateSolidBrush(color(input, COLOR_WINDOW));
    footer_brush = CreateSolidBrush(color(footer, COLOR_WINDOW));
    for (const auto& e : elements)
        if (e.combo)
            SetWindowTheme(e.window, high_contrast ? nullptr : L"DarkMode_CFD", nullptr);
    RedrawWindow(main_window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}
void destroy() {
    title_logo.clear();
    backdrop.clear();
    for (auto h : {body_font, action_font, title_font, heading_font, mono_font})
        if (h)
            DeleteObject(h);
    for (auto h : {panel_brush, input_brush, footer_brush})
        if (h)
            DeleteObject(h);
    if (graphics_token)
        GdiplusShutdown(graphics_token);
}
HWND button(Page which, const wchar_t* title, int id, int x, int y, int w, int h) {
    auto child = add(which, L"BUTTON", title, id, BS_OWNERDRAW | WS_TABSTOP, x, y, w, h);
    SetWindowSubclass(child, hover_proc, 1, 0);
    return child;
}
HWND label(Page which, const wchar_t* title, int x, int y, int w, int h, bool path) {
    return add(which, L"STATIC", title, 0, (path ? SS_LEFTNOWORDWRAP | SS_PATHELLIPSIS : SS_LEFT) | SS_NOPREFIX, x, y, w, h);
}
HWND field(Page which, const wchar_t* title, int id, int y) {
    label(which, title, 376, y + 5, 222, 24);
    auto box = add(which, L"COMBOBOX", L"", id,
                   CBS_DROPDOWNLIST | CBS_HASSTRINGS | CBS_OWNERDRAWFIXED | WS_TABSTOP | WS_VSCROLL, 615, y, 323,
                   250, true);
    SetWindowTheme(box, high_contrast ? nullptr : L"DarkMode_CFD", nullptr);
    SetWindowSubclass(box, field_proc, 2, 0);
    return box;
}
HWND checkbox(Page which, const wchar_t* title, int id, int x, int y, int w) {
    auto child = add(which, L"BUTTON", title, id, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, w, 28);
    SetWindowTheme(child, L"", L""); // Keep the native checkbox and its keyboard/accessibility behavior.
    return child;
}
void layout() {
    if (!main_window)
        return;
    RECT r{};
    GetClientRect(main_window, &r);
    if (!r.right || !r.bottom)
        return;
    scale = std::min(double(r.right) / canvas_w, double(r.bottom) / canvas_h);
    offset_x = (r.right - px(canvas_w)) / 2;
    offset_y = (r.bottom - px(canvas_h)) / 2;
    refresh_fonts();
    for (const auto& e : elements) {
        const RECT p = place(e.x, e.y, e.w, e.h);
        SetWindowPos(e.window, nullptr, p.left, p.top, p.right - p.left, p.bottom - p.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        if (e.combo) {
            SendMessageW(e.window, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), px(25));
            SendMessageW(e.window, CB_SETITEMHEIGHT, 0, px(25));
        }
        ShowWindow(e.window, visible(e) ? SW_SHOWNA : SW_HIDE);
    }
    RedrawWindow(main_window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}
void change_page(Page which) {
    page = which;
    layout();
}
Page current_page() { return page; }
void set_state(const State& next) {
    // (a setup's progress comes several times a second: only what changed is drawn again)
    const bool same_controls = next.has_disc == state.has_disc && next.current == state.current &&
                               next.preparing == state.preparing && next.choosing == state.choosing;
    const bool same_words = next.heading == state.heading && next.detail == state.detail && next.progress == state.progress;
    state = next;
    if (!same_controls)
        layout();
    else if (!same_words && main_window)
        InvalidateRect(main_window, nullptr, FALSE);
}
void paint(HDC supplied) {
    PAINTSTRUCT ps{};
    HDC dc = supplied ? supplied : BeginPaint(main_window, &ps);
    RECT r{};
    GetClientRect(main_window, &r);
    if (r.right && r.bottom) {
        HDC image = CreateCompatibleDC(dc);
        HBITMAP pixels = CreateCompatibleBitmap(dc, r.right, r.bottom);
        if (image && pixels) {
            auto old = SelectObject(image, pixels);
            draw_surface(image);
            BitBlt(dc, 0, 0, r.right, r.bottom, image, 0, 0, SRCCOPY);
            SelectObject(image, old);
        } else
            draw_surface(dc);
        if (pixels)
            DeleteObject(pixels);
        if (image)
            DeleteDC(image);
    }
    if (!supplied)
        EndPaint(main_window, &ps);
}

bool draw_item(const DRAWITEMSTRUCT& d) {
    if (d.CtlType != ODT_BUTTON && d.CtlType != ODT_COMBOBOX)
        return false;
    RECT r = d.rcItem;
    const bool disabled = (d.itemState & ODS_DISABLED) || !IsWindowEnabled(d.hwndItem);
    if (d.CtlType == ODT_COMBOBOX) {
        bool selected = (d.itemState & ODS_SELECTED) != 0 && !(d.itemState & ODS_COMBOBOXEDIT);
        FillRect(d.hDC, &r, selected ? GetSysColorBrush(COLOR_HIGHLIGHT) : input_brush);
        combo_text(d.hwndItem, d.hDC, r, static_cast<int>(d.itemID),
                   disabled   ? color(secondary, COLOR_GRAYTEXT)
                   : selected ? GetSysColor(COLOR_HIGHLIGHTTEXT)
                              : color(white, COLOR_WINDOWTEXT));
        if (d.itemState & ODS_FOCUS)
            DrawFocusRect(d.hDC, &d.rcItem);
        return true;
    }
    const int id = d.CtlID;
    const bool primary = primary_button(id);
    const bool nav = id >= Home && id <= Build, current = active(id);
    const bool hover = GetPropW(d.hwndItem, L"VOCT.Hover") != nullptr,
               pressed = (d.itemState & ODS_SELECTED) != 0;
    const bool sidebar = nav || primary || id == Cancel;
    const auto bg = color(sidebar ? RGB(15, 30, 56) : panel, COLOR_WINDOW);
    const auto fg = disabled  ? color(RGB(135, 152, 176), COLOR_GRAYTEXT)
                    : primary ? color(ink, COLOR_HIGHLIGHTTEXT)
                    : current ? color(cyan, COLOR_HIGHLIGHTTEXT)
                              : color(white, COLOR_WINDOWTEXT);
    const auto accent = disabled  ? color(RGB(41, 56, 82), COLOR_BTNFACE)
                        : primary ? color(pressed ? RGB(238, 168, 60)
                                          : hover ? RGB(255, 214, 124)
                                                  : gold,
                                          COLOR_HIGHLIGHT)
                                  : color(current   ? RGB(24, 60, 96)
                                          : pressed ? RGB(33, 60, 94)
                                          : hover   ? RGB(30, 52, 84)
                                                    : RGB(20, 36, 62),
                                          current ? COLOR_HIGHLIGHT : COLOR_BTNFACE);
    {
        Gdiplus::Graphics g(d.hDC);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.Clear(tint(bg));
        const float w = float(r.right - r.left), h = float(r.bottom - r.top), tip = float(px(11));
        if (primary) {
            shape(g, tint(accent), {{0, 0}, {w, 0}, {w, h - tip}, {w - tip, h}, {0, h}});
            Pen arrow(tint(fg), float(std::max(1, px(2))));
            const float sx = w - px(30), sy = h / 2;
            g.DrawLine(&arrow, sx - px(5), sy - px(5), sx, sy);
            g.DrawLine(&arrow, sx, sy, sx - px(5), sy + px(5));
        } else if (nav) {
            if (current || hover || pressed)
                fill(g, tint(accent), 0, 0, w, h);
            if (current)
                fill(g, tint(color(cyan, COLOR_HIGHLIGHTTEXT)), 0, px(7), px(3), h - px(14));
            else
                line(g, tint(color(RGB(61, 80, 108), COLOR_GRAYTEXT)), 1, 1, h - 1, w - 1, h - 1);
        } else {
            fill(g, tint(accent), 0, 0, w, h);
            Pen edge(tint(color(RGB(60, 82, 110), COLOR_WINDOWTEXT)), 1);
            g.DrawRectangle(&edge, 0.f, 0.f, w - 1, h - 1);
        }
    }
    std::wstring caption;
    copy_text(d.hwndItem, caption);
    if (nav || primary)
        r.left += px(15);
    text(d.hDC, r, primary ? action_font : body_font, caption.c_str(), fg,
         DT_VCENTER | DT_SINGLELINE | (nav || primary ? DT_LEFT : DT_CENTER));
    if (d.itemState & ODS_FOCUS) {
        RECT focus = d.rcItem;
        InflateRect(&focus, -px(4), -px(4));
        DrawFocusRect(d.hDC, &focus);
    }
    return true;
}
LRESULT colors(HDC dc, HWND h) {
    const bool in_footer = GetDlgCtrlID(h) == Status;
    const bool list = GetWindowLongPtrW(h, GWL_STYLE) & WS_POPUP;
    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, color(in_footer ? footer : list ? input : panel, COLOR_WINDOW));
    SetTextColor(
        dc, color(IsWindowEnabled(h) ? white : secondary, IsWindowEnabled(h) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
    return reinterpret_cast<LRESULT>(in_footer ? footer_brush : list ? input_brush : panel_brush);
}

bool save_picture(const std::wstring& file) {
    RECT r{};
    GetClientRect(main_window, &r);
    if (!r.right || !r.bottom)
        return false;
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = r.right;
    info.bmiHeader.biHeight = -r.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP pixels = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen);
    bool saved = false;
    if (dc && pixels) {
        auto old = SelectObject(dc, pixels);
        SendMessageW(main_window, WM_PRINT, reinterpret_cast<WPARAM>(dc), PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND);
        GdiFlush();
        SelectObject(dc, old);
        // (GDI leaves the fourth byte of each dot as it likes: the picture has no see-through parts)
        Bitmap picture(r.right, r.bottom, r.right * 4, PixelFormat32bppRGB, static_cast<BYTE*>(bits));
        CLSID png;
        saved = encoder(L"image/png", png) >= 0 && picture.Save(file.c_str(), &png, nullptr) == Ok;
    }
    if (pixels)
        DeleteObject(pixels);
    if (dc)
        DeleteDC(dc);
    return saved;
}
} // namespace launcher_view
