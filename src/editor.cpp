#include "plugin.h"
#include <windowsx.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <complex>

namespace lilt {
using namespace Gdiplus;
namespace {
constexpr int width = 800, height = 470;
constexpr float mid = 250, unit = 9, spacing = 87;

struct Theme {
    ARGB background, inset, border, divider, zero, minor, groove, mark, shadow;
    ARGB ink, muted, accent, preampAccent, selected, knob, preampKnob, alert;
    bool operator==(const Theme&) const = default;
};
constexpr Theme dark{
    .background = 0xff1e1e1e, .inset = 0xff0e1217, .border = 0xff303840, .divider = 0xff46515a,
    .zero = 0xff596571, .minor = 0xff232a31, .groove = 0xff424e57, .mark = 0xff38434b, .shadow = 0x66000000,
    .ink = 0xffeff5f5, .muted = 0xffa4b0ba, .accent = 0xff6ce4c5, .preampAccent = 0xffffc680, .selected = 0xff24453f,
    .knob = 0xffeff5f5, .preampKnob = 0xffffc680, .alert = 0xffff967e};
constexpr Theme light{
    .background = 0xfff0f0f0, .inset = 0xffdcdfe2, .border = 0xffc8cdd2, .divider = 0xffb4bbc1,
    .zero = 0xff8b959d, .minor = 0xffe0e3e6, .groove = 0xffaeb6bd, .mark = 0xff5f6a73, .shadow = 0x44000000,
    .ink = 0xff1b2228, .muted = 0xff5a656e, .accent = 0xff07775c, .preampAccent = 0xffb4690e, .selected = 0xffc5ece0,
    .knob = 0xffffffff, .preampKnob = 0xffffc680, .alert = 0xffc4391c};

constexpr ARGB opaque(COLORREF c) { return 0xff000000 | (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff); }

// Follows the Windows app theme as Qt hosts such as Equalizer APO's editor do. Windows reports the dark
// background as black, which those hosts show as 0x1e1e1e. Light and high-contrast themes use system colors.
Theme systemTheme() {
    DWORD lightApps = 1, size = sizeof(lightApps);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &lightApps, &size);
    HIGHCONTRASTW contrast{sizeof(contrast)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0);
    if (!lightApps && !(contrast.dwFlags & HCF_HIGHCONTRASTON)) return dark;
    const COLORREF face = GetSysColor(COLOR_BTNFACE);
    const int luma = 2 * GetRValue(face) + 5 * GetGValue(face) + GetBValue(face);
    Theme theme = luma < 1020 ? dark : light;
    theme.background = opaque(face);
    theme.ink = opaque(GetSysColor(COLOR_BTNTEXT));
    return theme;
}

constexpr float center(int i) { return i == preamp ? 737.f : 98 + spacing * i; }
float position(double db) { return mid - unit * static_cast<float>(db); }
constexpr Levels presets[]{warm, smooth, {}};
constexpr const wchar_t* titles[]{L"Warm", L"Smooth", L"Flat"};

double response(const Curve& curve, double rate, double freq) {
    auto z = std::polar(1., -2 * std::numbers::pi * freq / rate);
    double power = curve.gain * curve.gain;
    for (const auto& f : curve.filters)
        power *= std::norm(f.b0 + z * (f.b1 + z * f.b2)) / std::norm(1. + z * (f.a1 + z * f.a2));
    return 10 * std::log10(power);
}

struct Canvas {
    Graphics g;
    FontFamily regular{L"Segoe UI"}, bold{L"Segoe UI Semibold"};
    Canvas(HDC dc, float scale, ARGB background) : g(dc) {
        g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.Clear(Color(background));
    }
    void text(const wchar_t* t, float x, float y, float size, ARGB color, bool strong = false) {
        Font font(strong ? &bold : &regular, size, FontStyleRegular, UnitPixel);
        SolidBrush brush(color);
        StringFormat format;
        format.SetAlignment(StringAlignmentCenter);
        format.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(t, -1, &font, PointF(x, y), &format, &brush);
    }
    void line(float x, float y, float x2, float y2, ARGB color, float weight = 1) {
        Pen pen(color, weight);
        g.DrawLine(&pen, x, y, x2, y2);
    }
    void box(float x, float y, float w, float h, float radius, ARGB color) {
        SolidBrush brush(color);
        GraphicsPath path;
        float d = radius * 2;
        path.AddArc(x, y, d, d, 180.f, 90.f);
        path.AddArc(x + w - d, y, d, d, 270.f, 90.f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.f, 90.f);
        path.AddArc(x, y + h - d, d, d, 90.f, 90.f);
        path.CloseFigure();
        g.FillPath(&brush, &path);
    }
};

void draw(Canvas& c, const Theme& t, Levels db, double rate, int hot, int focus) {
    const double trim = db[preamp];
    db[preamp] = 0;
    const Curve curve(db, rate);
    constexpr float bars[]{10, 23, 34, 18, 9};
    for (int i = 0; i < 5; ++i) c.box(27 + 7.f*i, 36 - bars[i]/2, 4, bars[i], 2, t.accent);
    c.text(L"Lilt", 92, 34, 28, t.ink, true);
    c.line(133, 25, 133, 47, t.divider);
    c.text(L"Graphic EQ", 198, 36, 16, t.muted);
    c.box(480, 15, 296, 42, 10, t.inset);
    for (int i = 0; i < 3; ++i) {
        float x = 532 + 96.f*i;
        bool active = std::equal(db.begin(), db.begin() + preamp, presets[i].begin());
        if (active || hot == 8+i) c.box(x-47, 19, 94, 34, 7, active ? t.selected : t.border);
        c.text(titles[i], x, 35, 15, active ? t.accent : t.ink, true);
        if (focus == i+8) c.line(x-24, 50, x+24, 50, t.accent, 2);
    }
    c.line(0, 72, width, 72, t.border);
    c.line(675, 93, 675, 393, t.border);
    c.text(L"dB", 32, 104, 13, t.muted, true);
    for (int j = -4; j <= 4; ++j) {
        float y = position(3*j);
        if (j % 2 == 0) {
            wchar_t label[8]{};
            swprintf_s(label, j ? L"%+d" : L"%d", 3*j);
            c.text(label, 32, y, 13, j ? t.muted : t.ink, true);
        }
        auto color = j == 0 ? t.zero : j % 2 == 0 ? t.border : t.minor;
        c.line(57, y, 660, y, color);
        c.line(694, y, 779, y, color);
    }

    // Plot the response from the same filter coefficients as the audio path, without the preamp.
    PointF plot[204]{};
    double peak = response(curve, rate, 0);
    for (int n = 0; n <= 201; ++n) {
        float x = 57.f + n * 3.f;
        const double hzAtX = hz[0] * std::pow(250., (x-center(0))/(6*spacing));
        double gain = response(curve, rate, std::min(hzAtX, rate/2));
        peak = std::max(gain, peak);
        plot[n] = PointF(x, position(gain));
    }
    peak = std::max(peak, response(curve, rate, rate/2)) + trim;
    plot[202] = PointF(660, mid);
    plot[203] = PointF(57, mid);
    SolidBrush fill((t.accent & 0xffffff) | 0x19000000);
    c.g.FillPolygon(&fill, plot, 204);
    Pen stroke(t.accent, 2);
    c.g.DrawLines(&stroke, plot, 202);

    constexpr const wchar_t* names[]{L"40 Hz", L"100 Hz", L"250 Hz", L"630 Hz", L"1.6 kHz", L"4 kHz", L"10 kHz", L"Preamp"};
    db[preamp] = trim;
    for (int i = 0; i < 8; ++i) {
        float x = center(i), y = position(db[i]);
        ARGB accent = i == preamp ? t.preampAccent : t.accent;
        c.text(names[i], x, 104, 16, i == preamp ? t.preampAccent : t.ink, true);
        c.box(x-5, 137, 10, 226, 5, t.inset);
        c.box(x-2, 140, 4, 220, 2, t.groove);
        c.box(x-2, std::min(mid,y)-2, 4, std::abs(y-mid)+4, 2, accent);
        c.box(x-19, y-9, 38, 22, 7, t.shadow);
        if (focus == i || hot == i) c.box(x-21, y-13, 42, 26, 8, accent);
        c.box(x-18, y-10, 36, 20, 6, i == preamp ? t.preampKnob : t.knob);
        c.line(x-10, y, x+10, y, t.mark, 2);
        wchar_t value[12]{};
        swprintf_s(value, db[i] == 0 ? L"%.2f" : L"%+.2f", db[i]);
        c.text(value, x, 389, 16, db[i] == 0 ? t.muted : accent, true);
    }
    c.line(0, 416, width, 416, t.border);
    c.text(L"Scroll to adjust    /    Double-click to reset", 155, 442, 14, t.muted);
    wchar_t status[64]{};
    if (std::abs(peak) < 0.005) peak = 0;
    swprintf_s(status, peak > 0 ? L"Clipping risk    %+.2f dB" : L"Peak gain    %+.2f dB", peak);
    c.text(status, 691, 442, 15, peak > 0 ? t.alert : t.accent, true);
}
} // namespace

