// Flèche : Win+Maj+S, on trace, c'est prêt.
#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <shlobj.h>
#include <shellscalingapi.h>
#include <gdiplus.h>
#include <cmath>
#include <cwchar>
#include <string>
#include <vector>

#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")
#pragma comment(lib, "advapi32")
#pragma comment(lib, "shell32")
#pragma comment(lib, "ole32")
#pragma comment(lib, "shcore")
#pragma comment(lib, "gdiplus")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace Gdiplus;

const wchar_t NAME[] = L"Flèche";
const wchar_t CLASS_NAME[] = L"FlecheCapture";
const wchar_t RUN_KEY[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const UINT WM_CAPTURE = WM_APP, WM_QUIT_APP = WM_APP + 1;
const Color RED(255, 255, 45, 60), WHITE(255, 255, 255, 255), DARK(255, 32, 33, 36);

// L'ordre est celui des boutons de la barre.
enum Button { ARROW, BOX, LINE, NUMBER, DONE, CANCEL, BUTTON_COUNT };
struct Shape { int tool; POINT a, b; };
struct Dib { HDC dc; HBITMAP bmp; BYTE* bits; int w, h, stride; BITMAPINFOHEADER head; };

HWND wnd;
ULONG_PTR gdiplus;
Dib shot, dimmed, back;       // écran figé, écran assombri, tampon d'affichage
POINT origin;                 // coin haut gauche du bureau (négatif si un écran est à gauche)
RECT region, bar;
float scale;
bool isOpen, editing, dragging;
POINT from, to;
int tool;
std::vector<Shape> shapes;

void error(const wchar_t* text) { MessageBoxW(nullptr, text, NAME, MB_ICONERROR | MB_SETFOREGROUND); }

Dib makeDib(int w, int h, WORD bpp) {
    Dib d = {};
    d.w = w; d.h = h; d.stride = (w * bpp + 31) / 32 * 4;
    d.head = { sizeof(BITMAPINFOHEADER), w, h, 1, bpp, BI_RGB, (DWORD)(d.stride * h) };
    d.dc = CreateCompatibleDC(nullptr);
    d.bmp = CreateDIBSection(nullptr, (BITMAPINFO*)&d.head, DIB_RGB_COLORS, (void**)&d.bits, nullptr, 0);
    if (d.bmp) SelectObject(d.dc, d.bmp);
    return d;
}

void freeDib(Dib& d) {
    DeleteDC(d.dc);
    DeleteObject(d.bmp);
    d = {};
}

RECT normalized(POINT a, POINT b) { return { min(a.x, b.x), min(a.y, b.y), max(a.x, b.x), max(a.y, b.y) }; }

void drawShape(Graphics& g, int kind, PointF a, PointF b, Color color, float width) {
    Pen pen(color, width);
    pen.SetStartCap(LineCapRound);
    if (kind == BOX) {
        g.DrawRectangle(&pen, min(a.X, b.X), min(a.Y, b.Y), fabsf(b.X - a.X), fabsf(b.Y - a.Y));
        return;
    }
    if (kind == LINE) {
        pen.SetEndCap(LineCapRound);
        g.DrawLine(&pen, a, b);
        return;
    }
    float length = hypotf(b.X - a.X, b.Y - a.Y);
    if (length < 1) return;
    float ux = (b.X - a.X) / length, uy = (b.Y - a.Y) / length;
    float head = min(width * 5, length), half = head * 0.45f;
    PointF base(b.X - ux * head, b.Y - uy * head);
    g.DrawLine(&pen, a, PointF(b.X - ux * head * 0.8f, b.Y - uy * head * 0.8f));
    PointF tip[] = { b, PointF(base.X - uy * half, base.Y + ux * half), PointF(base.X + uy * half, base.Y - ux * half) };
    SolidBrush brush(color);
    g.FillPolygon(&brush, tip, 3);
}

void drawNumber(Graphics& g, int number, PointF center, float radius, Color fill, Color text) {
    SolidBrush disc(fill), ink(text);
    g.FillEllipse(&disc, center.X - radius, center.Y - radius, radius * 2, radius * 2);
    FontFamily family(L"Segoe UI");
    // À deux chiffres, le texte rétrécit pour rester dans le rond.
    Font font(&family, radius * (number > 9 ? 1.0f : 1.3f), FontStyleBold, UnitPixel);
    StringFormat centered(StringFormat::GenericTypographic());
    centered.SetAlignment(StringAlignmentCenter);
    centered.SetLineAlignment(StringAlignmentCenter);
    g.SetTextRenderingHint(TextRenderingHintAntiAlias);
    g.DrawString(std::to_wstring(number).c_str(), -1, &font, center, &centered, &ink);
}

void drawShapes(Graphics& g) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    int number = 0;
    for (const Shape& s : shapes)
        if (s.tool == NUMBER) drawNumber(g, ++number, PointF((float)s.b.x, (float)s.b.y), 15 * scale, RED, WHITE);
        else drawShape(g, s.tool, PointF((float)s.a.x, (float)s.a.y), PointF((float)s.b.x, (float)s.b.y), RED, 4 * scale);
}

