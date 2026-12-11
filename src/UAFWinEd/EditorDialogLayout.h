// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once



#include <algorithm>
#include "resource.h"

// Keep the designed client area as the minimum while allowing content to grow.
// Fitting an oversized dialog to a small work area is handled by the editor.
namespace EditorDialogLayout
{
inline LRESULT CALLBACK MinimumSize(HWND window, UINT message, WPARAM wp, LPARAM lp,
                                   UINT_PTR subclassId, DWORD_PTR minimum)
{
  if (message == WM_NCDESTROY) RemoveWindowSubclass(window, MinimumSize, subclassId);
  const LRESULT result = DefSubclassProc(window, message, wp, lp);
  if (message == WM_GETMINMAXINFO)
  {
    auto &size = reinterpret_cast<MINMAXINFO *>(lp)->ptMinTrackSize;
    size.x = (std::max)(size.x, LONG(LOWORD(minimum)));
    size.y = (std::max)(size.y, LONG(HIWORD(minimum)));
  }
  return result;
}

inline CMFCDynamicLayout &Start(CDialog &dialog)
{
  dialog.EnableDynamicLayout();
  CMFCDynamicLayout &layout = *dialog.GetDynamicLayout();
  layout.Create(&dialog);
  CRect rect;
  dialog.GetClientRect(rect);
  layout.SetMinSize(rect.Size());
  dialog.GetWindowRect(rect);
  SetWindowSubclass(dialog.m_hWnd, MinimumSize, 1, MAKELONG(rect.Width(), rect.Height()));
  return layout;
}

inline void Anchor(CMFCDynamicLayout &layout, HWND child, int moveX, int moveY, int sizeX, int sizeY)
{
  layout.AddItem(child, CMFCDynamicLayout::MoveHorizontalAndVertical(moveX, moveY),
                 CMFCDynamicLayout::SizeHorizontalAndVertical(sizeX, sizeY));
}

inline void FitColumns(CListCtrl &list)
{
  CClientDC dc(&list);
  CRect client;
  list.GetClientRect(&client);
  const int count = list.GetHeaderCtrl()->GetItemCount();
  int total = 0;
  for (int i = 0; i < count; ++i) total += list.GetColumnWidth(i);
  if (total <= 0) return;
  // Take advantage of the initial client area while keeping the declared
  // column widths legible when a table needs horizontal scrolling.
  const int target = (std::max)(MulDiv(total, dc.GetDeviceCaps(LOGPIXELSX), 96),
                                client.Width() - GetSystemMetrics(SM_CXVSCROLL));
  int sourceEdge = 0, destEdge = 0;
  for (int i = 0; i < count; ++i) {
    sourceEdge += list.GetColumnWidth(i);
    int next = MulDiv(sourceEdge, target, total);
    list.SetColumnWidth(i, next - destEdge);
    destEdge = next;
  }
  list.SetExtendedStyle(list.GetExtendedStyle() | LVS_EX_LABELTIP | LVS_EX_DOUBLEBUFFER);
}

inline void Database(CDialog &dialog, CListCtrl &list)
{
  CMFCDynamicLayout &layout = Start(dialog);
  for (CWnd *control = dialog.GetWindow(GW_CHILD); control; control = control->GetNextWindow())
  {
    const int id = control->GetDlgCtrlID();
    if (control->m_hWnd == list.m_hWnd)
      Anchor(layout, control->m_hWnd, 0, 0, 100, 100);
    else
      Anchor(layout, control->m_hWnd, id == IDOK || id == IDC_OK || id == IDCANCEL ? 100 : 0, 100, 0, 0);
  }
  FitColumns(list);
}
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
