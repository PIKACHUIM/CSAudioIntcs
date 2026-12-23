/*
 * jinlontray.cpp - Native Win32 System Tray + Modern Dark Flyout UI for Jinlon Windows Audio
 * Zero external dependencies, single-instance, HiDPI-aware, live-updates HKLM\SOFTWARE\JinlonAudio
 * so jinlonapo.dll switches Speaker profiles and Master Trim instantly with zero restart.
 */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <cmath>
#include <cstdint>
#include <cstdio>

#define WM_TRAYICON (WM_APP + 1)
#define TRAY_UID    1001

static const wchar_t* kProfileTitle[4] = {
    L"B&O Stock",
    L"B&O + Bass",
    L"Movie / Voice",
    L"Flat"
};

static const wchar_t* kProfileSub[4] = {
    L"ChromeOS 1:1 factory tuning",
    L"Sub-bass harmonics & warmth",
    L"Dialogue boost & night DRC",
    L"Bypass APO (150 Hz HPF only)"
};

// Modern dark-mode palette (Nordic charcoal + warm champagne gold)
static constexpr COLORREF kColBg        = RGB(26, 27, 30);
static constexpr COLORREF kColCard      = RGB(36, 38, 43);
static constexpr COLORREF kColCardHover = RGB(46, 49, 56);
static constexpr COLORREF kColCardAct   = RGB(45, 43, 38);
static constexpr COLORREF kColBorder    = RGB(54, 57, 64);
static constexpr COLORREF kColGold      = RGB(235, 195, 125);
static constexpr COLORREF kColText      = RGB(242, 244, 248);
static constexpr COLORREF kColSubText   = RGB(150, 155, 165);
static constexpr COLORREF kColTrackBg   = RGB(58, 61, 68);

static NOTIFYICONDATAW g_nid = {};
static HICON g_icon = nullptr;
static HWND g_trayHwnd = nullptr;
static HWND g_flyoutHwnd = nullptr;

static int g_profile = 0;
static int g_trimTenths = 0; // -60..+30
static bool g_micNs = true;
static int g_hoverIdx = -1;  // 0..3 = profiles, 9=micNs, 10=mmsys, 11=autostart, 12=exit
static bool g_draggingSlider = false;
static bool g_trackingMouse = false;

static HFONT g_fTitle = nullptr;
static HFONT g_fHeaderSub = nullptr;
static HFONT g_fItem = nullptr;
static HFONT g_fSub = nullptr;
static HFONT g_fBtn = nullptr;

static const int kFlyW = 300;
static const int kFlyH = 424;

static RECT g_rcProf[4];
static RECT g_rcSlider;
static RECT g_rcMicNs;
static RECT g_rcBtnMmsys;
static RECT g_rcBtnAuto;
static RECT g_rcBtnExit;

static void ComputeLayout() {
    int pad = 14;
    int y = 58;
    for (int i = 0; i < 4; i++) {
        g_rcProf[i] = { pad, y, kFlyW - pad, y + 48 };
        y += 54;
    }
    g_rcSlider = { pad + 6, y + 32, kFlyW - pad - 6, y + 58 };
    g_rcMicNs  = { pad, y + 66, kFlyW - pad, y + 98 };
    int fy = kFlyH - 42;
    g_rcBtnMmsys = { pad, fy, pad + 98, fy + 28 };
    g_rcBtnAuto  = { pad + 104, fy, pad + 206, fy + 28 };
    g_rcBtnExit  = { kFlyW - pad - 58, fy, kFlyW - pad, fy + 28 };
}

static void LoadConfig() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\JinlonAudio", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD val = 0, cb = sizeof(val), type = 0;
        if (RegQueryValueExW(hKey, L"Profile", nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) == ERROR_SUCCESS &&
            type == REG_DWORD && val <= 3) {
            g_profile = static_cast<int>(val);
        }
        cb = sizeof(val);
        if (RegQueryValueExW(hKey, L"TrimDbTenths", nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) == ERROR_SUCCESS &&
            type == REG_DWORD) {
            int t = static_cast<int32_t>(val);
            if (t < -60) t = -60;
            if (t > 30) t = 30;
            g_trimTenths = t;
        }
        cb = sizeof(val);
        if (RegQueryValueExW(hKey, L"MicNsEnabled", nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) == ERROR_SUCCESS &&
            type == REG_DWORD) {
            g_micNs = (val != 0);
        }
        RegCloseKey(hKey);
    }
}

