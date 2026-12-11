// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "EditorDockBar.h"
#include <windowsx.h>
#include <algorithm>
#include <cstdlib>

namespace dc::editor {
namespace {
constexpr char panelClass[]="DungeonCraftToolbarDock";
constexpr char floatClass[]="DungeonCraftFloatingTools";
constexpr char registryKey[]="Software\\UAFEditor";
constexpr char placementValue[]="OpenEditor.ToolbarPlacement";
struct Placement { DWORD version,edge,lastDock,visible; RECT floating; };
bool windowClass(const char* name,WNDPROC proc) {
  WNDCLASSEXA c{sizeof(c)};
  c.style=CS_DBLCLKS; c.lpfnWndProc=proc; c.hInstance=GetModuleHandleW(nullptr);
  c.hCursor=LoadCursor(nullptr,IDC_ARROW); c.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
  c.lpszClassName=name;
  return RegisterClassExA(&c)!=0 || GetLastError()==ERROR_CLASS_ALREADY_EXISTS;
}
DockBar* controller(HWND w,UINT msg,LPARAM lp) {
  if(msg==WM_NCCREATE) {
    auto* p=static_cast<CREATESTRUCTA*>(reinterpret_cast<void*>(lp))->lpCreateParams;
    SetWindowLongPtr(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));
  }
  return reinterpret_cast<DockBar*>(GetWindowLongPtr(w,GWLP_USERDATA));
}
}

bool DockBar::Attach(HWND frame,HWND toolbar) {
  frame_=frame;toolbar_=toolbar;
  if (!windowClass(panelClass,PanelProc) || !windowClass(floatClass,FloatProc)) return false;
  panel_=CreateWindowExA(0,panelClass,"Authoring toolbar",WS_CHILD|WS_VISIBLE|WS_CLIPCHILDREN,
      0,0,0,0,frame,nullptr,GetModuleHandleW(nullptr),this);
  if (!panel_) return false;
  SetParent(toolbar_,panel_);
  SetWindowLongPtr(toolbar_,GWL_STYLE,GetWindowLongPtr(toolbar_,GWL_STYLE)|CCS_NORESIZE|CCS_NOPARENTALIGN|TBSTYLE_WRAPABLE);
  SendMessageA(toolbar_,TB_SETPARENT,reinterpret_cast<WPARAM>(frame),0);
  return true;
}
int DockBar::Grip() const { return MulDiv(10,GetDpiForWindow(frame_),96); }
void DockBar::LayoutToolbar(int width,int height) {
  if(!toolbar_) return;
  int dx=Vertical()?0:Grip(), dy=Vertical()?Grip():0;
  int toolWidth=std::max(0,width-dx),toolHeight=std::max(0,height-dy);
  SetWindowPos(toolbar_,nullptr,dx,dy,toolWidth,toolHeight,SWP_NOZORDER|SWP_NOACTIVATE);
  if (Vertical()) {
    auto count=SendMessageA(toolbar_,TB_BUTTONCOUNT,0,0);
    RECT used{};
    int buttonHeight=std::max(1,int(HIWORD(SendMessageA(toolbar_,TB_GETBUTTONSIZE,0,0))));
    int rows=std::clamp(toolHeight/buttonHeight,1,std::max(1,int(count)));
    SendMessageA(toolbar_,TB_SETROWS,MAKEWPARAM(rows,FALSE),reinterpret_cast<LPARAM>(&used));
  }
}
RECT DockBar::Layout(RECT client) {
  if(!visible_ || !panel_ || edge_==Edge::Floating || arranging_) return client;
  arranging_=true;
  DWORD buttons=static_cast<DWORD>(SendMessageA(toolbar_,TB_GETBUTTONSIZE,0,0));
  int h=std::max(MulDiv(28,GetDpiForWindow(frame_),96),int(HIWORD(buttons))+3);
  int w=std::max(MulDiv(48,GetDpiForWindow(frame_),96),int(LOWORD(buttons))+3);
  // Let the common control wrap to the available length first. Its real item
  // rectangles include separators, font sizes and extra rows on narrow frames.
  LayoutToolbar(Vertical()?w:client.right-client.left,Vertical()?client.bottom-client.top:h);
  int count=static_cast<int>(SendMessageA(toolbar_,TB_BUTTONCOUNT,0,0));
  for (int i=0;i<count;++i) {
    RECT item{};
    if (SendMessageA(toolbar_,TB_GETITEMRECT,i,reinterpret_cast<LPARAM>(&item))) {
      if (Vertical()) w=std::max(w,int(item.right)+2);
      else h=std::max(h,int(item.bottom)+2);
    }
  }
  RECT rectangle=client;
  switch(edge_) {
  case Edge::Top: client.top=rectangle.bottom=std::min(int(client.bottom),int(client.top)+h);break;
  case Edge::Bottom: client.bottom=rectangle.top=std::max(int(client.top),int(client.bottom)-h);break;
  case Edge::Left: client.left=rectangle.right=std::min(int(client.right),int(client.left)+w);break;
  case Edge::Right: client.right=rectangle.left=std::max(int(client.left),int(client.right)-w);break;
  case Edge::Floating: break;
  }
  SetWindowPos(panel_,nullptr,rectangle.left,rectangle.top,rectangle.right-rectangle.left,
    rectangle.bottom-rectangle.top,SWP_NOZORDER|SWP_NOACTIVATE);
  LayoutToolbar(rectangle.right-rectangle.left,rectangle.bottom-rectangle.top);
  arranging_=false;
  return client;
}

