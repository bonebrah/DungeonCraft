// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "CompatString.h"
#include <windows.h>

// Message delivery is explicit in Mainfrm.cpp and the resource dialog procedure.
#define DECLARE_DYNCREATE(...)
#define IMPLEMENT_DYNCREATE(...)
#ifdef DC_OPEN_EDITOR
#ifdef SubclassWindow
#undef SubclassWindow
#endif
#ifdef GetNextWindow
#undef GetNextWindow
#endif
#include "../editor/EditorMessages.h"
#else
#define DECLARE_MESSAGE_MAP()
#define BEGIN_MESSAGE_MAP(...)
#define END_MESSAGE_MAP()
#define ON_WM_DESTROY()
#define ON_WM_KEYDOWN()
#define ON_WM_TIMER()
#define ON_WM_LBUTTONDOWN()
#define ON_WM_LBUTTONDBLCLK()
#define ON_WM_MOUSEMOVE()
#define ON_WM_PAINT()
#endif

// The player has one frame and two resource dialogs. These adapters use
// the owning Win32 HWND directly and never participate in document/view routing.
#ifdef DC_OPEN_EDITOR
class CDC; class CFont; class CScrollBar; class CMenu; class CMFCDynamicLayout;
#endif
class CWnd {
public:
  HWND m_hWnd = nullptr;
#ifdef DC_OPEN_EDITOR
#include "../editor/EditorWindowMembers.inc"
#else
  virtual ~CWnd() = default;
#endif
  HWND GetSafeHwnd() const { return m_hWnd; }
  BOOL DestroyWindow() { return m_hWnd && ::DestroyWindow(m_hWnd); }
  BOOL ShowWindow(int show) { return ::ShowWindow(m_hWnd, show); }
  BOOL UpdateWindow() { return ::UpdateWindow(m_hWnd); }
  HWND SetFocus() { return ::SetFocus(m_hWnd); }
  BOOL SetWindowText(const char* text) { return ::SetWindowTextA(m_hWnd, text); }
  BOOL PostMessage(UINT msg, WPARAM wp=0, LPARAM lp=0) {
    return ::PostMessageA(m_hWnd, msg, wp, lp);
  }
  void Invalidate(BOOL erase=TRUE) { ::InvalidateRect(m_hWnd,nullptr,erase); }
};

#ifndef DC_OPEN_EDITOR
class CFrameWnd : public CWnd {
public:
  BOOL CreateEx(DWORD ex, const char* name, const char* title, DWORD style,
                int x, int y, int w, int h, HWND parent, HMENU menu);
protected:
  virtual BOOL PreCreateWindow(CREATESTRUCTA&) { return TRUE; }
  virtual LRESULT WindowProc(UINT msg, WPARAM wp, LPARAM lp) {
    return ::DefWindowProcA(m_hWnd, msg, wp, lp);
  }
  void OnDestroy() { ::PostQuitMessage(0); }
  void OnKeyDown(UINT,UINT,UINT) {}
  void OnTimer(UINT) {}
  void OnLButtonDown(UINT,POINT) {}
  void OnLButtonDblClk(UINT,POINT) {}
  void OnMouseMove(UINT,POINT) {}
  static LRESULT CALLBACK WindowEntry(HWND, UINT, WPARAM, LPARAM);
};

#endif // player frame

#ifdef DC_OPEN_EDITOR
#include "../editor/EditorGraphics.h"
class CClientDC : public CDC {
  HWND window_;
public:
  explicit CClientDC(CWnd* w):CDC(::GetDC(w?w->m_hWnd:nullptr)),window_(w?w->m_hWnd:nullptr){}
  ~CClientDC() { ::ReleaseDC(window_,Detach()); }
};
class CPaintDC : public CDC {
  HWND window_; PAINTSTRUCT paint_{};
public:
  explicit CPaintDC(CWnd* w):window_(w->m_hWnd){Attach(::BeginPaint(window_,&paint_));}
  ~CPaintDC(){::EndPaint(window_,&paint_);Detach();}
};
#else
class CPaintDC {
  HWND window_;
  PAINTSTRUCT paint_{};
  HDC dc_;
public:
  explicit CPaintDC(CWnd* window):window_(window->GetSafeHwnd()),dc_(::BeginPaint(window_, &paint_)) {}
  ~CPaintDC() { ::EndPaint(window_, &paint_); }
  HDC GetSafeHdc() const { return dc_; }
};

