#pragma once
#include <windowsx.h>
namespace learning {
std::vector<unsigned char> photo;
POINT anchor, last;
bool dragging = false, selected = false;
WNDPROC previous;
RECT area;
void hint(HWND w) {
    std::wostringstream msg;
    int i = sel(w, KIND) - 1;
    if (i >= 0)
        msg << camera.types[i].samples.size() << L" saved example(s). ";
    if (selected)
        msg << area.right - area.left << L" x " << area.bottom - area.top
            << L" px. Save to add this example.";
    else
        msg << (i >= 0 ? L"Save edits directly, or draw to add an example."
                       : L"Open an image or try Demo image. Draw to teach this type.");
    set(w, TIP, msg.str());
    enable(w, CLEARROI, selected);
    enable(w, DELETETYPE, i >= 0);
}
void clear(HWND w) {
    selected = dragging = false;
    hint(w);
    InvalidateRect(GetDlgItem(w, CANVAS), NULL, FALSE);
}
void change(HWND w) {
    int i = sel(w, KIND) - 1;
    set(w, CLASSNAMEBOX, i < 0 ? L"" : wide(camera.types[i].name));
    set(w, NOTE, i < 0 ? L"" : wide(camera.types[i].note));
    hint(w);
}
void restore(HWND w) {
    if (camera.frames)
        photo = camera.image;
    else
        photo.clear();
    clear(w);
}
bool loadImage(const std::wstring &file) {
    using namespace Gdiplus;
    Bitmap sourceImage(file.c_str());
    if (sourceImage.GetLastStatus() != Ok || !sourceImage.GetWidth() || !sourceImage.GetHeight())
        return false;
    std::vector<unsigned char> data(Counter::N * 4);
    Bitmap target(Counter::W, Counter::H, 4 * Counter::W, PixelFormat32bppRGB, &data[0]);
    if (target.GetLastStatus() != Ok)
        return false;
    {
        Graphics g(&target);
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
        if (g.DrawImage(&sourceImage, 0, 0, (int)Counter::W, (int)Counter::H) != Ok)
            return false;
    }
    photo.swap(data);
    return true;
}
void paint(DRAWITEMSTRUCT *d) {
    RECT r = d->rcItem;
    HDC dc = d->hDC;
    if (photo.empty()) {
        FillRect(dc, &r, ui::panelBrush);
        ui::text(dc, r, L"Open an image or preview a video first", ui::bold, ui::colors.secondary);
        return;
    }
    BITMAPINFO b = {0};
    b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biWidth = Counter::W;
    b.bmiHeader.biHeight = -Counter::H;
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    StretchDIBits(dc, 0, 0, r.right, r.bottom, 0, 0, Counter::W, Counter::H, &photo[0], &b, DIB_RGB_COLORS,
                  SRCCOPY);
    if (selected || dragging) {
        HPEN pen = CreatePen(PS_SOLID, 3, RGB(34, 240, 182));
        HGDIOBJ old = SelectObject(dc, pen), brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        Rectangle(dc, area.left * r.right / Counter::W, area.top * r.bottom / Counter::H,
                  area.right * r.right / Counter::W, area.bottom * r.bottom / Counter::H);
        SelectObject(dc, old);
        SelectObject(dc, brush);
        DeleteObject(pen);
    }
}
LRESULT CALLBACK mouse(HWND v, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CAPTURECHANGED && dragging)
        clear(GetParent(v));
    if (!photo.empty() &&
        (msg == WM_LBUTTONDOWN || (dragging && (msg == WM_MOUSEMOVE || msg == WM_LBUTTONUP)))) {
        RECT r;
        GetClientRect(v, &r);
        last.x = MulDiv(GET_X_LPARAM(lp), Counter::W, r.right);
        last.y = MulDiv(GET_Y_LPARAM(lp), Counter::H, r.bottom);
        last.x = last.x < 0 ? 0 : last.x > Counter::W ? Counter::W : last.x;
        last.y = last.y < 0 ? 0 : last.y > Counter::H ? Counter::H : last.y;
        if (msg == WM_LBUTTONDOWN) {
            SetCapture(v);
            anchor = last;
            dragging = true;
            selected = false;
        }
        area.left = (std::min)(last.x, anchor.x);
        area.right = (std::max)(last.x, anchor.x);
        area.top = (std::min)(last.y, anchor.y);
        area.bottom = (std::max)(last.y, anchor.y);
        if (msg == WM_LBUTTONUP) {
            dragging = false;
            ReleaseCapture();
            selected = true;
            hint(GetParent(v));
        }
        InvalidateRect(v, NULL, FALSE);
        return 0;
    }
    return CallWindowProc(previous, v, msg, wp, lp);
}
INT_PTR CALLBACK dialog(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (INT_PTR b = ui::background(msg, wp, lp))
        return b;
    if (msg == WM_INITDIALOG) {
        ui::setIcons(w);
        SetWindowText(w, camera.useYolo ? L"Objects  |  Learn with YOLO11n"
                                        : L"Objects  |  Learn a color template");
        previous = (WNDPROC)SetWindowLongPtr(GetDlgItem(w, CANVAS), GWLP_WNDPROC, (LONG_PTR)mouse);
        add(w, KIND, L"+ New type");
        for (size_t i = 0; i < camera.types.size(); ++i)
            add(w, KIND, wide(camera.types[i].name).c_str());
        selectItem(w, KIND, 0);
        SendDlgItemMessage(w, CLASSNAMEBOX, EM_SETLIMITTEXT, 48, 0);
        SendDlgItemMessage(w, NOTE, EM_SETLIMITTEXT, 500, 0);
        enable(w, RESTORE, camera.frames > 0);
        restore(w);
        return TRUE;
    }
    if (msg == WM_DRAWITEM && wp == CANVAS) {
        paint((DRAWITEMSTRUCT *)lp);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int i = sel(w, KIND) - 1;
    switch (LOWORD(wp)) {
    case KIND:
        if (HIWORD(wp) == CBN_SELCHANGE)
            change(w);
        return TRUE;
    case RESTORE:
        restore(w);
        return TRUE;
    case CLEARROI:
        clear(w);
        return TRUE;
    case DEMOIMAGE: {
        std::wstring demo = testVideoPath();
        if (loadImage(demo.substr(0, demo.find_last_of(L"\\/") + 1) + L"examples.bmp"))
            clear(w);
        else
            message(w, L"Restore tests\\examples.bmp next to ObjCnt.exe.");
        return TRUE;
    }
    case PHOTO: {
        std::wstring file = pick(w);
        if (!file.empty()) {
            if (loadImage(file))
                clear(w);
            else
                message(w, L"Open a valid JPEG, PNG, BMP or TIFF image.");
        }
        return TRUE;
    }
    case IDCANCEL:
        EndDialog(w, 0);
        return TRUE;
    case DELETETYPE:
        if (i >= 0 && MessageBox(w, L"Delete this type and all its examples? Saved logs will remain.",
                                 L"Objects", MB_YESNO | MB_DEFBUTTON2) == IDYES) {
            if (history.eraseCategory(camera.types[i].id))
                EndDialog(w, 1);
            else
                message(w, L"Could not delete the type.");
        }
        return TRUE;
    case IDOK: {
        Category item;
        if (i >= 0)
            item.id = camera.types[i].id;
        std::wstring name = get(w, CLASSNAMEBOX);
        if (name.find_first_not_of(L" \t") == std::wstring::npos) {
            message(w, L"Enter a type name.");
            return TRUE;
        }
        item.name = utf8(name.substr(name.find_first_not_of(L" \t"),
                                     name.find_last_not_of(L" \t") - name.find_first_not_of(L" \t") + 1));
        item.note = utf8(get(w, NOTE));
        if (!selected && i < 0) {
            message(w, L"Draw a rectangle for the first example.");
            return TRUE;
        }
        Sample sample;
        if (selected) {
            Matcher model;
            model.prepare(&photo[0]);
            if (!model.learn(area.left, area.top, area.right - area.left, area.bottom - area.top, sample)) {
                message(w, L"Select a rectangle at least 18 x 18 pixels in the processed frame.");
                return TRUE;
            }
        }
        if (selected && camera.useYolo &&
            (!camera.loadYolo() || !camera.yolo.learn(&photo[0], area.left, area.top, sample))) {
            message(w, L"YOLO learning failed. Check the ai folder and the Microsoft VC++ x86 runtime. No "
                       L"changes were saved.");
            return TRUE;
        }
        if (!history.saveCategory(item, selected ? &sample : NULL)) {
            message(w, L"Could not save. Check for a duplicate name or a database error.");
            return TRUE;
        }
        EndDialog(w, 1);
        return TRUE;
    }
    }
    return FALSE;
}
} // namespace learning