DockBar::Edge DockBar::EdgeAt(POINT p) const {
  RECT area{}; GetClientRect(frame_,&area); MapWindowPoints(frame_,nullptr,reinterpret_cast<POINT*>(&area),2);
  int range=MulDiv(40,GetDpiForWindow(frame_),96);
  RECT hit=area; InflateRect(&hit,range/2,range/2);
  if(!PtInRect(&hit,p)) return Edge::Floating;
  const int d[]={int(std::abs(p.y-area.top)),int(std::abs(p.y-area.bottom)),int(std::abs(p.x-area.left)),int(std::abs(p.x-area.right))};
  const int* best=std::min_element(d,d+4);
  return *best<=range ? static_cast<Edge>(best-d):Edge::Floating;
}

void DockBar::Place(Edge next,POINT at) {
  if(!panel_) return;
  if(next==Edge::Floating) {
    if(!floating_){
      floating_=CreateWindowExA(WS_EX_TOOLWINDOW,floatClass,"Authoring tools",
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_CLIPCHILDREN,0,0,0,0,frame_,
        nullptr,GetModuleHandleW(nullptr),this);
      if(!floating_) return;
    }
    if(edge_!=Edge::Floating) lastDock_=edge_;
    edge_=next;
    SetParent(panel_,floating_);
    int width=floatBounds_.right-floatBounds_.left;
    int height=floatBounds_.bottom-floatBounds_.top;
    if(width<=0 || height<=0){
      SIZE size{}; SendMessageA(toolbar_,TB_GETMAXSIZE,0,reinterpret_cast<LPARAM>(&size));
      RECT r{0,0,std::max(240,int(size.cx)+Grip()),std::max(45,int(HIWORD(SendMessageA(toolbar_,TB_GETBUTTONSIZE,0,0))))};
      AdjustWindowRectEx(&r,GetWindowLongA(floating_,GWL_STYLE),FALSE,WS_EX_TOOLWINDOW);
      width=r.right-r.left; height=r.bottom-r.top;
    }
    RECT desired{at.x,at.y,at.x+width,at.y+height};
    MONITORINFO m{sizeof(m)};
    if(GetMonitorInfo(MonitorFromRect(&desired,MONITOR_DEFAULTTONEAREST),&m)){
      width=std::min(width,int(m.rcWork.right-m.rcWork.left));height=std::min(height,int(m.rcWork.bottom-m.rcWork.top));
      at.x=std::clamp(at.x,m.rcWork.left,m.rcWork.right-width);at.y=std::clamp(at.y,m.rcWork.top,m.rcWork.bottom-height);
    }
    SetWindowPos(floating_,nullptr,at.x,at.y,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
    ShowWindow(floating_,visible_?SW_SHOWNA:SW_HIDE);
  } else {
    if(edge_==Edge::Floating && floating_) {
      GetWindowRect(floating_,&floatBounds_);
      SetParent(panel_,frame_);
      ShowWindow(floating_,SW_HIDE);
    }
    lastDock_=edge_=next;
  }
  RECT used{};
  auto count=SendMessageA(toolbar_,TB_BUTTONCOUNT,0,0);
  SendMessageA(toolbar_,TB_SETROWS,MAKEWPARAM(Vertical()?count:1,TRUE),reinterpret_cast<LPARAM>(&used));
  ShowWindow(panel_,visible_?SW_SHOWNA:SW_HIDE);
  SendMessage(frame_,WM_SIZE,0,0);
}
void DockBar::Show(bool visible) {
  visible_=visible;
  if(panel_) ShowWindow(panel_,visible?SW_SHOWNA:SW_HIDE);
  if(floating_ && edge_==Edge::Floating) ShowWindow(floating_,visible?SW_SHOWNA:SW_HIDE);
  if(frame_) SendMessage(frame_,WM_SIZE,0,0);
}
void DockBar::Restore() {
  Placement state{}; DWORD size=sizeof(state);
  if(RegGetValueA(HKEY_CURRENT_USER,registryKey,placementValue,RRF_RT_REG_BINARY,nullptr,&state,&size)!=ERROR_SUCCESS ||
      size!=sizeof(state) || state.version!=1 || state.edge>DWORD(Edge::Floating) || state.lastDock>DWORD(Edge::Right) || state.visible>1) return;
  if(state.floating.right<state.floating.left || state.floating.bottom<state.floating.top) return;
  lastDock_=static_cast<Edge>(state.lastDock);edge_=lastDock_;floatBounds_=state.floating;
  visible_=state.visible!=0; Place(static_cast<Edge>(state.edge),{floatBounds_.left,floatBounds_.top});Show(visible_);
}
void DockBar::Save() const {
  if(!panel_) return;
  RECT bounds=floatBounds_;
  if(edge_==Edge::Floating && floating_) GetWindowRect(floating_,&bounds);
  const Placement state{1,DWORD(edge_),DWORD(lastDock_),DWORD(visible_),bounds};
  HKEY key;
  if(RegCreateKeyExA(HKEY_CURRENT_USER,registryKey,0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)==ERROR_SUCCESS){
    RegSetValueExA(key,placementValue,0,REG_BINARY,reinterpret_cast<const BYTE*>(&state),sizeof(state));
    RegCloseKey(key);
  }
}
LRESULT CALLBACK DockBar::PanelProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
  auto* bar=controller(w,msg,lp); if(!bar) return DefWindowProcA(w,msg,wp,lp);
  POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
  switch(msg) {
  case WM_COMMAND:case WM_NOTIFY: return SendMessage(bar->frame_,msg,wp,lp);
  case WM_SIZE: bar->LayoutToolbar(LOWORD(lp),HIWORD(lp));return 0;
  case WM_PAINT: {
    PAINTSTRUCT ps; HDC dc=BeginPaint(w,&ps);
    RECT r{};GetClientRect(w,&r);
    if(bar->Vertical()) { r.bottom=bar->Grip()-3;r.left+=4;r.right-=4;r.top=3; }
    else { r.right=bar->Grip()-3;r.top+=4;r.bottom-=4;r.left=3; }
    DrawEdge(dc,&r,EDGE_ETCHED,bar->Vertical()?BF_TOP:BF_LEFT);
    EndPaint(w,&ps);return 0;
  }
  case WM_LBUTTONDOWN: ClientToScreen(w,&pt);bar->dragStart_=pt;bar->dragging_=true;SetCapture(w);return 0;
  case WM_CAPTURECHANGED: bar->dragging_=false;return 0;
  case WM_LBUTTONUP: {
    bool drag=bar->dragging_;bar->dragging_=false;if(GetCapture()==w)ReleaseCapture();
    ClientToScreen(w,&pt);
    if(drag && (std::abs(pt.x-bar->dragStart_.x)>=GetSystemMetrics(SM_CXDRAG) ||
                std::abs(pt.y-bar->dragStart_.y)>=GetSystemMetrics(SM_CYDRAG))) bar->Place(bar->EdgeAt(pt),pt);
    return 0;
  }
  case WM_LBUTTONDBLCLK:
    ClientToScreen(w,&pt);
    bar->Place(bar->edge_==Edge::Floating?bar->lastDock_:Edge::Floating,pt);
    return 0;
  case WM_SETCURSOR: SetCursor(LoadCursor(nullptr,IDC_SIZEALL));return TRUE;
  }
  return DefWindowProcA(w,msg,wp,lp);
}
LRESULT CALLBACK DockBar::FloatProc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
  auto* bar=controller(w,msg,lp);if(!bar) return DefWindowProcA(w,msg,wp,lp);
  switch(msg) {
  case WM_CLOSE: bar->Show(false);return 0;
  case WM_SIZE:
    if(bar->panel_ && bar->edge_==Edge::Floating) MoveWindow(bar->panel_,0,0,LOWORD(lp),HIWORD(lp),TRUE);
    return 0;
  case WM_NCLBUTTONDBLCLK: if(wp==HTCAPTION) { bar->Place(bar->lastDock_,{});return 0; } break;
  case WM_EXITSIZEMOVE: {
    if(bar->edge_==Edge::Floating) {
      POINT at{}; if(GetCursorPos(&at)) { auto edge=bar->EdgeAt(at);if(edge!=Edge::Floating)bar->Place(edge,at); }
    }
    break;
  }
  case WM_COMMAND:case WM_NOTIFY: return SendMessage(bar->frame_,msg,wp,lp);
  }
  return DefWindowProcA(w,msg,wp,lp);
}
}