void drawBar(Graphics& g) {
    float size = (float)(bar.bottom - bar.top), pad = size * 0.3f, width = 2 * scale;
    SolidBrush background(DARK), selected(RED);
    g.FillRectangle(&background, (float)bar.left, (float)bar.top, size * BUTTON_COUNT, size);
    g.FillRectangle(&selected, bar.left + tool * size, (float)bar.top, size, size);
    for (int i = 0; i < BUTTON_COUNT; i++) {
        float l = bar.left + i * size + pad, t = bar.top + pad, r = l + size - 2 * pad, b = t + size - 2 * pad;
        if (i == DONE) {
            Pen pen(WHITE, width);
            PointF check[] = { PointF(l, (t + b) / 2), PointF(l + (r - l) * 0.38f, b - scale), PointF(r, t + scale) };
            g.DrawLines(&pen, check, 3);
        } else if (i == CANCEL) {
            drawShape(g, LINE, PointF(l, t), PointF(r, b), WHITE, width);
            drawShape(g, LINE, PointF(l, b), PointF(r, t), WHITE, width);
        } else if (i == NUMBER) {
            drawNumber(g, 1, PointF((l + r) / 2, (t + b) / 2), (r - l) * 0.6f, WHITE, i == tool ? RED : DARK);
        } else {
            drawShape(g, i, PointF(l, b), PointF(r, t), WHITE, width);
        }
    }
}

void paint(HDC dc) {
    BitBlt(back.dc, 0, 0, back.w, back.h, dimmed.dc, 0, 0, SRCCOPY);
    RECT r = editing ? region : normalized(from, to);
    if (editing || dragging) {
        int w = r.right - r.left, h = r.bottom - r.top;
        BitBlt(back.dc, r.left, r.top, w, h, shot.dc, r.left, r.top, SRCCOPY);
        Graphics g(back.dc);
        Pen border(WHITE, 1);
        g.DrawRectangle(&border, (INT)r.left - 1, (INT)r.top - 1, w + 1, h + 1);
        if (editing) {
            g.SetClip(Rect(r.left, r.top, w, h));
            if (dragging) shapes.push_back({ tool, from, to });
            drawShapes(g);
            if (dragging) shapes.pop_back();
            g.ResetClip();
            drawBar(g);
        }
    }
    BitBlt(dc, 0, 0, back.w, back.h, back.dc, 0, 0, SRCCOPY);
}

// Sous la zone, sinon au-dessus, sinon dedans ; toujours sur l'écran de la zone.
void placeBar() {
    RECT onDesktop = region;
    OffsetRect(&onDesktop, origin.x, origin.y);
    HMONITOR monitor = MonitorFromRect(&onDesktop, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = { sizeof info };
    GetMonitorInfoW(monitor, &info);
    RECT screen = info.rcMonitor;
    OffsetRect(&screen, -origin.x, -origin.y);
    UINT dpi = 96, unused;
    GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi, &unused);
    scale = dpi / 96.0f;
    int size = (int)(40 * scale), gap = (int)(8 * scale), width = size * BUTTON_COUNT;
    int x = max(screen.left, min(region.right, screen.right) - width);
    int y = region.bottom + gap;
    if (y + size > screen.bottom) y = region.top - gap - size;
    if (y < screen.top) y = min(region.bottom, screen.bottom) - gap - size;
    bar = { x, y, x + width, y + size };
}

bool copyToClipboard(const Dib& d) {
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof d.head + d.head.biSizeImage);
    if (!memory) return false;
    BYTE* p = (BYTE*)GlobalLock(memory);
    memcpy(p, &d.head, sizeof d.head);
    memcpy(p + sizeof d.head, d.bits, d.head.biSizeImage);
    GlobalUnlock(memory);
    // Une autre application peut tenir le presse-papiers un court instant.
    for (int i = 0; i < 20; i++, Sleep(20)) {
        if (!OpenClipboard(wnd)) continue;
        EmptyClipboard();
        bool ok = SetClipboardData(CF_DIB, memory) != nullptr;
        CloseClipboard();
        if (!ok) GlobalFree(memory);
        return ok;
    }
    GlobalFree(memory);
    return false;
}