#endif
class CCommandLineInfo {
public:
  CString m_strFileName;
  virtual ~CCommandLineInfo() = default;
  virtual void ParseParam(const char* value, BOOL flag, BOOL) {
    if (!flag && m_strFileName.IsEmpty()) m_strFileName = value;
  }
};

class CWinApp
#ifdef DC_OPEN_EDITOR
  : public CWnd
#endif
{
  MSG lastMessage_{};
  int waitDepth_ = 0;
  HCURSOR savedCursor_ = nullptr;
public:
#ifdef DC_OPEN_EDITOR
  const char* m_lpCmdLine = "";
  int m_nCmdShow = SW_SHOWNORMAL;
  virtual BOOL InitInstance() { return TRUE; }
  virtual BOOL OnIdle(LONG) { return FALSE; }
  virtual void WinHelp(DWORD, UINT = HELP_CONTEXT) {}
#endif
  CWnd* m_pMainWnd = nullptr;
  virtual ~CWinApp() = default;
  static CWinApp*& Current() { static CWinApp* app=nullptr; return app; }
  void ParseCommandLine(CCommandLineInfo& info);
  BOOL PumpMessage();
  void DoWaitCursor(int change);
  virtual int ExitInstance() { return static_cast<int>(lastMessage_.wParam); }
};

CWnd* AfxGetMainWnd();
inline CWinApp* AfxGetApp() { return CWinApp::Current(); }
inline HINSTANCE AfxGetInstanceHandle() { return ::GetModuleHandleW(nullptr); }
inline HINSTANCE AfxGetResourceHandle() { return AfxGetInstanceHandle(); }
inline int AfxMessageBox(const char* text, UINT type=MB_OK, UINT=0) {
  return ::MessageBoxA(AfxGetMainWnd()->GetSafeHwnd(), text, "Dungeon Craft", type);
}

class CDataExchange {
public:
  HWND window;
  BOOL m_bSaveAndValidate;
#ifdef DC_OPEN_EDITOR
  CDataExchange(CWnd* wnd,BOOL save):window(wnd->m_hWnd),m_bSaveAndValidate(save){}
  CDataExchange(HWND wnd,BOOL save):window(wnd),m_bSaveAndValidate(save){}
  HWND lastControl = nullptr;
  HWND PrepareEditCtrl(int id) { return lastControl=::GetDlgItem(window,id); }
  void Fail();
#endif
};
void DDX_Text(CDataExchange* data, int id, CString& value);
void DDX_Check(CDataExchange* data, int id, int& value);

class CDialog : public CWnd {
  UINT resource_;
  CWnd* parent_;
#ifndef DC_OPEN_EDITOR
  CWnd child_;
#endif
  static INT_PTR CALLBACK DialogEntry(HWND, UINT, WPARAM, LPARAM);
protected:
  virtual BOOL OnInitDialog() { UpdateData(FALSE); return TRUE; }
#ifdef DC_OPEN_EDITOR
public:
  bool modeless_ = false;
  void SetDefID(UINT id){SendMessage(DM_SETDEFID,id);}
  virtual void OnOK();
  virtual void OnCancel();
  virtual void EndDialog(int result);
  virtual BOOL Create(UINT id,CWnd* parent=nullptr);
  LRESULT WindowProc(UINT message,WPARAM wp,LPARAM lp) override;
  BOOL UpdateData(BOOL save=TRUE);
  void EnableDynamicLayout(BOOL enable=TRUE);
  CMFCDynamicLayout* GetDynamicLayout();
protected:
#else
  virtual void OnOK() { if (UpdateData(TRUE)) ::EndDialog(m_hWnd,IDOK); }
#endif
  virtual void DoDataExchange(CDataExchange*) {}
  #ifndef DC_OPEN_EDITOR
  CWnd* GetDlgItem(int id) { child_.m_hWnd=::GetDlgItem(m_hWnd,id); return &child_; }
  #endif
  void GotoDlgCtrl(CWnd* child) { ::SendMessageA(m_hWnd,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(child->m_hWnd),TRUE); }
#ifndef DC_OPEN_EDITOR
  BOOL UpdateData(BOOL save) { CDataExchange data{m_hWnd,save}; DoDataExchange(&data); return TRUE; }
#endif
public:
  CDialog(UINT resource=0, CWnd* parent=nullptr):resource_(resource),parent_(parent) {}
  virtual INT_PTR DoModal();
};
#ifdef DC_OPEN_EDITOR
#include "../editor/EditorControls.h"
#endif


#ifdef DC_OPEN_EDITOR
#include "../editor/EditorHost.h"
#endif
