// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../Shared/StdAfx.h"
#include "../../Shared/CrashDiagnostics.h"
#include "../../UAFWinEd/resource.h"
#include "../../UAFWinEd/MainFrm.h"
#include "../../UAFWinEd/UAFWinEdView.h"
#include <memory>
#include <vector>

extern CUAFWinEdApp theApp;
namespace {
constexpr int toolbarChild=0xead0, statusChild=0xead1;
constexpr char frameClass[]="DungeonCraftAuthoringWindow";
std::unique_ptr<CUAFWinEdDoc> document;
std::unique_ptr<CMainFrame> frame;
std::unique_ptr<CUAFWinEdView> view;

int barHeight(HWND bar) {
  RECT bounds{};
  if (!bar || !(GetWindowLongPtr(bar,GWL_STYLE)&WS_VISIBLE) || !GetWindowRect(bar,&bounds)) return 0;
  return bounds.bottom-bounds.top;
}
}

BOOL CToolBar::CreateEx(CWnd* parent,DWORD toolbarStyle,DWORD windowStyle) {
  m_hWnd=::CreateWindowExA(0,TOOLBARCLASSNAMEA,nullptr,(windowStyle & (WS_CHILD|WS_VISIBLE)) |
    toolbarStyle | TBSTYLE_TOOLTIPS | CCS_NODIVIDER,0,0,0,0,parent->GetSafeHwnd(),
    reinterpret_cast<HMENU>(toolbarChild),AfxGetInstanceHandle(),nullptr);
  if (!m_hWnd) return FALSE;
  ::SendMessage(m_hWnd,TB_BUTTONSTRUCTSIZE,sizeof(TBBUTTON),0);
  return static_cast<CFrameWnd*>(parent)->AttachToolbar(m_hWnd);
}

BOOL CToolBar::SetButtons(const UINT* ids,int count) {
  std::vector<TBBUTTON> buttons(count);
  int image=0;
  for (int i=0;i<count;++i) {
    auto& b=buttons[i];
    b.idCommand=ids[i];
    b.fsState=TBSTATE_ENABLED;
    b.fsStyle=ids[i]?BTNS_BUTTON:BTNS_SEP;
    b.iBitmap=ids[i]?image++:0;
    b.iString=-1;
  }
  return ::SendMessageA(m_hWnd,TB_ADDBUTTONS,count,reinterpret_cast<LPARAM>(buttons.data()))!=0;
}
BOOL CToolBar::SetButtonText(int index,const char* text) {
  TBBUTTON button{};
  if (!::SendMessageA(m_hWnd,TB_GETBUTTON,index,reinterpret_cast<LPARAM>(&button))) return FALSE;
  TBBUTTONINFOA update{};
  update.cbSize=sizeof(update);
  update.dwMask=TBIF_TEXT;
  update.pszText=const_cast<char*>(text);
  return ::SendMessageA(m_hWnd,TB_SETBUTTONINFOA,button.idCommand,reinterpret_cast<LPARAM>(&update))!=0;
}
void CToolBar::SetImageList(CImageList* images) {
  ::SendMessageA(m_hWnd,TB_SETIMAGELIST,0,reinterpret_cast<LPARAM>(images->m_hImageList));
}
void CToolBar::SetSizes(CSize button,CSize image) {
  ::SendMessageA(m_hWnd,TB_SETBITMAPSIZE,0,MAKELPARAM(image.cx,image.cy));
  ::SendMessageA(m_hWnd,TB_SETBUTTONSIZE,0,MAKELPARAM(button.cx,button.cy));
  ::SendMessageA(m_hWnd,TB_AUTOSIZE,0,0);
}
BOOL CStatusBar::Create(CWnd* parent) {
  m_hWnd=::CreateWindowExA(0,STATUSCLASSNAMEA,nullptr,WS_CHILD|WS_VISIBLE|SBARS_SIZEGRIP,
       0,0,0,0,parent->m_hWnd,reinterpret_cast<HMENU>(statusChild),AfxGetInstanceHandle(),nullptr);
  return m_hWnd!=nullptr;
}
BOOL CStatusBar::SetIndicators(const UINT* ids,int count) {
  std::vector<int> widths(count,-1);
  if (!::SendMessageA(m_hWnd,SB_SETPARTS,count,reinterpret_cast<LPARAM>(widths.data()))) return FALSE;
  for (int i=1;i<count;++i) {
    char label[64]{};
    if (::LoadStringA(AfxGetInstanceHandle(),ids[i],label,sizeof(label))) SetPaneText(i,label);
  }
  Arrange(m_hWnd);
  return TRUE;
}
void CStatusBar::Arrange(HWND bar) {
  if (!bar) return;
  ::SendMessageA(bar,WM_SIZE,0,0);
  int parts=static_cast<int>(::SendMessageA(bar,SB_GETPARTS,0,0));
  if (!parts) return;
  RECT area{}; ::GetClientRect(bar,&area);
  std::vector<int> edges(parts);
  int width=MulDiv(45,::GetDpiForWindow(bar),96);
  for (int i=0;i<parts-1;++i) edges[i]=std::max(0,int(area.right)-(parts-1-i)*width);
  edges.back()=-1;
  ::SendMessageA(bar,SB_SETPARTS,parts,reinterpret_cast<LPARAM>(edges.data()));
}