struct Editor {
    Plugin& plugin;
    HWND window{};
    ULONG_PTR token{};
    float scale{};
    Levels painted{};
    Theme theme = dark;
    float lastRate{};
    int hot = -1, drag = -1, focus = -1;
    float offset{};
    int wheel{};

    int hit(float x, float y) {
        if (y >= 17 && y < 55 && x >= 484 && x < 772) return 8 + int((x-484)/96);
        if (y >= 90 && y <= 405)
            for (int i = 0; i < 8; ++i)
                if (std::abs(x - center(i)) <= 36) return i;
        return -1;
    }
    void refresh() { InvalidateRect(window, nullptr, FALSE); }
    void preset(int index) {
        for (int i = 0; i < preamp; ++i) plugin.edit(i, presets[index-8][i]);
        refresh();
    }
    void paint(HDC dc) {
        const auto r = plugin.rect;
        HDC buffer = CreateCompatibleDC(dc);
        HBITMAP image = CreateCompatibleBitmap(dc, r.right, r.bottom);
        auto old = SelectObject(buffer, image);
        painted = plugin.levels();
        lastRate = plugin.rate.load();
        theme = systemTheme();
        {
            Canvas canvas(buffer, scale, theme.background);
            draw(canvas, theme, painted, lastRate, drag >= 0 ? drag : hot, GetFocus() == window ? focus : -1);
        }
        BitBlt(dc, 0, 0, r.right, r.bottom, buffer, 0, 0, SRCCOPY);
        SelectObject(buffer, old);
        DeleteObject(image);
        DeleteDC(buffer);
    }
    LRESULT handle(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
        POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        if (msg == WM_MOUSEWHEEL) ScreenToClient(hwnd, &p);
        float y = p.y / scale;
        int target = hit(p.x / scale, y);
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PRINTCLIENT: paint(reinterpret_cast<HDC>(w)); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            paint(dc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (hot != target) {
                hot = target;
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&track);
                refresh();
            }
            if (drag >= 0) {
                plugin.edit(drag, (mid - y + offset)/unit);
                refresh();
            }
            if (target >= 0 || drag >= 0) SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return 0;
        case WM_MOUSELEAVE: hot = -1; refresh(); return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (target < 0) return 0;
            SetFocus(hwnd);
            focus = target;
            if (target >= 8) preset(target);
            else if (msg == WM_LBUTTONDBLCLK) plugin.edit(target, 0);
            else {
                drag = target;
                SetCapture(hwnd);
                offset = y - position(plugin.levels()[drag]);
                if (std::abs(offset) > 11) {
                    offset = 0;
                    if (y >= 130 && y <= 370) plugin.edit(drag, (mid-y)/unit);
                    else { drag = -1; ReleaseCapture(); }
                }
            }
            refresh();
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == hwnd) ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED: drag = -1; refresh(); return 0;
        case WM_MOUSEWHEEL:
            if (target < 0 || target >= 8) break;
            wheel += GET_WHEEL_DELTA_WPARAM(w);
            plugin.edit(target, plugin.levels()[target] + .25 * (wheel / WHEEL_DELTA));
            wheel %= WHEEL_DELTA;
            refresh();
            return 0;
        case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
        case WM_SETFOCUS: if (focus < 0) focus = 0; refresh(); return 0;
        case WM_KILLFOCUS: refresh(); return 0;
        case WM_KEYDOWN:
            if (w == VK_LEFT || w == VK_RIGHT) focus = (focus + (w == VK_LEFT ? 10 : 1)) % 11;
            else if (focus >= 8 && (w == VK_RETURN || w == VK_SPACE)) preset(focus);
            else if (focus >= 0 && focus < 8) {
                double d = GetKeyState(VK_SHIFT) < 0 ? 1 : .25;
                if (w == VK_HOME) plugin.edit(focus, 0);
                if (w == VK_UP || w == VK_DOWN)
                    plugin.edit(focus, plugin.levels()[focus] + (w == VK_UP ? d : -d));
            }
            refresh();
            return 0;
        case WM_NCDESTROY:
            RemoveWindowSubclass(hwnd, callback, 1);
            window = nullptr;
            break;
        }
        return DefSubclassProc(hwnd, msg, w, l);
    }
    static LRESULT CALLBACK callback(HWND hwnd, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR data) {
        return reinterpret_cast<Editor*>(data)->handle(hwnd, msg, w, l);
    }
};

