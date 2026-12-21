#pragma once
#include <gdiplus.h>

namespace ui {
using namespace Gdiplus;

struct Palette {
    COLORREF base, panel, text, secondary, edge, accent, down, muted, inInk, inGlass, outInk, outGlass;
};
const Palette light = {RGB(243, 245, 249), RGB(255, 255, 255), RGB(26, 35, 51),  RGB(80, 95, 115),
                       RGB(211, 219, 229), RGB(0, 104, 224),   RGB(0, 75, 178),  RGB(226, 231, 239),
                       RGB(0, 111, 91),    RGB(222, 245, 237), RGB(92, 62, 178), RGB(237, 232, 253)};
const Palette dark = {RGB(23, 26, 34),   RGB(37, 42, 53),   RGB(244, 247, 252), RGB(178, 190, 209),
                      RGB(60, 68, 84),   RGB(16, 108, 226), RGB(0, 78, 180),    RGB(45, 50, 62),
                      RGB(91, 242, 196), RGB(15, 49, 46),   RGB(195, 172, 255), RGB(43, 35, 69)};
Palette colors;
bool night;
HBRUSH baseBrush, panelBrush;
HFONT bold, small, title;
int incoming, outgoing;

Color ink(COLORREF c) { return Color(GetRValue(c), GetGValue(c), GetBValue(c)); }
HFONT font(int size, int weight) {
    return CreateFont(-size, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                      L"Segoe UI");
}
void palette(bool useDark) {
    night = useDark;
    colors = night ? dark : light;
    if (baseBrush)
        DeleteObject(baseBrush);
    if (panelBrush)
        DeleteObject(panelBrush);
    baseBrush = CreateSolidBrush(colors.base);
    panelBrush = CreateSolidBrush(colors.panel);
}
HICON productIcon(int width, int height) {
    return (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_PRODUCT), IMAGE_ICON, width, height,
                             LR_SHARED);
}
void setIcons(HWND w) {
    SendMessage(w, WM_SETICON, ICON_SMALL,
                (LPARAM)productIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON)));
    SendMessage(w, WM_SETICON, ICON_BIG,
                (LPARAM)productIcon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON)));
}
void init(HWND w, const std::wstring &file) {
    setIcons(w);
    palette(GetPrivateProfileInt(L"Display", L"Dark", 0, file.c_str()) != 0);
    RECT r = {0, 0, 4, 8};
    MapDialogRect(w, &r);
    bold = font(r.bottom, FW_SEMIBOLD);
    small = font(r.bottom * 4 / 5, FW_SEMIBOLD);
    title = font(r.bottom * 3 / 2, FW_BOLD);
    SendDlgItemMessage(w, METERS, WM_SETFONT, (WPARAM)small, FALSE);
    SendDlgItemMessage(w, DIRECTIONTEXT, WM_SETFONT, (WPARAM)small, FALSE);
    SendDlgItemMessage(w, INFO, WM_SETFONT, (WPARAM)bold, FALSE);
}
void destroy() {
    DeleteObject(baseBrush);
    DeleteObject(panelBrush);
    DeleteObject(bold);
    DeleteObject(small);
    DeleteObject(title);
}
INT_PTR background(UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CTLCOLORDLG)
        return (INT_PTR)baseBrush;
    if (msg != WM_CTLCOLORSTATIC && msg != WM_CTLCOLOREDIT && msg != WM_CTLCOLORLISTBOX)
        return FALSE;
    HDC dc = (HDC)wp;
    int id = GetDlgCtrlID((HWND)lp);
    bool panel = msg != WM_CTLCOLORSTATIC;
    SetBkColor(dc, panel ? colors.panel : colors.base);
    SetTextColor(dc, id == METERS || id == DIRECTIONTEXT || id == STATUS ? colors.secondary : colors.text);
    return (INT_PTR)(panel ? panelBrush : baseBrush);
}
void roundBox(Graphics &g, REAL x, REAL y, REAL w, REAL h, REAL radius, COLORREF fill, COLORREF stroke) {
    GraphicsPath path;
    REAL d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush paint(ink(fill));
    Pen pen(ink(stroke));
    g.FillPath(&paint, &path);
    g.DrawPath(&pen, &path);
}
void text(HDC dc, RECT r, const wchar_t *str, HFONT face, COLORREF color, UINT align = DT_CENTER) {
    HGDIOBJ prev = SelectObject(dc, face);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawText(dc, str, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | align);
    SelectObject(dc, prev);
}
// Seven bars in clockwise order starting at the top, then the center bar.
void digit(Graphics &g, REAL x, REAL y, REAL scale, int value, COLORREF on, COLORREF off) {
    static const unsigned masks[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    static const int ends[][4] = {{3, 2, 21, 2},  {22, 3, 22, 21}, {22, 23, 22, 41}, {3, 42, 21, 42},
                                  {2, 23, 2, 41}, {2, 3, 2, 21},   {3, 22, 21, 22}};
    GraphicsState save = g.Save();
    g.TranslateTransform(x, y);
    g.ScaleTransform(scale, scale);
    SolidBrush lit(ink(on)), unlit(ink(off));
    for (int i = 0; i < 7; ++i) {
        REAL a = (REAL)ends[i][0], b = (REAL)ends[i][1], c = (REAL)ends[i][2], d = (REAL)ends[i][3];
        REAL u = (c - a) / 9, v = (d - b) / 9;
        PointF p[] = {PointF(a, b), PointF(a + u - v, b + v + u), PointF(c - u - v, d - v + u),
                      PointF(c, d), PointF(c - u + v, d - v - u), PointF(a + u + v, b + v - u)};
        g.FillPolygon(value >= 0 && (masks[value] & (1u << i)) ? &lit : &unlit, p, 6);
    }
    g.Restore(save);
}
void meter(HDC dc, int w, int h, bool isIn) {
    COLORREF on = isIn ? colors.inInk : colors.outInk, glass = isIn ? colors.inGlass : colors.outGlass;
    COLORREF off =
        RGB((GetRValue(on) + 9 * GetRValue(glass)) / 10, (GetGValue(on) + 9 * GetGValue(glass)) / 10,
            (GetBValue(on) + 9 * GetBValue(glass)) / 10);
    int pad = w / 16;
    wchar_t number[16];
    _itow(isIn ? incoming : outgoing, number, 10);
    int length = (int)wcslen(number), slots = length > 6 ? length : 6;
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        roundBox(g, 1, 1, (REAL)w - 3, (REAL)h - 3, h * .10f, colors.panel, colors.edge);
        roundBox(g, (REAL)pad, h * .32f, (REAL)(w - 2 * pad), h * .55f, h * .05f, glass, glass);
        REAL scale = (w - 3.f * pad) / (slots * 29 - 5);
        if (scale > h * .40f / 44)
            scale = h * .40f / 44;
        REAL start = (w - (slots * 29 - 5) * scale) / 2;
        for (int i = 0; i < slots; i++) {
            int index = i + length - slots;
            digit(g, start + i * 29 * scale, h * .595f - 22 * scale, scale,
                  index < 0 ? -1 : number[index] - L'0', on, off);
        }
    }
    RECT line = {pad, 0, w - pad, h / 3};
    text(dc, line, isIn ? L"IN" : L"OUT", bold, on, DT_LEFT);
    text(dc, line, isIn ? L"Entering" : L"Leaving", small, colors.secondary, DT_RIGHT);
}
void paint(DRAWITEMSTRUCT *item, int direction) {
    int id = item->CtlID, w = item->rcItem.right, h = item->rcItem.bottom;
    HDC dc = CreateCompatibleDC(item->hDC);
    HBITMAP surface = CreateCompatibleBitmap(item->hDC, w, h);
    HGDIOBJ prev = SelectObject(dc, surface);
    RECT r = {0, 0, w, h};
    FillRect(dc, &r, baseBrush);
    if (id == COUNTS || id == OUTCOUNT)
        meter(dc, w, h, id == COUNTS);
    else if (id == BRAND) {
        DrawIconEx(dc, 0, 0, productIcon(h, h), h, h, 0, NULL, DI_NORMAL);
        r.left = h + h / 4;
        text(dc, r, L"ObjCnt", title, colors.text, DT_LEFT);
    } else {
        bool selected = id == UPBTN + direction;
        bool disabled = (item->itemState & ODS_DISABLED) != 0;
        bool primary = id == START || selected;
        COLORREF fill = primary ? colors.accent : id == ENDCOUNT ? RGB(193, 53, 64) : colors.panel;
        COLORREF fg = primary || id == ENDCOUNT ? RGB(255, 255, 255) : colors.text;
        if (disabled && !selected) {
            fill = colors.muted;
            fg = colors.secondary;
        }
        if (item->itemState & ODS_SELECTED)
            fill = primary ? colors.down : colors.edge;
        {
            Graphics g(dc);
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            roundBox(g, 1, 1, (REAL)w - 3, (REAL)h - 3, h * .25f, fill,
                     fill == colors.panel ? colors.edge : fill);
        }
        wchar_t label[64];
        GetWindowText(item->hwndItem, label, 64);
        text(dc, r, label, bold, fg);
        if (item->itemState & ODS_FOCUS) {
            InflateRect(&r, -5, -5);
            DrawFocusRect(dc, &r);
        }
    }
    BitBlt(item->hDC, 0, 0, w, h, dc, 0, 0, SRCCOPY);
    SelectObject(dc, prev);
    DeleteObject(surface);
    DeleteDC(dc);
}
void emptyView(HDC dc, RECT r, bool configured, bool waiting) {
    COLORREF background = RGB(17, 30, 46);
    int mid = r.bottom / 2, size = r.bottom / 4;
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.Clear(ink(background));
        DrawIconEx(dc, (r.right - size) / 2, mid - size - 4, productIcon(size, size), size, size, 0, NULL,
                   DI_NORMAL);
    }
    RECT caption = {0, mid, r.right, mid + size / 3};
    text(dc, caption,
         waiting      ? L"Connecting..."
         : configured ? L"Ready to preview"
                      : L"No source selected",
         title, RGB(240, 246, 255));
    OffsetRect(&caption, 0, size / 3);
    text(dc, caption,
         configured ? L"Click the picture to place the counting line."
                    : L"Open Objects to learn from an image, or Settings for video.",
         bold, RGB(169, 193, 215));
}
} // namespace ui
