// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <commctrl.h>

namespace dc::editor {
class DockBar {
public:
  enum class Edge : DWORD { Top, Bottom, Left, Right, Floating };
  bool Attach(HWND frame, HWND toolbar);
  RECT Layout(RECT client);
  HWND Toolbar() const { return toolbar_; }
  bool Visible() const { return visible_; }
  void Show(bool visible);
  void Restore();
  void Save() const;
private:
  HWND frame_=nullptr, toolbar_=nullptr, panel_=nullptr, floating_=nullptr;
  Edge edge_=Edge::Top, lastDock_=Edge::Top;
  bool visible_=true, dragging_=false, arranging_=false;
  POINT dragStart_{};
  RECT floatBounds_{};
  int Grip() const;
  bool Vertical() const { return edge_==Edge::Left || edge_==Edge::Right; }
  void Place(Edge edge, POINT at);
  Edge EdgeAt(POINT screen) const;
  void LayoutToolbar(int width, int height);
  static LRESULT CALLBACK PanelProc(HWND,UINT,WPARAM,LPARAM);
  static LRESULT CALLBACK FloatProc(HWND,UINT,WPARAM,LPARAM);
};
}