static void UpdateTrayTooltip() {
    swprintf_s(g_nid.szTip, L"Jinlon Audio: %s (%+.1f dB)",
        kProfileTitle[g_profile], static_cast<double>(g_trimTenths) * 0.1);
    g_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

static bool SaveConfig(HWND hwnd) {
    HKEY hKey = nullptr;
    LONG rc = RegCreateKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\JinlonAudio", 0, nullptr,
        0, KEY_SET_VALUE, nullptr, &hKey, nullptr);
    if (rc != ERROR_SUCCESS) {
        MessageBoxW(hwnd,
            L"Could not write to HKLM\\SOFTWARE\\JinlonAudio.\n"
            L"Re-run 4-install-audio.ps1 as Administrator once to unlock non-admin switching.",
            L"Jinlon Audio", MB_OK | MB_ICONWARNING);
        return false;
    }
    DWORD p = static_cast<DWORD>(g_profile);
    DWORD t = static_cast<DWORD>(static_cast<int32_t>(g_trimTenths));
    DWORD m = g_micNs ? 1u : 0u;
    RegSetValueExW(hKey, L"Profile", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&p), sizeof(p));
    RegSetValueExW(hKey, L"TrimDbTenths", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&t), sizeof(t));
    RegSetValueExW(hKey, L"MicNsEnabled", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&m), sizeof(m));
    RegCloseKey(hKey);
    UpdateTrayTooltip();
    return true;
}

static bool IsAutoStartEnabled() {
    HKEY hKey = nullptr;
    bool enabled = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0, cb = 0;
        if (RegQueryValueExW(hKey, L"JinlonAudioTray", nullptr, &type, nullptr, &cb) == ERROR_SUCCESS && cb > 0) {
            enabled = true;
        }
        RegCloseKey(hKey);
    }
    return enabled;
}

static void ToggleAutoStart() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE | KEY_READ, &hKey) != ERROR_SUCCESS) {
        return;
    }
    if (IsAutoStartEnabled()) {
        RegDeleteValueW(hKey, L"JinlonAudioTray");
    } else {
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        wchar_t cmd[MAX_PATH + 4] = {};
        swprintf_s(cmd, L"\"%s\"", exePath);
        RegSetValueExW(hKey, L"JinlonAudioTray", 0, REG_SZ,
            reinterpret_cast<const BYTE*>(cmd), static_cast<DWORD>((wcslen(cmd) + 1) * sizeof(wchar_t)));
    }
    RegCloseKey(hKey);
}

static void FillRoundRect(HDC hdc, const RECT& r, int rad, COLORREF fill, COLORREF border) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBr = SelectObject(hdc, br);
    HGDIOBJ oldPen = SelectObject(hdc, pen);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(br);
    DeleteObject(pen);
}

