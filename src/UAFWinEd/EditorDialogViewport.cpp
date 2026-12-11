// SPDX-License-Identifier: GPL-2.0-or-later
// On a short work area keep the original dialog units, artwork and tab order.
#define NOMINMAX
#include "EditorDialogViewport.h"
#include <commctrl.h>
#include <algorithm>
#include <new>

namespace {
HHOOK threadHook;
const UINT_PTR viewportId = 1;
struct Viewport {
  SIZE content;
  POINT origin;
  SIZE work;
  bool updating;
};

void MoveOrigin(HWND dialog, Viewport& view, int x, int y)
{
  SetScrollPos(dialog, SB_HORZ, x, TRUE);
  SetScrollPos(dialog, SB_VERT, y, TRUE);
  POINT next = { GetScrollPos(dialog, SB_HORZ), GetScrollPos(dialog, SB_VERT) };
  if (next.x == view.origin.x && next.y == view.origin.y) return;
  int dx = view.origin.x - next.x, dy = view.origin.y - next.y;
  view.origin = next;
  // Include controls entirely outside the visible area. They still participate
  // in dialog navigation, and must arrive at the correct position when revealed.
  for (HWND child = GetWindow(dialog, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
    RECT r;
    GetWindowRect(child, &r);
    MapWindowPoints(NULL, dialog, reinterpret_cast<POINT*>(&r), 2);
    SetWindowPos(child, NULL, r.left + dx, r.top + dy, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
  }
  RedrawWindow(dialog, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void UpdatePages(HWND dialog, Viewport& view)
{
  if (view.updating) return;
  view.updating = true;
  // Showing one scrollbar can reduce the space available to the other.
  for (int pass = 0; pass != 2; ++pass) {
    RECT client;
    GetClientRect(dialog, &client);
    SCROLLINFO info = { sizeof(info), SIF_RANGE | SIF_PAGE };
    info.nMax = view.content.cx - 1;
    info.nPage = client.right;
    SetScrollInfo(dialog, SB_HORZ, &info, TRUE);
    info.nMax = view.content.cy - 1;
    info.nPage = client.bottom;
    SetScrollInfo(dialog, SB_VERT, &info, TRUE);
  }
  MoveOrigin(dialog, view, view.origin.x, view.origin.y);
  view.updating = false;
}

void Scroll(HWND dialog, Viewport& view, int bar, int code)
{
  SCROLLINFO info = { sizeof(info), SIF_ALL };
  GetScrollInfo(dialog, bar, &info);
  int pos = info.nPos;
  const int line = GetSystemMetrics(SM_CYVSCROLL);
  switch (code) {
    case SB_LINEUP:        pos -= line; break;
    case SB_LINEDOWN:      pos += line; break;
    case SB_PAGEUP:        pos -= info.nPage; break;
    case SB_PAGEDOWN:      pos += info.nPage; break;
    case SB_TOP:           pos = 0; break;
    case SB_BOTTOM:        pos = info.nMax; break;
    case SB_THUMBTRACK:
    case SB_THUMBPOSITION: pos = info.nTrackPos; break;
    default: return;
  }
  MoveOrigin(dialog, view, bar == SB_HORZ ? pos : view.origin.x,
                           bar == SB_VERT ? pos : view.origin.y);
}

int RevealOffset(int first, int last, int page)
{
  if (first < 0 || last - first > page) return first;
  return (std::max)(0, last - page);
}

LRESULT CALLBACK ViewportProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

void RevealFocusedControl(HWND control)
{
  HWND dialog = GetAncestor(control, GA_ROOT);
  DWORD_PTR data;
  if (dialog == control || !GetWindowSubclass(dialog, ViewportProc, viewportId, &data)) return;
  Viewport& view = *reinterpret_cast<Viewport*>(data);
  RECT r, client;
  GetWindowRect(control, &r);
  MapWindowPoints(NULL, dialog, reinterpret_cast<POINT*>(&r), 2);
  GetClientRect(dialog, &client);
  MoveOrigin(dialog, view, view.origin.x + RevealOffset(r.left, r.right, client.right),
                           view.origin.y + RevealOffset(r.top, r.bottom, client.bottom));
}

LRESULT CALLBACK ViewportProc(HWND dialog, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR data)
{
  Viewport& view = *reinterpret_cast<Viewport*>(data);
  switch (msg) {
    case WM_SIZE:
      // The template remains a full-size canvas. Normal MFC resize anchors
      // resume on the next opening on a work area where the template fits.
      UpdatePages(dialog, view);
      return 0;
    case WM_GETMINMAXINFO: {
      LRESULT result = DefSubclassProc(dialog, msg, w, l);
      MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(l);
      limits->ptMinTrackSize.x = std::min(limits->ptMinTrackSize.x, view.work.cx);
      limits->ptMinTrackSize.y = std::min(limits->ptMinTrackSize.y, view.work.cy);
      return result;
    }
    case WM_HSCROLL:
    case WM_VSCROLL:
      if (l) break; // Preserve commands from slider and scrollbar controls.
      Scroll(dialog, view, msg == WM_HSCROLL ? SB_HORZ : SB_VERT, LOWORD(w));
      return 0;
    case WM_MOUSEWHEEL: {
      int delta = MulDiv(GET_WHEEL_DELTA_WPARAM(w), 3 * GetSystemMetrics(SM_CYVSCROLL), WHEEL_DELTA);
      if (GetKeyState(VK_SHIFT) < 0) MoveOrigin(dialog, view, view.origin.x - delta, view.origin.y);
      else MoveOrigin(dialog, view, view.origin.x, view.origin.y - delta);
      return 0;
    }
    case WM_NCDESTROY:
      RemoveWindowSubclass(dialog, ViewportProc, viewportId);
      delete &view;
      break;
  }
  return DefSubclassProc(dialog, msg, w, l);
}

LRESULT CALLBACK ObserveDialog(int code, WPARAM w, LPARAM l)
{
  if (code == HC_ACTION) {
    const CWPRETSTRUCT& event = *reinterpret_cast<CWPRETSTRUCT*>(l);
    if (event.message == WM_INITDIALOG &&
        reinterpret_cast<HINSTANCE>(GetWindowLongPtr(event.hwnd, GWLP_HINSTANCE)) == GetModuleHandle(NULL)) {
      LONG_PTR style = GetWindowLongPtr(event.hwnd, GWL_STYLE);
      if ((style & WS_CAPTION) == WS_CAPTION && !(style & WS_CHILD)) {
        HWND owner = GetWindow(event.hwnd, GW_OWNER);
        MONITORINFO monitor = { sizeof(monitor) };
        if (GetMonitorInfo(MonitorFromWindow(owner ? owner : event.hwnd, MONITOR_DEFAULTTONEAREST), &monitor))
          FitEditorDialogToWorkArea(event.hwnd, monitor.rcWork);
      }
    } else if (event.message == WM_SETFOCUS) {
      RevealFocusedControl(event.hwnd);
    }
  }
  return CallNextHookEx(threadHook, code, w, l);
}
}

void FitEditorDialogToWorkArea(HWND dialog, const RECT& work)
{
  RECT outer, client;
  GetWindowRect(dialog, &outer);
  GetClientRect(dialog, &client);
  LONG width = outer.right - outer.left, height = outer.bottom - outer.top;
  SIZE available = {work.right - work.left, work.bottom - work.top};
  if (width <= available.cx && height <= available.cy) return;
  DWORD_PTR existing;
  if (GetWindowSubclass(dialog, ViewportProc, viewportId, &existing)) return;
  Viewport* view = new(std::nothrow) Viewport{{client.right, client.bottom}, {0, 0}, available, true};
  if (!view) return;
  if (!SetWindowSubclass(dialog, ViewportProc, viewportId, reinterpret_cast<DWORD_PTR>(view))) {
    delete view;
    return;
  }
  // Reserve the bar on the other axis if there is room to preserve that axis.
  if (height > available.cy) width += GetSystemMetrics(SM_CXVSCROLL);
  if (width > available.cx) height += GetSystemMetrics(SM_CYHSCROLL);
  width = std::min(width, available.cx);
  height = std::min(height, available.cy);
  const int x = std::max(work.left, std::min(outer.left, work.right - width));
  const int y = std::max(work.top, std::min(outer.top, work.bottom - height));
  SetWindowPos(dialog, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
  view->updating = false;
  UpdatePages(dialog, *view);
}

void ActivateEditorDialogViewport()
{
  threadHook = SetWindowsHookEx(WH_CALLWNDPROCRET, ObserveDialog, NULL, GetCurrentThreadId());
}

void DeactivateEditorDialogViewport()
{
  if (threadHook) UnhookWindowsHookEx(threadHook);
  threadHook = NULL;
}
