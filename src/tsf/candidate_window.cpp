#include "candidate_window.h"
#include <algorithm>

namespace {
const wchar_t kClass[] = L"BornoBlazeT.Candidate";
long g_windowCount = 0;
long g_fontLoaded = 0;

// Palette (same as the Qt version).
const COLORREF kInk = RGB(0x3A, 0x3F, 0x47);
const COLORREF kPopupBg = RGB(0xFF, 0xF8, 0xE8);
const COLORREF kFrame = RGB(0xE6, 0xDB, 0xBE);
const COLORREF kSelFill = RGB(0xF8, 0xD3, 0xCE);
const COLORREF kAccent = RGB(0xEC, 0x5F, 0x4A);
const COLORREF kRaw = RGB(0x80, 0x86, 0x90);
const int kMaxRows = 9;

void LoadEmbeddedFont() {
    if (InterlockedCompareExchange(&g_fontLoaded, 1, 0) != 0) return;
    HRSRC r = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDR_FONT), RT_RCDATA);
    if (!r) return;
    HGLOBAL g = LoadResource(g_hInst, r);
    void* p = g ? LockResource(g) : nullptr;
    if (!p) return;
    DWORD n = 0;
    AddFontMemResourceEx(p, SizeofResource(g_hInst, r), nullptr, &n);   // process-private
}

HFONT MakeFont(const wchar_t* face, int px) {
    return CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, face);
}
} // namespace

bool CandidateWindow::Create() {
    if (hwnd_) return true;
    LoadEmbeddedFont();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClass;
    RegisterClassExW(&wc);   // fails harmlessly if it already exists in this process
    hwnd_ = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, kClass, L"",
                            WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, g_hInst, this);
    if (hwnd_) InterlockedIncrement(&g_windowCount);
    return hwnd_ != nullptr;
}

void CandidateWindow::Destroy() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        if (InterlockedDecrement(&g_windowCount) == 0) UnregisterClassW(kClass, g_hInst);
    }
}

void CandidateWindow::Hide() {
    if (hwnd_) ShowWindow(hwnd_, SW_HIDE);
}

void CandidateWindow::Layout() {
    HDC dc = GetDC(hwnd_);
    dpi_ = GetDeviceCaps(dc, LOGPIXELSY);
    const int px = MulDiv(22, dpi_, 96);
    HFONT bn = MakeFont(L"Kalpurush", px);
    HFONT en = MakeFont(L"Segoe UI", MulDiv(16, dpi_, 96));
    int maxW = 0;
    rowH_ = MulDiv(36, dpi_, 96);
    for (size_t i = 0; i < items_.size(); ++i) {
        HGDIOBJ old = SelectObject(dc, i == 0 ? en : bn);
        SIZE sz{};
        GetTextExtentPoint32W(dc, reinterpret_cast<const wchar_t*>(items_[i].c_str()),
                              static_cast<int>(items_[i].size()), &sz);
        SelectObject(dc, old);
        maxW = std::max<int>(maxW, sz.cx);
    }
    DeleteObject(bn);
    DeleteObject(en);
    ReleaseDC(hwnd_, dc);
    visible_ = std::min<int>(kMaxRows, static_cast<int>(items_.size()));
    width_ = std::max(MulDiv(130, dpi_, 96), maxW + MulDiv(34, dpi_, 96));
    height_ = visible_ * rowH_ + MulDiv(8, dpi_, 96);
    // keep the selected row inside the visible window
    if (sel_ < first_) first_ = sel_;
    if (sel_ >= first_ + visible_) first_ = sel_ - visible_ + 1;
    first_ = std::max(0, std::min<int>(first_, static_cast<int>(items_.size()) - visible_));
}

void CandidateWindow::Update(const std::vector<std::u16string>& items, int sel, const RECT* anchor) {
    if (items.empty()) { Hide(); return; }
    if (!Create()) return;
    items_ = items;
    sel_ = sel;
    Layout();

    RECT a{};
    bool have = anchor && !(anchor->left == 0 && anchor->right == 0 && anchor->top == 0 && anchor->bottom == 0);
    if (have) {
        a = *anchor;
    } else {
        GUITHREADINFO gi{sizeof(gi)};
        if (GetGUIThreadInfo(0, &gi) && gi.hwndCaret) {
            POINT p{gi.rcCaret.left, gi.rcCaret.bottom};
            ClientToScreen(gi.hwndCaret, &p);
            a = {p.x, p.y - MulDiv(20, dpi_, 96), p.x, p.y};
            have = true;
        } else {
            POINT p{};
            GetCursorPos(&p);
            a = {p.x, p.y, p.x, p.y + MulDiv(20, dpi_, 96)};
        }
    }
    int x = a.left, y = a.bottom + MulDiv(4, dpi_, 96);
    HMONITOR mon = MonitorFromRect(&a, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if (GetMonitorInfoW(mon, &mi)) {
        if (x + width_ > mi.rcWork.right) x = mi.rcWork.right - width_;
        if (x < mi.rcWork.left) x = mi.rcWork.left;
        if (y + height_ > mi.rcWork.bottom) y = a.top - height_ - MulDiv(4, dpi_, 96);  // flip above
        if (y < mi.rcWork.top) y = mi.rcWork.top;
    }
    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, width_, height_, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, FALSE);
    UpdateWindow(hwnd_);
}

void CandidateWindow::Paint(HDC wdc) {
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    HDC dc = CreateCompatibleDC(wdc);
    HBITMAP bmp = CreateCompatibleBitmap(wdc, rc.right, rc.bottom);
    HGDIOBJ oldBmp = SelectObject(dc, bmp);

    HBRUSH bg = CreateSolidBrush(kPopupBg);
    FillRect(dc, &rc, bg);
    DeleteObject(bg);
    HBRUSH fr = CreateSolidBrush(kFrame);
    FrameRect(dc, &rc, fr);
    DeleteObject(fr);

    HFONT bn = MakeFont(L"Kalpurush", MulDiv(22, dpi_, 96));
    HFONT en = MakeFont(L"Segoe UI", MulDiv(16, dpi_, 96));
    SetBkMode(dc, TRANSPARENT);
    const int pad = MulDiv(4, dpi_, 96);
    for (int row = 0; row < visible_; ++row) {
        const int idx = first_ + row;
        RECT r{pad, pad + row * rowH_, rc.right - pad, pad + (row + 1) * rowH_};
        if (idx == sel_) {
            HBRUSH sf = CreateSolidBrush(kSelFill);
            FillRect(dc, &r, sf);
            DeleteObject(sf);
            RECT bar{r.left, r.top, r.left + MulDiv(4, dpi_, 96), r.bottom};
            HBRUSH ac = CreateSolidBrush(kAccent);
            FillRect(dc, &bar, ac);
            DeleteObject(ac);
        }
        RECT t = r;
        t.left += MulDiv(14, dpi_, 96);
        HGDIOBJ old = SelectObject(dc, idx == 0 ? en : bn);
        SetTextColor(dc, idx == 0 ? kRaw : kInk);
        DrawTextW(dc, reinterpret_cast<const wchar_t*>(items_[idx].c_str()),
                  static_cast<int>(items_[idx].size()), &t,
                  DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        SelectObject(dc, old);
    }
    DeleteObject(bn);
    DeleteObject(en);

    BitBlt(wdc, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
    SelectObject(dc, oldBmp);
    DeleteObject(bmp);
    DeleteDC(dc);
}

LRESULT CALLBACK CandidateWindow::WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
    }
    auto* self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        if (self) self->Paint(dc);
        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}