bool savePng(const Dib& d) {
    PWSTR folder = nullptr;
    HRESULT found = SHGetKnownFolderPath(FOLDERID_Screenshots, KF_FLAG_CREATE, nullptr, &folder);
    std::wstring path = SUCCEEDED(found) ? folder : L"";
    CoTaskMemFree(folder);
    if (path.empty()) return false;
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t name[64];
    swprintf_s(name, L"\\Capture d'écran %04d-%02d-%02d %02d%02d%02d.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    const CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
    return Bitmap((BITMAPINFO*)&d.head, d.bits).Save((path + name).c_str(), &png) == Ok;
}

void exportRegion() {
    Dib out = makeDib(region.right - region.left, region.bottom - region.top, 24);
    if (!out.bmp) { error(L"Pas assez de mémoire pour enregistrer la capture."); freeDib(out); return; }
    BitBlt(out.dc, 0, 0, out.w, out.h, shot.dc, region.left, region.top, SRCCOPY);
    {
        Graphics g(out.dc);
        g.TranslateTransform((float)-region.left, (float)-region.top);
        drawShapes(g);
    }
    GdiFlush();
    bool copied = copyToClipboard(out), saved = savePng(out);
    freeDib(out);
    if (!saved) error(copied ? L"Impossible d'enregistrer le fichier. L'image est dans le presse-papiers." : L"La capture n'a pu être ni enregistrée ni copiée.");
    else if (!copied) error(L"L'image est enregistrée, mais le presse-papiers est occupé.");
}

void closeCapture(bool keep) {
    if (!isOpen) return;
    isOpen = dragging = false;
    if (GetCapture() == wnd) ReleaseCapture();
    ShowWindow(wnd, SW_HIDE);
    if (keep) exportRegion();
    editing = false;
    shapes.clear();
    freeDib(shot); freeDib(dimmed); freeDib(back);
    GdiplusShutdown(gdiplus);
}

void openCapture() {
    if (isOpen) return;
    origin = { GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN) };
    int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    GdiplusStartupInput input;
    if (GdiplusStartup(&gdiplus, &input, nullptr) != Ok) { error(L"Impossible de démarrer la capture."); return; }
    shot = makeDib(w, h, 32); dimmed = makeDib(w, h, 32); back = makeDib(w, h, 32);
    HDC screen = GetDC(nullptr);
    bool ok = shot.bmp && dimmed.bmp && back.bmp && BitBlt(shot.dc, 0, 0, w, h, screen, origin.x, origin.y, SRCCOPY | CAPTUREBLT);
    ReleaseDC(nullptr, screen);
    isOpen = true;
    if (!ok) { closeCapture(false); error(L"Windows a refusé la capture de l'écran."); return; }
    GdiFlush();
    const DWORD* source = (DWORD*)shot.bits;
    DWORD* target = (DWORD*)dimmed.bits;
    for (int i = 0; i < w * h; i++) target[i] = (source[i] >> 1) & 0x7F7F7F;
    tool = ARROW;
    SetWindowPos(wnd, HWND_TOPMOST, origin.x, origin.y, w, h, SWP_SHOWWINDOW);
    // Sans cette entrée vide, Windows refuse souvent de donner le clavier à une fenêtre en arrière-plan.
    INPUT nudge = { INPUT_MOUSE };
    SendInput(1, &nudge, sizeof nudge);
    SetForegroundWindow(wnd);
}

int buttonAt(POINT p) {
    return editing && PtInRect(&bar, p) ? (p.x - bar.left) / (bar.bottom - bar.top) : -1;
}

void onKey(WPARAM key) {
    bool ctrl = GetKeyState(VK_CONTROL) < 0;
    if (key == VK_ESCAPE) closeCapture(false);
    else if (!editing || dragging) return;
    else if (key == VK_RETURN || (ctrl && (key == 'C' || key == 'S'))) closeCapture(true);
    else if (ctrl && key == 'Z') { if (!shapes.empty()) shapes.pop_back(); }
    else if (key == 'F') tool = ARROW;
    else if (key == 'R') tool = BOX;
    else if (key == 'L') tool = LINE;
    else if (key == 'N') tool = NUMBER;
    if (isOpen) InvalidateRect(wnd, nullptr, FALSE);
}

