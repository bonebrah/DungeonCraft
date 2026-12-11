// Dungeon Craft player display, GPL-2.0-or-later.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
#include "PlayerDisplay.h"
#include "resource.h"

// Configured by the active design in Shared/Globals.cpp. This Win32 module
// only needs the current dimensions and the resource section of the player EXE.
extern int SCREEN_WIDTH;
extern int SCREEN_HEIGHT;

namespace
{
  // A single versioned record keeps window placement and mode changes together.
  struct Preferences
  {
    DWORD version, scale, smooth, borderless, maximized;
    RECT normal;
  };
  // Values 0 (automatic fit) and 1..4 are already stored in player profiles.
  const DWORD largestWholeScale = 5;
  Preferences prefs = {1, largestWholeScale};
  const char settingsKey[] = "Software\\Dungeon Craft\\Player\\Display";
  bool started = false, changing = false, fullscreen = false;
  HMENU displayMenu = NULL;

  void Load()
  {
    Preferences saved;
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, settingsKey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
      return;
    DWORD size = sizeof(saved), type;
    LONG result = RegQueryValueExA(key, "Preferences", NULL, &type, (BYTE*)&saved, &size);
    RegCloseKey(key);
    if (result == ERROR_SUCCESS && type == REG_BINARY && size == sizeof(saved) &&
        saved.version == 1 && saved.scale <= largestWholeScale && saved.smooth <= 1 &&
        saved.borderless <= 1 && saved.maximized <= 1)
      prefs = saved;
  }

  void Save()
  {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, settingsKey, 0, NULL, 0, KEY_SET_VALUE,
                        NULL, &key, NULL) == ERROR_SUCCESS)
    {
      RegSetValueExA(key, "Preferences", 0, REG_BINARY, (const BYTE*)&prefs, sizeof(prefs));
      RegCloseKey(key);
    }
  }

  MONITORINFO Monitor(HWND window, const RECT *preferred = NULL)
  {
    MONITORINFO info = {sizeof(info)};
    HMONITOR monitor = preferred && !IsRectEmpty(preferred)
      ? MonitorFromRect(preferred, MONITOR_DEFAULTTONEAREST)
      : MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    GetMonitorInfo(monitor, &info);
    return info;
  }

  RECT Viewport(int w, int h, int logicalWidth, int logicalHeight, DWORD scale)
  {
    RECT rect = {};
    if (w <= 0 || h <= 0 || logicalWidth <= 0 || logicalHeight <= 0) return rect;
    int width, height;
    int multiple = std::min(w / logicalWidth, h / logicalHeight);
    if (scale != largestWholeScale) multiple = std::min(multiple, (int)scale);
    if (multiple > 0)
    {
      width = logicalWidth * multiple;
      height = logicalHeight * multiple;
    }
    else if ((LONGLONG)w * logicalHeight <= (LONGLONG)h * logicalWidth)
    {
      width = w;
      height = std::max(1, MulDiv(w, logicalHeight, logicalWidth));
    }
    else
    {
      height = h;
      width = std::max(1, MulDiv(h, logicalWidth, logicalHeight));
    }
    rect.left = (w - width) / 2;
    rect.top = (h - height) / 2;
    rect.right = rect.left + width;
    rect.bottom = rect.top + height;
    return rect;
  }

  RECT WindowRect(HWND window, const RECT &work, bool resetSize)
  {
    const int workW = work.right - work.left, workH = work.bottom - work.top;
    RECT r = prefs.normal;
    if (resetSize || IsRectEmpty(&r))
    {
      RECT frame = {};
      HMODULE user = GetModuleHandleA("user32");
      typedef UINT (WINAPI *GetDpi)(HWND);
      typedef BOOL (WINAPI *Adjust)(LPRECT, DWORD, BOOL, DWORD, UINT);
      GetDpi dpi = (GetDpi)GetProcAddress(user, "GetDpiForWindow");
      Adjust adjust = (Adjust)GetProcAddress(user, "AdjustWindowRectExForDpi");
      const DWORD style = WS_OVERLAPPEDWINDOW;
      if (!dpi || !adjust || !adjust(&frame, style, TRUE, 0, dpi(window)))
        AdjustWindowRectEx(&frame, style, TRUE, 0);
      int frameW = frame.right - frame.left, frameH = frame.bottom - frame.top;
      RECT content = Viewport(workW - frameW, workH - frameH, SCREEN_WIDTH, SCREEN_HEIGHT, prefs.scale);
      int w = content.right - content.left + frameW, h = content.bottom - content.top + frameH;
      r.left = work.left + (workW - w) / 2;
      r.top = work.top + (workH - h) / 2;
      r.right = r.left + w;
      r.bottom = r.top + h;
    }
    // A monitor may have been removed, rotated or resized since the last run.
    int w = (int)std::min((LONGLONG)workW, std::max(200LL, (LONGLONG)r.right - r.left));
    int h = (int)std::min((LONGLONG)workH, std::max(160LL, (LONGLONG)r.bottom - r.top));
    r.left = std::max(work.left, std::min(r.left, work.right - w));
    r.top = std::max(work.top, std::min(r.top, work.bottom - h));
    r.right = r.left + w;
    r.bottom = r.top + h;
    return r;
  }

  void Apply(HWND window, bool first, bool resetSize)
  {
    changing = true;
    MONITORINFO monitor = Monitor(window, first ? &prefs.normal : NULL);
    if (IsZoomed(window)) ShowWindow(window, SW_RESTORE);
    DWORD style = GetWindowLong(window, GWL_STYLE);
    style &= ~(WS_OVERLAPPEDWINDOW | WS_POPUP | WS_MAXIMIZE | WS_MINIMIZE);
    SetWindowLong(window, GWL_STYLE, style | (fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW));
    SetMenu(window, fullscreen ? NULL : displayMenu);
    RECT r = fullscreen ? monitor.rcMonitor : WindowRect(window, monitor.rcWork, resetSize);
    SetWindowPos(window, NULL, r.left, r.top, r.right-r.left, r.bottom-r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    if (!fullscreen)
    {
      prefs.normal = r;
      if (prefs.maximized) ShowWindow(window, SW_MAXIMIZE);
    }
    DrawMenuBar(window);
    InvalidateRect(window, NULL, FALSE);
    changing = false;
  }

  INT_PTR CALLBACK SettingsProc(HWND dialog, UINT message, WPARAM wp, LPARAM)
  {
    if (message == WM_INITDIALOG)
    {
      static LPCSTR scales[] = {"Automatic fit", "1x", "2x", "3x", "4x", "Largest whole scale"};
      for (size_t i = 0; i < sizeof(scales)/sizeof(scales[0]); ++i)
        SendDlgItemMessageA(dialog, IDC_DISPLAY_SCALE, CB_ADDSTRING, 0, (LPARAM)scales[i]);
      SendDlgItemMessage(dialog, IDC_DISPLAY_SCALE, CB_SETCURSEL, prefs.scale, 0);
      CheckDlgButton(dialog, IDC_DISPLAY_FULLSCREEN, fullscreen ? BST_CHECKED : BST_UNCHECKED);
      CheckDlgButton(dialog, IDC_DISPLAY_SMOOTH, prefs.smooth ? BST_CHECKED : BST_UNCHECKED);
      return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDOK)
    {
      int selected = (int)SendDlgItemMessage(dialog, IDC_DISPLAY_SCALE, CB_GETCURSEL, 0, 0);
      bool borderless = IsDlgButtonChecked(dialog, IDC_DISPLAY_FULLSCREEN) == BST_CHECKED;
      bool newScale = selected >= 0 && (DWORD)selected <= largestWholeScale && (DWORD)selected != prefs.scale;
      bool modeChanged = borderless != fullscreen;
      HWND window = GetParent(dialog);
      PlayerDisplay::RememberWindow(window);
      if (newScale)
      {
        prefs.scale = (DWORD)selected;
        prefs.maximized = FALSE;
        SetRectEmpty(&prefs.normal);
      }
      prefs.smooth = IsDlgButtonChecked(dialog, IDC_DISPLAY_SMOOTH) == BST_CHECKED;
      prefs.borderless = fullscreen = borderless;
      EndDialog(dialog, IDOK);
      if (modeChanged || newScale) Apply(window, false, newScale);
      Save();
      InvalidateRect(window, NULL, FALSE);
      return TRUE;
    }
    if (message == WM_COMMAND && LOWORD(wp) == IDCANCEL)
    {
      EndDialog(dialog, IDCANCEL);
      return TRUE;
    }
    return FALSE;
  }
}