bool Plugin::openEditor(HWND parent) {
    closeEditor();
    if (!IsWindow(parent)) return false;
    auto* ui = new (std::nothrow) Editor{*this};
    if (!ui) return false;
    GdiplusStartupInput input;
    if (GdiplusStartup(&ui->token, &input, nullptr) != Ok) { delete ui; return false; }
    editor = ui;
    ui->scale = GetDpiForWindow(parent) / 96.f;
    rect.right = static_cast<short>(std::lround(width * ui->scale));
    rect.bottom = static_cast<short>(std::lround(height * ui->scale));
    ui->window = CreateWindowExW(0, L"STATIC", L"Lilt EQ", WS_CHILD | WS_TABSTOP | SS_NOTIFY,
        0, 0, rect.right, rect.bottom, parent, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!ui->window || !SetWindowSubclass(ui->window, Editor::callback, 1, reinterpret_cast<DWORD_PTR>(ui))) {
        closeEditor();
        return false;
    }
    ShowWindow(ui->window, SW_SHOWNA);
    return true;
}

void Plugin::closeEditor() {
    if (!editor) return;
    if (editor->window) DestroyWindow(editor->window);
    GdiplusShutdown(editor->token);
    delete editor;
    editor = nullptr;
}

void Plugin::idle() {
    if (!editor || !editor->window) return;
    if (editor->painted != levels() || editor->lastRate != rate.load() || editor->theme != systemTheme())
        editor->refresh();
}
} // namespace lilt