LRESULT CALLBACK windowProc(HWND h, UINT message, WPARAM wp, LPARAM lp) {
    POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
    switch (message) {
    case WM_CAPTURE: openCapture(); return 0;
    case WM_QUIT_APP: closeCapture(false); DestroyWindow(h); return 0;
    case WM_CLOSE: case WM_DISPLAYCHANGE: closeCapture(false); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (isOpen) paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_SETCURSOR: {
        POINT cursor;
        GetCursorPos(&cursor);
        ScreenToClient(h, &cursor);
        SetCursor(LoadCursor(nullptr, buttonAt(cursor) >= 0 ? IDC_HAND : IDC_CROSS));
        return TRUE;
    }
    case WM_KEYDOWN: if (isOpen) onKey(wp); return 0;
    case WM_RBUTTONDOWN: if (!editing) closeCapture(false); return 0;
    case WM_LBUTTONDOWN: {
        if (!isOpen) return 0;
        int button = buttonAt(p);
        if (button == DONE || button == CANCEL) { closeCapture(button == DONE); return 0; }
        if (button >= 0) tool = button;
        else { from = to = p; dragging = true; SetCapture(h); }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (dragging) { to = p; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_LBUTTONUP: {
        if (!dragging) return 0;
        dragging = false;
        ReleaseCapture();
        RECT r = normalized(from, p);
        int w = r.right - r.left, height = r.bottom - r.top;
        if (editing) { if (tool == NUMBER || max(w, height) > 4) shapes.push_back({ tool, from, p }); }
        else if (min(w, height) > 4) {
            RECT screen = { 0, 0, shot.w, shot.h };
            IntersectRect(&region, &r, &screen);
            editing = true;
            placeBar();
        }
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_CAPTURECHANGED:
        dragging = false;
        if (isOpen) InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    return DefWindowProcW(h, message, wp, lp);
}

LRESULT CALLBACK keyboardHook(int code, WPARAM wp, LPARAM lp) {
    static bool held;
    const KBDLLHOOKSTRUCT* key = (KBDLLHOOKSTRUCT*)lp;
    if (code == HC_ACTION && key->vkCode == 'S') {
        auto down = [](int k) { return GetAsyncKeyState(k) < 0; };
        bool pressed = wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN;
        if (!pressed && held) { held = false; return 1; }
        if (pressed && (held || ((down(VK_LWIN) || down(VK_RWIN)) && down(VK_SHIFT) && !down(VK_CONTROL) && !down(VK_MENU)))) {
            if (!held) {
                held = true;
                // Touche neutre : sinon relâcher Windows ouvrirait le menu Démarrer.
                INPUT neutral[2] = { { INPUT_KEYBOARD }, { INPUT_KEYBOARD } };
                neutral[0].ki.wVk = neutral[1].ki.wVk = 0xE8;
                neutral[1].ki.dwFlags = KEYEVENTF_KEYUP;
                SendInput(2, neutral, sizeof(INPUT));
                PostMessageW(wnd, WM_CAPTURE, 0, 0);
            }
            return 1;
        }
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

// Fil dédié : Windows retire sans prévenir un crochet clavier trop lent, or enregistrer un grand PNG prend du temps.
DWORD WINAPI hookThread(void*) {
    if (!SetWindowsHookExW(WH_KEYBOARD_LL, keyboardHook, GetModuleHandleW(nullptr), 0)) {
        error(L"Impossible de prendre le raccourci Win+Maj+S.");
        PostMessageW(wnd, WM_QUIT_APP, 0, 0);
        return 1;
    }
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {}
    return 0;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int) {
    if (wcsstr(arguments, L"/off")) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN_KEY, L"Fleche");
        if (HWND running = FindWindowW(CLASS_NAME, nullptr)) PostMessageW(running, WM_QUIT_APP, 0, 0);
        MessageBoxW(nullptr, L"Flèche est arrêté et ne se lancera plus au démarrage.\nWin+Maj+S rouvre l'outil de Windows.", NAME, MB_ICONINFORMATION);
        return 0;
    }

    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::wstring command = L"\"" + std::wstring(path, length) + L"\"";
    bool firstRun = RegGetValueW(HKEY_CURRENT_USER, RUN_KEY, L"Fleche", RRF_RT_REG_SZ, nullptr, nullptr, nullptr) != ERROR_SUCCESS;
    if (length < MAX_PATH)
        RegSetKeyValueW(HKEY_CURRENT_USER, RUN_KEY, L"Fleche", REG_SZ, command.c_str(), (DWORD)((command.size() + 1) * sizeof(wchar_t)));

    CreateMutexW(nullptr, FALSE, CLASS_NAME);
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = CLASS_NAME;
    RegisterClassW(&wc);
    wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, CLASS_NAME, NAME, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!wnd) return 1;
    CloseHandle(CreateThread(nullptr, 0, hookThread, nullptr, 0, nullptr));

    if (firstRun)
        MessageBoxW(nullptr, L"Flèche est actif et se lancera avec Windows.\n\nWin+Maj+S : capturer\nEntrée : enregistrer et copier\nÉchap : annuler", NAME, MB_ICONINFORMATION);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