RECT PlayerDisplayViewport(HWND window, int logicalWidth, int logicalHeight)
{
  RECT client = {};
  GetClientRect(window, &client);
  return Viewport(client.right, client.bottom, logicalWidth, logicalHeight, prefs.scale);
}

bool PlayerDisplayToGame(HWND window, POINT &point)
{
  RECT r = PlayerDisplayViewport(window, SCREEN_WIDTH, SCREEN_HEIGHT);
  if (!PtInRect(&r, point)) return false;
  // Use the same source-pixel boundaries as the player's nearest-neighbor presenter.
  point.x = (LONG)((LONGLONG)(point.x - r.left) * SCREEN_WIDTH / (r.right - r.left));
  point.y = (LONG)((LONGLONG)(point.y - r.top) * SCREEN_HEIGHT / (r.bottom - r.top));
  return true;
}

bool PlayerDisplaySmooth() { return prefs.smooth != 0; }

void PlayerDisplay::Start(HWND window, bool forceWindowed)
{
  Load();
  fullscreen = !forceWindowed && prefs.borderless != 0;
  displayMenu = LoadMenu(GetModuleHandleW(nullptr), MAKEINTRESOURCE(IDR_PLAYER_MENU));
  Apply(window, true, false);
  started = true;
}

void PlayerDisplay::Settings(HWND window)
{
  if (started)
    DialogBox(GetModuleHandleW(nullptr), MAKEINTRESOURCE(IDD_PLAYER_DISPLAY), window, SettingsProc);
}

void PlayerDisplay::ToggleFullscreen(HWND window)
{
  if (!started) return;
  RememberWindow(window);
  prefs.borderless = fullscreen = !fullscreen;
  Apply(window, false, false);
  Save();
}

void PlayerDisplay::RememberWindow(HWND window)
{
  if (!started || changing || fullscreen || IsIconic(window)) return;
  prefs.maximized = IsZoomed(window) != FALSE;
  if (!prefs.maximized) GetWindowRect(window, &prefs.normal);
  Save();
}

void PlayerDisplay::DisplayChanged(HWND window, const RECT *suggested)
{
  if (!started || changing || IsIconic(window)) return;
  if (fullscreen || !suggested)
  {
    if (!fullscreen) RememberWindow(window);
    Apply(window, false, false);
  }
  else if (!IsZoomed(window))
  {
    SetWindowPos(window, NULL, suggested->left, suggested->top,
                 suggested->right - suggested->left, suggested->bottom - suggested->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
  }
}

void PlayerDisplay::Close(HWND window)
{
  RememberWindow(window);
  started = false;
  SetMenu(window, NULL);
  if (displayMenu) DestroyMenu(displayMenu);
  displayMenu = NULL;
}