static void PaintFlyout(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC screenDC = BeginPaint(hwnd, &ps);

    // Double-buffered paint for zero flicker
    HDC hdc = CreateCompatibleDC(screenDC);
    HBITMAP hbm = CreateCompatibleBitmap(screenDC, kFlyW, kFlyH);
    HGDIOBJ oldBm = SelectObject(hdc, hbm);

    SetBkMode(hdc, TRANSPARENT);

    // Panel background + subtle border
    RECT rcAll = { 0, 0, kFlyW, kFlyH };
    FillRoundRect(hdc, rcAll, 14, kColBg, kColBorder);

    // Header
    SelectObject(hdc, g_fTitle);
    SetTextColor(hdc, kColText);
    RECT rcHdr = { 16, 13, kFlyW - 16, 34 };
    DrawTextW(hdc, L"JINLON AUDIO", -1, &rcHdr, DT_LEFT | DT_SINGLELINE);

    SelectObject(hdc, g_fHeaderSub);
    SetTextColor(hdc, kColGold);
    RECT rcHSub = { 16, 34, kFlyW - 16, 50 };
    DrawTextW(hdc, L"3-Band DRC  \x2022  ChromeOS B&O Engine", -1, &rcHSub, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    // 4 Profile cards
    for (int i = 0; i < 4; i++) {
        bool active = (g_profile == i);
        bool hover = (g_hoverIdx == i);
        COLORREF fill = active ? kColCardAct : (hover ? kColCardHover : kColCard);
        COLORREF border = active ? kColGold : (hover ? RGB(78, 82, 92) : RGB(44, 46, 52));
        FillRoundRect(hdc, g_rcProf[i], 10, fill, border);

        // Left accent bar when active
        if (active) {
            RECT bar = { g_rcProf[i].left + 6, g_rcProf[i].top + 11, g_rcProf[i].left + 10, g_rcProf[i].bottom - 11 };
            FillRoundRect(hdc, bar, 4, kColGold, kColGold);
        }

        int tx = g_rcProf[i].left + 18;
        SelectObject(hdc, g_fItem);
        SetTextColor(hdc, active ? kColGold : kColText);
        RECT rt = { tx, g_rcProf[i].top + 7, g_rcProf[i].right - 28, g_rcProf[i].top + 25 };
        DrawTextW(hdc, kProfileTitle[i], -1, &rt, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

        SelectObject(hdc, g_fSub);
        SetTextColor(hdc, kColSubText);
        RECT rs = { tx, g_rcProf[i].top + 26, g_rcProf[i].right - 12, g_rcProf[i].bottom - 5 };
        DrawTextW(hdc, kProfileSub[i], -1, &rs, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

        // Active indicator dot on right
        if (active) {
            HBRUSH dotBr = CreateSolidBrush(kColGold);
            HPEN dotPen = CreatePen(PS_SOLID, 1, kColGold);
            HGDIOBJ ob = SelectObject(hdc, dotBr), op = SelectObject(hdc, dotPen);
            int cx = g_rcProf[i].right - 16;
            int cy = (g_rcProf[i].top + g_rcProf[i].bottom) / 2;
            Ellipse(hdc, cx - 4, cy - 4, cx + 4, cy + 4);
            SelectObject(hdc, ob); SelectObject(hdc, op);
            DeleteObject(dotBr); DeleteObject(dotPen);
        }
    }

    // Master Volume Trim label + value
    int sy = g_rcSlider.top - 22;
    SelectObject(hdc, g_fItem);
    SetTextColor(hdc, kColText);
    RECT rTrimL = { 16, sy, 180, sy + 18 };
    DrawTextW(hdc, L"Master Trim", -1, &rTrimL, DT_LEFT | DT_SINGLELINE);

    wchar_t trimBuf[32];
    swprintf_s(trimBuf, L"%+.1f dB", static_cast<double>(g_trimTenths) * 0.1);
    SetTextColor(hdc, kColGold);
    RECT rTrimR = { 180, sy, kFlyW - 16, sy + 18 };
    DrawTextW(hdc, trimBuf, -1, &rTrimR, DT_RIGHT | DT_SINGLELINE);

    // Custom sleek slider
    int cy = (g_rcSlider.top + g_rcSlider.bottom) / 2;
    int sx0 = g_rcSlider.left;
    int sx1 = g_rcSlider.right;
    float frac = static_cast<float>(g_trimTenths - (-60)) / 90.0f;
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    int knobX = sx0 + static_cast<int>(frac * (sx1 - sx0) + 0.5f);

    RECT rTrack = { sx0, cy - 2, sx1, cy + 2 };
    FillRoundRect(hdc, rTrack, 4, kColTrackBg, kColTrackBg);

    if (knobX > sx0) {
        RECT rFill = { sx0, cy - 2, knobX, cy + 2 };
        FillRoundRect(hdc, rFill, 4, kColGold, kColGold);
    }

    // 0 dB factory tick mark
    int zeroX = sx0 + static_cast<int>((60.0f / 90.0f) * (sx1 - sx0) + 0.5f);
    HPEN tickPen = CreatePen(PS_SOLID, 1, kColSubText);
    HGDIOBJ op0 = SelectObject(hdc, tickPen);
    MoveToEx(hdc, zeroX, cy + 6, nullptr);
    LineTo(hdc, zeroX, cy + 10);
    SelectObject(hdc, op0);
    DeleteObject(tickPen);

    // Slider knob
    HBRUSH kBr = CreateSolidBrush(kColText);
    HPEN kPen = CreatePen(PS_SOLID, 2, kColGold);
    HGDIOBJ ob1 = SelectObject(hdc, kBr), op1 = SelectObject(hdc, kPen);
    Ellipse(hdc, knobX - 7, cy - 7, knobX + 7, cy + 7);
    SelectObject(hdc, ob1); SelectObject(hdc, op1);
    DeleteObject(kBr); DeleteObject(kPen);

    // Footer buttons
    auto drawBtn = [&](const RECT& r, const wchar_t* label, int idx, bool lit) {
        bool hov = (g_hoverIdx == idx);
        COLORREF fill = lit ? kColCardAct : (hov ? kColCardHover : kColCard);
        COLORREF bdr  = lit ? kColGold : (hov ? RGB(80, 84, 94) : RGB(46, 48, 54));
        FillRoundRect(hdc, r, 8, fill, bdr);
        SelectObject(hdc, g_fBtn);
        SetTextColor(hdc, lit ? kColGold : kColText);
        RECT tr = r;
        DrawTextW(hdc, label, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    };

    bool autoOn = IsAutoStartEnabled();
    drawBtn(g_rcMicNs,    g_micNs ? L"Mic Noise Suppression: ON" : L"Mic Noise Suppression: OFF", 9, g_micNs);
    drawBtn(g_rcBtnMmsys, L"Sound Panel", 10, false);
    drawBtn(g_rcBtnAuto,  autoOn ? L"Autostart: ON" : L"Autostart: OFF", 11, autoOn);
    drawBtn(g_rcBtnExit,  L"Exit", 12, false);

    BitBlt(screenDC, 0, 0, kFlyW, kFlyH, hdc, 0, 0, SRCCOPY);
    SelectObject(hdc, oldBm);
    DeleteObject(hbm);
    DeleteDC(hdc);
    EndPaint(hwnd, &ps);
}

static void UpdateSliderFromX(HWND hwnd, int x) {
    int sx0 = g_rcSlider.left;
    int sx1 = g_rcSlider.right;
    float frac = static_cast<float>(x - sx0) / static_cast<float>(sx1 - sx0);
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    // Snap to 0.5 dB steps (-60..+30 in steps of 5)
    int raw = -60 + static_cast<int>(frac * 90.0f + 0.5f);
    int snapped = static_cast<int>(roundf(raw / 5.0f)) * 5;
    if (snapped < -60) snapped = -60;
    if (snapped > 30) snapped = 30;
    if (snapped != g_trimTenths) {
        g_trimTenths = snapped;
        SaveConfig(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

static int HitTestFlyout(POINT pt) {
    for (int i = 0; i < 4; i++) {
        if (PtInRect(&g_rcProf[i], pt)) return i;
    }
    if (PtInRect(&g_rcMicNs, pt))    return 9;
    if (PtInRect(&g_rcBtnMmsys, pt)) return 10;
    if (PtInRect(&g_rcBtnAuto, pt))  return 11;
    if (PtInRect(&g_rcBtnExit, pt))  return 12;
    return -1;
}

static LRESULT CALLBACK FlyoutProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT:
        PaintFlyout(hwnd);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_MOUSEMOVE: {
        POINT pt = { static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)) };
        if (g_draggingSlider) {
            UpdateSliderFromX(hwnd, pt.x);
            return 0;
        }
        if (!g_trackingMouse) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            g_trackingMouse = true;
        }
        int hit = HitTestFlyout(pt);
        if (hit != g_hoverIdx) {
            g_hoverIdx = hit;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }

    case WM_MOUSELEAVE:
        g_trackingMouse = false;
        if (g_hoverIdx != -1) {
            g_hoverIdx = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_LBUTTONDOWN: {
        POINT pt = { static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp)) };
        if (PtInRect(&g_rcSlider, pt)) {
            g_draggingSlider = true;
            SetCapture(hwnd);
            UpdateSliderFromX(hwnd, pt.x);
            return 0;
        }
        int hit = HitTestFlyout(pt);
        if (hit >= 0 && hit <= 3) {
            g_profile = hit;
            SaveConfig(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == 9) {
            g_micNs = !g_micNs;
            SaveConfig(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == 10) {
            ShowWindow(hwnd, SW_HIDE);
            ShellExecuteW(nullptr, L"open", L"control.exe", L"mmsys.cpl sounds", nullptr, SW_SHOWNORMAL);
        } else if (hit == 11) {
            ToggleAutoStart();
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (hit == 12) {
            ShowWindow(hwnd, SW_HIDE);
            DestroyWindow(g_trayHwnd);
        }
        return 0;
    }

    case WM_LBUTTONUP:
        if (g_draggingSlider) {
            g_draggingSlider = false;
            ReleaseCapture();
        }
        return 0;

    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) ShowWindow(hwnd, SW_HIDE);
        return 0;

    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !g_draggingSlider) {
            ShowWindow(hwnd, SW_HIDE);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ToggleFlyout() {
    if (IsWindowVisible(g_flyoutHwnd)) {
        ShowWindow(g_flyoutHwnd, SW_HIDE);
        return;
    }
    LoadConfig();
    g_hoverIdx = -1;

    // Position cleanly above the taskbar near the cursor / right edge of work area
    POINT pt = {};
    GetCursorPos(&pt);
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof(mi) };
    GetMonitorInfoW(hMon, &mi);

    int x = pt.x - kFlyW / 2;
    if (x + kFlyW > mi.rcWork.right - 10) x = mi.rcWork.right - kFlyW - 10;
    if (x < mi.rcWork.left + 10) x = mi.rcWork.left + 10;
    int y = mi.rcWork.bottom - kFlyH - 10;
    if (y < mi.rcWork.top + 10) y = mi.rcWork.top + 10;

    SetWindowPos(g_flyoutHwnd, HWND_TOPMOST, x, y, kFlyW, kFlyH, SWP_SHOWWINDOW);
    SetForegroundWindow(g_flyoutHwnd);
    InvalidateRect(g_flyoutHwnd, nullptr, FALSE);
}

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_TRAYICON:
        if (lp == WM_LBUTTONUP || lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            ToggleFlyout();
        }
        return 0;

    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        if (g_flyoutHwnd) DestroyWindow(g_flyoutHwnd);
        if (g_icon) DestroyIcon(g_icon);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static HICON CreateMinimalistAudioIcon() {
    const int W = 32, H = 32;
    BITMAPV5HEADER bi = {};
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = W;
    bi.bV5Height = -H;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask  = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    uint32_t* px = nullptr;
    HDC hdc = GetDC(nullptr);
    HBITMAP hColor = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS,
        reinterpret_cast<void**>(&px), nullptr, 0);
    HBITMAP hMask = CreateBitmap(W, H, 1, 1, nullptr);
    ReleaseDC(nullptr, hdc);
    if (!hColor || !px || !hMask) {
        if (hColor) DeleteObject(hColor);
        if (hMask) DeleteObject(hMask);
        return LoadIconW(nullptr, IDI_APPLICATION);
    }

    auto insidePill = [](float x, float y, float cx, float halfW, float halfH) -> bool {
        float dx = fabsf(x - cx);
        float dy = fabsf(y);
        if (dx > halfW || dy > halfH) return false;
        float capY = halfH - halfW;
        if (dy <= capY) return true;
        float cy = dy - capY;
        return (dx * dx + cy * cy) <= (halfW * halfW);
    };

    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float cov = 0.0f, accentCov = 0.0f;
            for (int sy = 0; sy < 4; sy++) {
                for (int sx = 0; sx < 4; sx++) {
                    float fx = (x + (sx + 0.5f) * 0.25f) - 16.0f;
                    float fy = (y + (sy + 0.5f) * 0.25f) - 16.0f;
                    float r = sqrtf(fx * fx + fy * fy);
                    bool inRing  = (r >= 12.2f && r <= 14.6f);
                    bool inLeft  = insidePill(fx, fy, -5.2f, 1.55f, 4.6f);
                    bool inMid   = insidePill(fx, fy,  0.0f, 1.55f, 7.6f);
                    bool inRight = insidePill(fx, fy,  5.2f, 1.55f, 5.4f);
                    if (inRing || inLeft || inRight) cov += 1.0f;
                    else if (inMid) { cov += 1.0f; accentCov += 1.0f; }
                }
            }
            cov /= 16.0f;
            accentCov /= 16.0f;
            if (cov > 0.0f) {
                float t = accentCov / cov;
                uint8_t R = static_cast<uint8_t>(242.0f * (1.0f - t) + 235.0f * t);
                uint8_t G = static_cast<uint8_t>(244.0f * (1.0f - t) + 195.0f * t);
                uint8_t B = static_cast<uint8_t>(248.0f * (1.0f - t) + 125.0f * t);
                uint8_t A = static_cast<uint8_t>(cov * 255.0f + 0.5f);
                px[y * W + x] = (static_cast<uint32_t>(A) << 24) |
                                (static_cast<uint32_t>(R) << 16) |
                                (static_cast<uint32_t>(G) << 8)  |
                                 static_cast<uint32_t>(B);
            } else {
                px[y * W + x] = 0;
            }
        }
    }

    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = hMask;
    ii.hbmColor = hColor;
    HICON hIcon = CreateIconIndirect(&ii);
    DeleteObject(hColor);
    DeleteObject(hMask);
    return hIcon ? hIcon : LoadIconW(nullptr, IDI_APPLICATION);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessDPIAware();

    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\JinlonAudioTraySingleInstance");
    if (!hMutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    ComputeLayout();
    g_fTitle     = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fHeaderSub = CreateFontW(-12, 0, 0, 0, FW_NORMAL,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fItem      = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fSub       = CreateFontW(-12, 0, 0, 0, FW_NORMAL,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fBtn       = CreateFontW(-12, 0, 0, 0, FW_MEDIUM,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

    WNDCLASSEXW wcTray = {};
    wcTray.cbSize = sizeof(wcTray);
    wcTray.lpfnWndProc = TrayWndProc;
    wcTray.hInstance = hInst;
    wcTray.lpszClassName = L"JinlonAudioTrayWnd";
    RegisterClassExW(&wcTray);

    WNDCLASSEXW wcFly = {};
    wcFly.cbSize = sizeof(wcFly);
    wcFly.style = CS_DROPSHADOW;
    wcFly.lpfnWndProc = FlyoutProc;
    wcFly.hInstance = hInst;
    wcFly.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcFly.lpszClassName = L"JinlonAudioFlyoutWnd";
    RegisterClassExW(&wcFly);

    g_trayHwnd = CreateWindowExW(0, wcTray.lpszClassName, L"Jinlon Audio", 0,
        0, 0, 0, 0, HWND_MESSAGE, nullptr, hInst, nullptr);

    g_flyoutHwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, wcFly.lpszClassName, L"Jinlon Audio",
        WS_POPUP, 0, 0, kFlyW, kFlyH, nullptr, nullptr, hInst, nullptr);

    HRGN rgn = CreateRoundRectRgn(0, 0, kFlyW + 1, kFlyH + 1, 14, 14);
    SetWindowRgn(g_flyoutHwnd, rgn, TRUE);

    g_icon = CreateMinimalistAudioIcon();

    LoadConfig();
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_trayHwnd;
    g_nid.uID = TRAY_UID;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_icon;
    swprintf_s(g_nid.szTip, L"Jinlon Audio: %s (%+.1f dB)",
        kProfileTitle[g_profile], static_cast<double>(g_trimTenths) * 0.1);
    Shell_NotifyIconW(NIM_ADD, &g_nid);

    MSG m = {};
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }

    DeleteObject(g_fTitle);
    DeleteObject(g_fHeaderSub);
    DeleteObject(g_fItem);
    DeleteObject(g_fSub);
    DeleteObject(g_fBtn);
    CloseHandle(hMutex);
    return 0;
}