BOOL CFrameWnd::CreateFrame(UINT resource) {
  WNDCLASSEXA wc{};
  wc.cbSize=sizeof(wc); wc.style=CS_DBLCLKS;
  wc.lpfnWndProc=Entry; wc.hInstance=AfxGetInstanceHandle();
  wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
  wc.hIcon=LoadIconA(wc.hInstance,MAKEINTRESOURCEA(resource));
  if (!wc.hIcon) wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
  wc.hbrBackground=GetSysColorBrush(COLOR_BTNFACE);
  wc.lpszClassName=frameClass;
  if (!RegisterClassExA(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return FALSE;
  HMENU menu=LoadMenuA(wc.hInstance,MAKEINTRESOURCEA(resource));
  if (!menu) return FALSE;
  CREATESTRUCTA c{};
  c.hMenu=menu; c.hInstance=wc.hInstance; c.x=CW_USEDEFAULT; c.cx=900; c.cy=680;
  c.lpszClass=frameClass; c.lpszName="Dungeon Craft Design Editor"; c.style=WS_OVERLAPPEDWINDOW;
  if (!PreCreateWindow(c)) { ::DestroyMenu(menu);return FALSE; }
  accelerators_=LoadAcceleratorsA(c.hInstance,MAKEINTRESOURCEA(resource));
  if (!::CreateWindowExA(c.dwExStyle,c.lpszClass,c.lpszName,c.style,c.x,c.y,c.cx,c.cy,
      nullptr,c.hMenu,c.hInstance,this)) {
    if (::IsMenu(menu)) ::DestroyMenu(menu);
    return FALSE;
  }
  return TRUE;
}
LRESULT CALLBACK CFrameWnd::Entry(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
  auto* self=reinterpret_cast<CFrameWnd*>(::GetWindowLongPtr(hwnd,GWLP_USERDATA));
  if (msg==WM_NCCREATE) {
    self=static_cast<CFrameWnd*>(reinterpret_cast<CREATESTRUCTA*>(lp)->lpCreateParams);
    self->m_hWnd=hwnd;
    ::SetWindowLongPtr(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
  }
  if (!self) return ::DefWindowProcA(hwnd,msg,wp,lp);
  auto result=self->WindowProc(msg,wp,lp);
  if (msg==WM_NCDESTROY) self->m_hWnd=nullptr;
  return result;
}
void CFrameWnd::OnHelpFinder() {
  ::SendMessageA(m_hWnd,WM_COMMAND,ID_APP_HELPCONTENTS,0);
}
BOOL CFrameWnd::AttachView(CFormView& v,CDocument& doc) {
  v.m_pDocument=&doc; doc.view=&v; view_=&v;
  if (!v.CreateView(*this)) {doc.view=nullptr; view_=nullptr;return FALSE;}
  if (AfxGetApp()->m_nCmdShow!=SW_HIDE) dock_.Restore();
  RecalcLayout();
  v.OnInitialUpdate();
  return TRUE;
}
void CFrameWnd::RecalcLayout() {
  HWND status=::GetDlgItem(m_hWnd,statusChild);
  CStatusBar::Arrange(status);
  RECT r{}; ::GetClientRect(m_hWnd,&r);
  r.bottom=std::max(0,int(r.bottom)-barHeight(status));
  r=dock_.Layout(r);
  if (view_ && view_->m_hWnd)
    ::SetWindowPos(view_->m_hWnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
}
void CFrameWnd::RefreshCommands() {
  HWND toolbar=dock_.Toolbar();
  if(!toolbar) return;
  int count=static_cast<int>(::SendMessage(toolbar,TB_BUTTONCOUNT,0,0));
  for(int i=0;i<count;++i) {
    TBBUTTON button{};
    if (!::SendMessage(toolbar,TB_GETBUTTON,i,reinterpret_cast<LPARAM>(&button)) || !button.idCommand) continue;
    CCmdUI update(toolbar,button.idCommand);
    LRESULT result=0;
    RouteMessage(DC_WM_UPDATE_COMMAND_UI,button.idCommand,reinterpret_cast<LPARAM>(&update),result);
  }
}
BOOL CFrameWnd::TranslateEditorInput(MSG& message) {
  if (view_ && (message.hwnd==view_->m_hWnd || ::IsChild(view_->m_hWnd,message.hwnd)) && view_->PreTranslateMessage(&message)) return TRUE;
  if (accelerators_ && TranslateAcceleratorA(m_hWnd,accelerators_,&message)) return TRUE;
  return view_ && (message.hwnd==view_->m_hWnd || ::IsChild(view_->m_hWnd,message.hwnd)) && ::IsDialogMessageA(view_->m_hWnd,&message);
}
LRESULT CFrameWnd::WindowProc(UINT msg,WPARAM wp,LPARAM lp) {
  LRESULT result=0;
  if (msg==WM_COMMAND) {
    if (view_ && view_->RouteMessage(msg,wp,lp,result)) return result;
    auto id=LOWORD(wp);
    if (id==ID_VIEW_TOOLBAR || id==ID_VIEW_STATUS_BAR) {
      if(id==ID_VIEW_TOOLBAR) dock_.Show(!dock_.Visible());
      else if (HWND bar=::GetDlgItem(m_hWnd,statusChild)) ::ShowWindow(bar,(::GetWindowLongPtr(bar,GWL_STYLE)&WS_VISIBLE)?SW_HIDE:SW_SHOWNA);
      RecalcLayout(); return 0;
    }
  } else if (msg==WM_INITMENUPOPUP) {
    HMENU menu=reinterpret_cast<HMENU>(wp);
    for(int i=0;i<::GetMenuItemCount(menu);++i) {
      UINT id=::GetMenuItemID(menu,i);
      if (id==UINT(-1) || !id) continue;
      CCmdUI update(menu,id);
      if(id==ID_VIEW_TOOLBAR || id==ID_VIEW_STATUS_BAR) {
        update.SetCheck(id==ID_VIEW_TOOLBAR ? dock_.Visible() : (::GetWindowLongPtr(::GetDlgItem(m_hWnd,statusChild),GWL_STYLE)&WS_VISIBLE)!=0);
      } else RouteMessage(DC_WM_UPDATE_COMMAND_UI,id,reinterpret_cast<LPARAM>(&update),result);
    }
  }
  if (RouteMessage(msg,wp,lp,result)) return result;
  if (msg==WM_COMMAND && AfxGetApp()->RouteMessage(msg,wp,lp,result)) return result;
  if (msg==WM_SIZE) RecalcLayout();
  if (msg==WM_SETFOCUS && view_) ::SetFocus(view_->m_hWnd);
  if (msg==WM_DPICHANGED) {
    RECT& r=*reinterpret_cast<RECT*>(lp);
    ::SetWindowPos(m_hWnd,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
    return 0;
  }
  if (msg==WM_DESTROY) ::PostQuitMessage(0);
  return ::DefWindowProcA(m_hWnd,msg,wp,lp);
}

BOOL CFormView::CreateView(CFrameWnd& parent) {
  if (!Create(template_,&parent)) return FALSE;
  RECT r{};::GetClientRect(m_hWnd,&r);
  content_={r.right,r.bottom};
  ::ShowWindow(m_hWnd,SW_SHOWNA);
  return TRUE;
}
CFrameWnd* CFormView::GetParentFrame() const { return static_cast<CFrameWnd*>(AfxGetMainWnd()); }
void CFormView::SetScrollSizes(int,CSize size) {
  content_=size; OnSize(0,0,0);
}
void CFormView::OnSize(UINT,int,int) {
  if (updatingBars_ || !m_hWnd || !content_.cx || !content_.cy) return;
  updatingBars_=true;
  RECT r{};::GetClientRect(m_hWnd,&r);
  SCROLLINFO si{sizeof(si),SIF_RANGE|SIF_PAGE};
  si.nMax=content_.cx-1; si.nPage=r.right;
  ::SetScrollInfo(m_hWnd,SB_HORZ,&si,TRUE);
  ::GetClientRect(m_hWnd,&r);
  si.nMax=content_.cy-1; si.nPage=r.bottom;
  ::SetScrollInfo(m_hWnd,SB_VERT,&si,TRUE);
  SetOrigin(::GetScrollPos(m_hWnd,SB_HORZ),::GetScrollPos(m_hWnd,SB_VERT));
  updatingBars_=false;
}
void CFormView::SetOrigin(int x,int y) {
  if (x==origin_.x && y==origin_.y) return;
  ::ScrollWindowEx(m_hWnd,origin_.x-x,origin_.y-y,nullptr,nullptr,nullptr,nullptr,SW_SCROLLCHILDREN|SW_INVALIDATE|SW_ERASE);
  origin_={x,y};
}
void CFormView::Scroll(UINT axis,UINT code) {
  SCROLLINFO si{sizeof(si),SIF_ALL};::GetScrollInfo(m_hWnd,axis,&si);
  int p=si.nPos;
  switch(code) {
  case SB_LINEUP: p-=16; break; case SB_LINEDOWN: p+=16;break;
  case SB_PAGEUP: p-=si.nPage;break;case SB_PAGEDOWN:p+=si.nPage;break;
  case SB_TOP:p=si.nMin;break;case SB_BOTTOM:p=si.nMax;break;
  case SB_THUMBTRACK:case SB_THUMBPOSITION:p=si.nTrackPos;break;
  default:return;
  }
  ::SetScrollPos(m_hWnd,axis,p,TRUE);
  SetOrigin(::GetScrollPos(m_hWnd,SB_HORZ),::GetScrollPos(m_hWnd,SB_VERT));
}

bool CUAFWinEdApp::CreateEditorWorkspace() {
  document=std::make_unique<CUAFWinEdDoc>(); frame=std::make_unique<CMainFrame>(); view=std::make_unique<CUAFWinEdView>();
  m_pDoc=document.get(); m_pMainWnd=frame.get();
  if (frame->CreateFrame(IDR_MAINFRAME) && frame->AttachView(*view,*document)) return true;
  if(frame->m_hWnd) frame->DestroyWindow();
  m_pMainWnd=nullptr; m_pDoc=nullptr;
  view.reset(); frame.reset(); document.reset();return false;
}

int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR arguments,int show) {
  crash_diagnostics::Install(L"DungeonCraftEditor");
  CWinApp::Current()=&theApp;
  theApp.m_lpCmdLine=arguments; theApp.m_nCmdShow=show;
  bool ready=theApp.InitInstance()!=FALSE;
  if (ready) {
    MSG message{};
    while (::GetMessageA(&message,nullptr,0,0)>0) {
      if (!frame || !frame->TranslateEditorInput(message)) {
        ::TranslateMessage(&message);
        ::DispatchMessageA(&message);
      }
      if (!::PeekMessageA(&message,nullptr,0,0,PM_NOREMOVE)) {
        theApp.OnIdle(0);
        if(frame && frame->m_hWnd) frame->RefreshCommands();
      }
    }
  }
  // The New Design worker can complete while the hidden owner still exists.
  // Release its child windows while their C++ controllers are still alive.
  if (frame && frame->m_hWnd) frame->DestroyWindow();
  int status=theApp.ExitInstance();
  view.reset(); frame.reset(); document.reset();
  theApp.m_pMainWnd=nullptr;theApp.m_pDoc=nullptr;CWinApp::Current()=nullptr;
  return status;
}
