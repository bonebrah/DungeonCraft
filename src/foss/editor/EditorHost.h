// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "EditorResourceIds.h"
#include "EditorDockBar.h"
#include <commctrl.h>

class CObject;
class CDocument;
class CFrameWnd;

class CView : public CDialog {
protected:
  explicit CView(UINT id) : CDialog(id) {}
  virtual void OnUpdate(CView*, LPARAM, CObject*) { Invalidate(FALSE); }
  friend class CDocument;
public:
  CDocument* m_pDocument = nullptr;
  virtual void OnInitialUpdate() {}
  void OnActivateView(BOOL active,CView*,CView*) { if (active && !::IsChild(m_hWnd,::GetFocus())) ::SetFocus(m_hWnd); }
};
class CDocument : public CWnd {
public:
  CView* view = nullptr;
  void UpdateAllViews(CView* sender, LPARAM hint=0, CObject* data=nullptr) {
    if (view && sender != view) view->OnUpdate(sender,hint,data);
  }
};

class CFormView : public CView {
  UINT template_;
  SIZE content_{};
  POINT origin_{};
  bool updatingBars_ = false;
  void SetOrigin(int x,int y);
  void Scroll(UINT axis,UINT code);
protected:
  explicit CFormView(UINT id) : CView(id), template_(id) {}
  void OnSize(UINT,int,int);
  void OnHScroll(UINT code,UINT,CScrollBar* bar) { if (!bar) Scroll(SB_HORZ,code); }
  void OnVScroll(UINT code,UINT,CScrollBar* bar) { if (!bar) Scroll(SB_VERT,code); }
public:
  // This child hosts a permanent document view. Enter and Escape belong
  // to its controls; they must never close the workspace as a modal dialog.
  void OnOK() override {}
  void OnCancel() override {}
  BOOL CreateView(CFrameWnd& frame);
  CFrameWnd* GetParentFrame() const;
  CSize GetTotalSize() const { return CSize(content_.cx,content_.cy); }
  CPoint GetScrollPosition() const { return CPoint(origin_); }
  void SetScrollSizes(int,CSize size);
};

class CFrameWnd : public CWnd {
  static LRESULT CALLBACK Entry(HWND, UINT, WPARAM, LPARAM);
  HACCEL accelerators_=nullptr;
  CFormView* view_=nullptr;
  dc::editor::DockBar dock_;
protected:
  virtual BOOL PreCreateWindow(CREATESTRUCTA&) { return TRUE; }
  LRESULT WindowProc(UINT,WPARAM,LPARAM) override;
  int OnCreate(LPCREATESTRUCT) { return 0; }
  void OnHelpFinder();
  void OnContextHelp() { OnHelpFinder(); }
  void OnHelp() { OnHelpFinder(); }
public:
  BOOL CreateFrame(UINT resource);
  bool AttachToolbar(HWND toolbar) { return dock_.Attach(m_hWnd,toolbar); }
  void SaveToolbarPlacement() { dock_.Save(); }
  BOOL AttachView(CFormView& view,CDocument& doc);
  void RecalcLayout();
  void RefreshCommands();
  BOOL TranslateEditorInput(MSG& message);
  CView* GetActiveView() const { return view_; }
  BOOL GetWindowPlacement(WINDOWPLACEMENT* p) const { return ::GetWindowPlacement(m_hWnd,p); }
  BOOL SetWindowPlacement(const WINDOWPLACEMENT* p) { return ::SetWindowPlacement(m_hWnd,p); }
};

class CToolBar : public CWnd {
public:
  BOOL CreateEx(CWnd* parent, DWORD toolbarStyle, DWORD windowStyle);
  BOOL SetButtons(const UINT* ids,int count);
  BOOL SetButtonText(int index,const char* text);
  void SetSizes(CSize button,CSize image);
  CToolBar& GetToolBarCtrl() { return *this; }
  void SetImageList(CImageList* list);
  void SetMaxTextRows(int rows) { ::SendMessage(m_hWnd,TB_SETMAXTEXTROWS,rows,0); }
};
class CStatusBar : public CWnd {
public:
  BOOL Create(CWnd* parent);
  BOOL SetIndicators(const UINT*,int count);
  void SetPaneText(int pane,const char* text) { ::SendMessageA(m_hWnd,SB_SETTEXTA,pane,reinterpret_cast<LPARAM>(text)); }
  static void Arrange(HWND bar);
};

class CWaitCursor {
public:
  CWaitCursor() { AfxGetApp()->DoWaitCursor(1); }
  ~CWaitCursor() { AfxGetApp()->DoWaitCursor(-1); }
  CWaitCursor(const CWaitCursor&)=delete;
};

#ifndef HID_BASE_RESOURCE
#define HID_BASE_RESOURCE 0x20000
#endif
