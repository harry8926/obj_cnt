#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <dshow.h>
#include <strsafe.h>
#include <sstream>
#include <cstdio>
#include "capture.h"

#include "log.h"
#include "ids.h"
#include "ui.h"

HINSTANCE module;
Capture camera;
Log history;
Record record;
std::vector<Record> rows;
std::wstring folder, source, label;
int type = 0;
bool ready = false, running = false, preview = false;
DWORD started, lastFrame;
unsigned lastSeen;
std::wstring preferences;
const wchar_t *dirs[] = {L"Up", L"Down", L"Left", L"Right"};
const wchar_t *types[] = {L"USB camera", L"Video file", L"IP camera (RTSP / HTTP)", L"Test video (built-in)"};

void message(HWND w, const wchar_t *s) { MessageBox(w, s, L"ObjCnt", MB_OK | MB_ICONINFORMATION); }
void set(HWND w, int id, const std::wstring &s) { SetDlgItemText(w, id, s.c_str()); }
std::wstring get(HWND w, int id) {
    std::vector<wchar_t> s(GetWindowTextLength(GetDlgItem(w, id)) + 2);
    GetDlgItemText(w, id, &s[0], (int)s.size());
    return &s[0];
}
int sel(HWND w, int id) { return (int)SendDlgItemMessage(w, id, CB_GETCURSEL, 0, 0); }
void selectItem(HWND w, int id, int i) { SendDlgItemMessage(w, id, CB_SETCURSEL, i, 0); }
void add(HWND w, int id, const wchar_t *s) { SendDlgItemMessage(w, id, CB_ADDSTRING, 0, (LPARAM)s); }
void enable(HWND w, int id, bool on) { EnableWindow(GetDlgItem(w, id), on); }
std::string now() {
    SYSTEMTIME t;
    GetSystemTime(&t);
    char b[50];
    sprintf(b, "%04d-%02d-%02d %02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b;
}
std::wstring pick(HWND w, bool video = false) {
    wchar_t file[MAX_PATH] = {0};
    OPENFILENAME of = {0};
    of.lStructSize = sizeof(of);
    of.hwndOwner = w;
    of.lpstrFile = file;
    of.nMaxFile = MAX_PATH;
    of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    of.lpstrFilter =
        video ? L"Video files\0*.mp4;*.avi;*.mkv;*.mov;*.wmv;*.m4v;*.mpeg;*.mpg;*.ts;*.webm;*.y4m\0All "
                L"files\0*.*\0"
              : L"Images\0*.bmp;*.jpg;*.jpeg;*.png;*.tif;*.tiff\0All files\0*.*\0";
    return GetOpenFileName(&of) ? file : L"";
}
std::wstring testVideoPath();
#include "learn.h"
void cameras(HWND w) {
    ICreateDevEnum *dev = NULL;
    IEnumMoniker *list = NULL;
    if (FAILED(CoCreateInstance(CLSID_SystemDeviceEnum, NULL, CLSCTX_INPROC_SERVER, IID_ICreateDevEnum,
                                (void **)&dev)))
        return;
    if (dev->CreateClassEnumerator(CLSID_VideoInputDeviceCategory, &list, 0) == S_OK) {
        IMoniker *m;
        while (list->Next(1, &m, NULL) == S_OK) {
            IPropertyBag *props = NULL;
            if (SUCCEEDED(m->BindToStorage(NULL, NULL, IID_IPropertyBag, (void **)&props))) {
                VARIANT v;
                VariantInit(&v);
                if (SUCCEEDED(props->Read(L"FriendlyName", &v, NULL)) && v.vt == VT_BSTR)
                    add(w, USB, v.bstrVal);
                VariantClear(&v);
                props->Release();
            }
            m->Release();
        }
        list->Release();
    }
    dev->Release();
    int index = type == 0
                    ? (int)SendDlgItemMessage(w, USB, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)source.c_str())
                    : -1;
    selectItem(w, USB, index < 0 ? 0 : index);
}
std::wstring testVideoPath() {
    wchar_t exe[MAX_PATH];
    DWORD size = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (!size || size >= MAX_PATH)
        return L"";
    std::wstring path(exe);
    return path.substr(0, path.find_last_of(L'\\') + 1) + L"tests\\crossings.y4m";
}
void inputs(HWND w) {
    int i = sel(w, TYPE);
    enable(w, USB, !i);
    enable(w, INPUT, i == VideoFile || i == NetworkCamera);
    enable(w, BROWSE, i == VideoFile);
    set(w, INPUT, i == TestVideo ? L"crossings.y4m  (8 seconds)" : i && i == type ? source : L"");
}
INT_PTR CALLBACK settings(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (INT_PTR brush = ui::background(msg, wp, lp))
        return brush;
    if (msg == WM_INITDIALOG) {
        ui::setIcons(w);
        for (int i = 0; i < (int)_countof(types); i++)
            add(w, TYPE, types[i]);
        selectItem(w, TYPE, type);
        add(w, DETECTOR, L"YOLO11n  /  Learned object types");
        add(w, DETECTOR, L"Template  /  Spatial color matching");
        selectItem(w, DETECTOR, camera.useYolo ? 0 : 1);
        SetDlgItemInt(w, CONFIDENCE, camera.confidence, FALSE);
        cameras(w);
        inputs(w);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    switch (LOWORD(wp)) {
    case TYPE:
        if (HIWORD(wp) == CBN_SELCHANGE)
            inputs(w);
        return TRUE;
    case BROWSE: {
        std::wstring file = pick(w, true);
        if (!file.empty())
            set(w, INPUT, file);
        return TRUE;
    }
    case IDCANCEL:
        EndDialog(w, 0);
        return TRUE;
    case IDOK: {
        int i = sel(w, TYPE);
        std::wstring s = i == TestVideo ? testVideoPath() : get(w, i ? INPUT : USB);
        if (isVideoFile(i)) {
            DWORD attributes = GetFileAttributesW(s.c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                message(w, i == TestVideo ? L"Restore tests\\crossings.y4m beside ObjCnt.exe and try again."
                                          : L"Use Browse to choose an existing video file.");
                return TRUE;
            }
        }
        int conf = GetDlgItemInt(w, CONFIDENCE, NULL, FALSE);
        if (s.empty() || conf < 60 || conf > 99) {
            message(w, L"Choose a source and a match level between 60 and 99.");
            return TRUE;
        }
        std::wstring info = i == TestVideo ? L"crossings.y4m" : s;
        if (i == 2) {
            size_t p = s.find(L"://");
            if (p == std::wstring::npos ||
                (s.substr(0, p) != L"rtsp" && s.substr(0, p) != L"http" && s.substr(0, p) != L"https")) {
                message(w, L"Enter an rtsp://, http:// or https:// stream URL.");
                return TRUE;
            }
            info = s.substr(p + 3);
            info = info.substr(0, info.find_first_of(L"/?#"));
            size_t at = info.rfind(L'@');
            if (at != std::wstring::npos)
                info.erase(0, at + 1);
            if (info.empty()) {
                message(w, L"Enter a camera host.");
                return TRUE;
            }
        }
        bool useYolo = sel(w, DETECTOR) == 0;
        if (useYolo && !camera.loadYolo()) {
            message(w, L"Cannot start YOLO11n. Check the ai folder and install the included VC++ x86 "
                       L"runtime, or select Template.");
            return TRUE;
        }
        camera.close();
        camera.useYolo = useYolo;
        WritePrivateProfileString(L"Detector", L"YOLO", useYolo ? L"1" : L"0", preferences.c_str());
        camera.confidence = conf;
        camera.boxes.clear();
        preview = false;
        camera.frames = 0;
        camera.counter.reset();
        camera.session.reset(camera.types.size(), camera.counter);
        type = i;
        source = s;
        label = std::wstring(useYolo ? L"YOLO11n  |  " : L"Template  |  ") + types[i] + L"  |  " + info;
        EndDialog(w, 1);
        return TRUE;
    }
    }
    return FALSE;
}
INT_PTR CALLBACK edit(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (INT_PTR brush = ui::background(msg, wp, lp))
        return brush;
    if (msg == WM_INITDIALOG) {
        ui::setIcons(w);
        if (record.id)
            SetWindowText(w, L"Edit count");
        set(w, SUMMARY,
            wide(record.kind + "  |  " + record.start + " UTC   |   IN " + record.direction + "\r\n" +
                 record.source));
        SetDlgItemInt(w, INNUM, record.incoming, FALSE);
        SetDlgItemInt(w, OUTNUM, record.outgoing, FALSE);
        set(w, NOTE, wide(record.note));
        if (!record.id) {
            enable(w, INNUM, false);
            enable(w, OUTNUM, false);
            set(w, SUMMARY, L"Save counts for all object types? Each type gets a separate log row.");
        }
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    if (LOWORD(wp) == IDCANCEL) {
        if (!record.id && MessageBox(w, L"Discard this count?", L"ObjCnt", MB_YESNO | MB_DEFBUTTON2) != IDYES)
            return TRUE;
        EndDialog(w, 0);
        return TRUE;
    }
    if (LOWORD(wp) != IDOK)
        return FALSE;
    BOOL a, b;
    int x = GetDlgItemInt(w, INNUM, &a, FALSE), y = GetDlgItemInt(w, OUTNUM, &b, FALSE);
    if (!a || !b || x < 0 || y < 0) {
        message(w, L"Enter two nonnegative counts up to 2147483647.");
        return TRUE;
    }
    record.incoming = x;
    record.outgoing = y;
    record.note = utf8(get(w, NOTE));
    if (!(record.id ? history.write(record) : history.saveSession(record, camera.types, camera.session))) {
        message(w, L"Save failed. Check database permissions and disk space.");
        return TRUE;
    }
    EndDialog(w, 1);
    return TRUE;
}
void refresh(HWND w) {
    HWND table = GetDlgItem(w, TABLECTRL);
    ListView_DeleteAllItems(table);
    if (!history.read(rows)) {
        message(w, L"Cannot read log.");
        return;
    }
    for (int i = 0; i < (int)rows.size(); ++i) {
        Record &r = rows[i];
        wchar_t a[32], b[32];
        _itow(r.incoming, a, 10);
        _itow(r.outgoing, b, 10);
        std::wstring cells[] = {wide(r.kind),      wide(r.start),  wide(r.end), a, b,
                                wide(r.direction), wide(r.source), wide(r.note)};
        LVITEM item = {0};
        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.pszText = (LPWSTR)cells[0].c_str();
        ListView_InsertItem(table, &item);
        for (int j = 1; j < 8; ++j)
            ListView_SetItemText(table, i, j, (LPWSTR)cells[j].c_str());
    }
}
INT_PTR CALLBACK logs(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (INT_PTR brush = ui::background(msg, wp, lp))
        return brush;
    HWND table = GetDlgItem(w, TABLECTRL);
    if (msg == WM_INITDIALOG) {
        ui::setIcons(w);
        ListView_SetExtendedListViewStyle(table, LVS_EX_FULLROWSELECT);
        ListView_SetBkColor(table, ui::colors.panel);
        ListView_SetTextBkColor(table, ui::colors.panel);
        ListView_SetTextColor(table, ui::colors.text);
        const wchar_t *titles[] = {L"Object type", L"Start UTC",    L"End UTC", L"IN",
                                   L"OUT",         L"IN direction", L"Source",  L"Note"};
        int widths[] = {118, 140, 140, 55, 55, 88, 210, 150};
        for (int i = 0; i < 8; ++i) {
            LVCOLUMN c = {0};
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.pszText = (LPWSTR)titles[i];
            c.cx = widths[i];
            ListView_InsertColumn(table, i, &c);
        }
        refresh(w);
        return TRUE;
    }
    if (msg != WM_COMMAND)
        return FALSE;
    int cmd = LOWORD(wp);
    if (cmd == IDCANCEL || cmd == IDOK) {
        EndDialog(w, 0);
        return TRUE;
    }
    if (cmd != CHANGE && cmd != REMOVELOG)
        return FALSE;
    int i = ListView_GetNextItem(table, -1, LVNI_SELECTED);
    if (i < 0) {
        message(w, L"Select a log entry first.");
        return TRUE;
    }
    record = rows[i];
    if (cmd == CHANGE)
        DialogBox(module, MAKEINTRESOURCE(EDITRUN), w, edit);
    else if (MessageBox(w, L"Permanently delete this entry?", L"ObjCnt", MB_YESNO | MB_DEFBUTTON2) == IDYES &&
             !history.write(record, true))
        message(w, L"Delete failed.");
    refresh(w);
    return TRUE;
}
void draw(DRAWITEMSTRUCT *d) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    int w = r.right, h = r.bottom;
    BITMAPINFO b = {0};
    b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biWidth = Counter::W;
    b.bmiHeader.biHeight = -Counter::H;
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    Counter &c = camera.counter;
    camera.enter();
    if (!camera.frames) {
        camera.leave();
        ui::emptyView(dc, r, !source.empty(), preview || running);
        return;
    }
    StretchDIBits(dc, 0, 0, w, h, 0, 0, Counter::W, Counter::H, &camera.image[0], &b, DIB_RGB_COLORS,
                  SRCCOPY);
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(34, 240, 182));
    HGDIOBJ old = SelectObject(dc, pen);
    HGDIOBJ brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    SetBkColor(dc, RGB(14, 32, 55));
    SetTextColor(dc, RGB(226, 255, 248));
    HGDIOBJ font = SelectObject(dc, ui::small);
    for (size_t i = 0; i < camera.boxes.size(); i++) {
        const Box &box = camera.boxes[i];
        int left = box.x * w / Counter::W, top = box.y * h / Counter::H;
        Rectangle(dc, left, top, (box.x + box.w) * w / Counter::W, (box.y + box.h) * h / Counter::H);
        std::wstring name = wide(camera.types[box.kind].name);
        TextOut(dc, left, (std::max)(0, top - 18), name.c_str(), (int)name.size());
    }
    SelectObject(dc, font);
    SelectObject(dc, brush);
    camera.leave();
    bool horiz = c.direction < 2;
    int x = horiz ? w / 2 : c.line * w / Counter::W, y = horiz ? c.line * h / Counter::H : h / 2;
    MoveToEx(dc, horiz ? 0 : x, horiz ? y : 0, NULL);
    LineTo(dc, horiz ? w : x, horiz ? y : h);
    int sign = c.direction % 2 ? 1 : -1, dx = horiz ? 0 : sign, dy = horiz ? sign : 0;
    MoveToEx(dc, x - 20 * dx, y - 20 * dy, NULL);
    LineTo(dc, x + 20 * dx, y + 20 * dy);
    for (int k = -1; k <= 1; k += 2) {
        MoveToEx(dc, x + 20 * dx, y + 20 * dy, NULL);
        LineTo(dc, x + 10 * dx + k * dy * 8, y + 10 * dy + k * dx * 8);
    }
    SelectObject(dc, old);
    DeleteObject(pen);
}
void tableColors(HWND w) {
    HWND table = GetDlgItem(w, LIVE);
    ListView_SetBkColor(table, ui::colors.panel);
    ListView_SetTextBkColor(table, ui::colors.panel);
    ListView_SetTextColor(table, ui::colors.text);
}
void setupTable(HWND w) {
    HWND table = GetDlgItem(w, LIVE);
    ListView_SetExtendedListViewStyle(table, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    RECT r;
    GetClientRect(table, &r);
    const wchar_t *labels[] = {L"Object type", L"IN", L"OUT", L"Examples", L"Note"};
    int widths[] = {30, 12, 12, 14, 32};
    for (int i = 0; i < 5; i++) {
        LVCOLUMN c = {0};
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.pszText = (LPWSTR)labels[i];
        c.cx = (r.right - GetSystemMetrics(SM_CXVSCROLL) - 5) * widths[i] / 100;
        ListView_InsertColumn(table, i, &c);
    }
}
std::vector<int> previousCounts;
int activeExamples(const Category &type) {
    int count = 0;
    for (size_t i = 0; i < type.samples.size(); ++i)
        if (!camera.useYolo || !type.samples[i].embedding.empty())
            ++count;
    return count;
}
void updateExamples(HWND w) {
    for (int i = 0; i < (int)camera.types.size(); ++i) {
        wchar_t n[32];
        _itow(activeExamples(camera.types[i]), n, 10);
        ListView_SetItemText(GetDlgItem(w, LIVE), i, 3, n);
    }
    SetWindowText(w, camera.useYolo ? L"ObjCnt  |  YOLO11n" : L"ObjCnt  |  Template");
}
bool reload(HWND w) {
    if (!history.load(camera.types)) {
        message(w, L"Could not load the saved models. Restart and check database access.");
        return false;
    }
    camera.boxes.clear();
    camera.counter.reset();
    camera.session.reset(camera.types.size(), camera.counter);
    HWND table = GetDlgItem(w, LIVE);
    ListView_DeleteAllItems(table);
    previousCounts.assign(camera.types.size() * 2, -1);
    set(w, TYPELABEL,
        camera.types.empty() ? L"NO TYPES   /   Click Objects to teach your first type" : L"COUNTS BY TYPE");
    for (int i = 0; i < (int)camera.types.size(); i++) {
        const Category &c = camera.types[i];
        std::wstring name = wide(c.name), note = wide(c.note);
        LVITEM item = {0};
        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.pszText = (LPWSTR)name.c_str();
        ListView_InsertItem(table, &item);
        wchar_t n[32];
        _itow((int)c.samples.size(), n, 10);
        ListView_SetItemText(table, i, 3, n);
        ListView_SetItemText(table, i, 4, (LPWSTR)note.c_str());
    }
    return true;
}
void controls(HWND w) {
    updateExamples(w);
    enable(w, SETTINGS, !running);
    for (int i = 0; i < 4; i++)
        enable(w, UPBTN + i, !running);
    enable(w, START, ready && !running && !camera.types.empty());
    enable(w, LOGS, !running);
    enable(w, TRAIN, !running);
    enable(w, PREVIEW, ready && !running);
    enable(w, ENDCOUNT, running || preview);
    set(w, STATUS,
        running                ? L"Counting"
        : preview              ? L"Preview    /    Click the picture to move the line"
        : camera.types.empty() ? L"Open Objects to learn an example."
                               : L"Ready   /   Click the preview to position the line");
    InvalidateRect(GetDlgItem(w, VIEW), NULL, FALSE);
}
void totals(HWND w) {
    camera.enter();
    int a = camera.counter.in, b = camera.counter.out;
    std::vector<int> counts;
    for (size_t i = 0; i < camera.session.counters.size(); ++i) {
        counts.push_back(camera.session.counters[i].in);
        counts.push_back(camera.session.counters[i].out);
    }
    camera.leave();
    for (size_t i = 0; i < counts.size(); i++)
        if (i < previousCounts.size() && previousCounts[i] != counts[i]) {
            wchar_t n[32];
            _itow(counts[i], n, 10);
            ListView_SetItemText(GetDlgItem(w, LIVE), (int)i / 2, 1 + (int)i % 2, n);
        }
    previousCounts.swap(counts);
    if (a == ui::incoming && b == ui::outgoing)
        return;
    ui::incoming = a;
    ui::outgoing = b;
    wchar_t text[32];
    StringCchPrintfW(text, 32, L"IN %d", a);
    set(w, COUNTS, text);
    StringCchPrintfW(text, 32, L"OUT %d", b);
    set(w, OUTCOUNT, text);
    InvalidateRect(GetDlgItem(w, COUNTS), NULL, FALSE);
    InvalidateRect(GetDlgItem(w, OUTCOUNT), NULL, FALSE);
}
void applyTheme(HWND w) {
    tableColors(w);
    set(w, THEME, ui::night ? L"Light mode" : L"Dark mode");
    RedrawWindow(w, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
}
void finish(HWND w, bool failed = false) {
    bool save = running;
    running = preview = false;
    camera.close();

    record.end = now();
    record.incoming = camera.counter.in;
    record.outgoing = camera.counter.out;
    totals(w);
    controls(w);
    if (camera.inferenceError)
        message(w, L"YOLO inference failed. The session stopped. Check the runtime and available memory.");
    else if (failed)
        message(w, L"Stream interrupted or unavailable. Check the source, credentials and camera access.");
    if (save && camera.frames) {
        if (failed)
            record.note = camera.inferenceError ? "YOLO inference failed" : "Stream interrupted";
        int result = (int)DialogBox(module, MAKEINTRESOURCE(EDITRUN), w, edit);
        set(w, STATUS, result == 1 ? L"Saved to log" : L"Count not saved");
    }
}
void begin(HWND w, bool count) {
    if (count && camera.types.empty())
        return;
    if (source.empty()) {
        if (DialogBox(module, MAKEINTRESOURCE(SETTINGS), w, settings) != 1)
            return;
        set(w, INFO, label);
    }
    if (count)
        for (size_t i = 0; i < camera.types.size(); ++i)
            if (!activeExamples(camera.types[i])) {
                message(w, (L"Teach a YOLO example for " + wide(camera.types[i].name) +
                            L" in Objects, or select Template in Settings.")
                               .c_str());
                return;
            }
    bool reuse = count && preview && !isVideoFile(type) && camera.status() == libvlc_Playing;
    lastSeen = 0;
    lastFrame = started = GetTickCount();
    if (reuse)
        camera.start();
    else if (!camera.open(type, source, count)) {
        running = preview = false;
        controls(w);
        message(w, L"Cannot open source.");
        return;
    }
    running = count;
    preview = !count;
    record = Record();
    record.start = now();
    record.source = utf8(label);
    record.direction = utf8(dirs[camera.counter.direction]);
    totals(w);
    controls(w);
}
INT_PTR CALLBACK mainDialog(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (INT_PTR brush = ui::background(msg, wp, lp))
        return brush;
    Counter &c = camera.counter;
    switch (msg) {
    case WM_INITDIALOG:
        preferences = folder + L"appearance.ini";
        ui::init(w, preferences);
        camera.useYolo = GetPrivateProfileInt(L"Detector", L"YOLO", 1, preferences.c_str()) != 0;
        applyTheme(w);
        {
            HWND view = GetDlgItem(w, VIEW);
            RECT r;
            GetClientRect(view, &r);
            SetWindowRgn(view, CreateRoundRectRgn(0, 0, r.right + 1, r.bottom + 1, 24, 24), TRUE);
        }
        setupTable(w);
        if (!reload(w)) {
            EndDialog(w, -1);
            return TRUE;
        }
        totals(w);
        controls(w);
        SetTimer(w, 1, 50, NULL);
        if (!ready)
            message(w, L"Cannot initialize libVLC. Check the plugins folder beside ObjCnt.exe and restart.");
        return TRUE;
    case WM_TIMER:
        if (preview || running) {
            int state = camera.status();
            camera.enter();
            unsigned frames = camera.frames;
            bool inferenceError = camera.inferenceError;

            camera.leave();
            DWORD tick = GetTickCount();
            if (lastSeen != frames) {
                lastFrame = tick;
                lastSeen = frames;
            }
            if (inferenceError || state >= libvlc_Stopped || tick - lastFrame > 20000) {
                finish(w, inferenceError || state != libvlc_Ended || !frames);
            } else {
                InvalidateRect(GetDlgItem(w, VIEW), NULL, FALSE);
                totals(w);
                if (running) {
                    std::wostringstream info;
                    info << L"Counting   |   " << (tick - started) / 1000 << L" s";
                    if (!frames)
                        info << L"   |   Waiting for video";
                    if (info.str() != get(w, STATUS))
                        set(w, STATUS, info.str());
                }
            }
        }
        return TRUE;
    case WM_DRAWITEM:
        if (wp == VIEW)
            draw((DRAWITEMSTRUCT *)lp);
        else
            ui::paint((DRAWITEMSTRUCT *)lp, c.direction);
        return TRUE;
    case WM_CLOSE:
        if (running) {
            finish(w);
            return TRUE;
        }
        camera.close();
        KillTimer(w, 1);

        EndDialog(w, 0);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDCANCEL:
            SendMessage(w, WM_CLOSE, 0, 0);
            return TRUE;
        case THEME:
            ui::palette(!ui::night);
            WritePrivateProfileString(L"Display", L"Dark", ui::night ? L"1" : L"0", preferences.c_str());
            applyTheme(w);
            return TRUE;
        case ENDCOUNT:
            if (running || preview)
                finish(w);
            return TRUE;
        }
        if (running)
            return FALSE;
        switch (LOWORD(wp)) {
        case UPBTN:
        case DOWNBTN:
        case LEFTBTN:
        case RIGHTBTN: {
            int dir = LOWORD(wp) - UPBTN;
            if (dir / 2 != c.direction / 2)
                c.line = (dir < 2 ? Counter::H : Counter::W) / 2;
            c.direction = dir;
            for (int i = 0; i < 4; i++)
                InvalidateRect(GetDlgItem(w, UPBTN + i), NULL, FALSE);
            InvalidateRect(GetDlgItem(w, VIEW), NULL, FALSE);
            return TRUE;
        }
        case VIEW:
            if (HIWORD(wp) == STN_CLICKED) {
                HWND v = GetDlgItem(w, VIEW);
                POINT p;
                RECT r;
                GetCursorPos(&p);
                ScreenToClient(v, &p);
                GetClientRect(v, &r);
                int n = c.direction < 2 ? Counter::H : Counter::W;
                int pos = c.direction < 2 ? p.y * n / r.bottom : p.x * n / r.right;
                c.line = pos < 24 ? 24 : pos > n - 24 ? n - 24 : pos;
                InvalidateRect(v, NULL, FALSE);
            }
            return TRUE;
        case SETTINGS:
            if (preview)
                finish(w);
            if (DialogBox(module, MAKEINTRESOURCE(SETTINGS), w, settings) == 1) {
                set(w, INFO, label);
                totals(w);
                controls(w);
            }
            return TRUE;
        case LOGS:
            DialogBox(module, MAKEINTRESOURCE(LOGS), w, logs);
            return TRUE;
        case TRAIN:
            if (preview)
                finish(w);
            if (DialogBox(module, MAKEINTRESOURCE(TRAIN), w, learning::dialog) == 1) {
                if (!reload(w)) {
                    SendMessage(w, WM_CLOSE, 0, 0);
                    return TRUE;
                }
                totals(w);
            }
            controls(w);
            return TRUE;
        case PREVIEW:
            begin(w, false);
            return TRUE;
        case START:
            begin(w, true);
            return TRUE;
        }
    }
    return FALSE;
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    module = instance;
    INITCOMMONCONTROLSEX init = {sizeof(init), ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&init);
    if (FAILED(CoInitialize(NULL)))
        return 1;
    wchar_t path[MAX_PATH];
    if (FAILED(SHGetFolderPath(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, 0, path)))
        return 2;
    folder = std::wstring(path) + L"\\ObjCnt\\";
    CreateDirectory(folder.c_str(), NULL);
    if (!history.open(utf8(folder + L"counts.sqlite3").c_str())) {
        message(NULL, L"Cannot open the local count database.");
        return 3;
    }
    ready = camera.init();
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if (Gdiplus::GdiplusStartup(&token, &input, NULL) != Gdiplus::Ok)
        return 5;
    INT_PTR result = DialogBox(module, MAKEINTRESOURCE(MAIN), NULL, mainDialog);
    ui::destroy();
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
    return result < 0 ? 4 : 0;
}
