// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef DC_OPEN_EDITOR
#include "OpenPlatform.h"
#else
#include "CompatWindow.h"
#endif
#include "../../UAFWin/resource.h"
#include <shellapi.h>
#include <string>
#include <vector>

#ifndef DC_OPEN_EDITOR
LRESULT CALLBACK CFrameWnd::WindowEntry(HWND window, UINT message, WPARAM wp, LPARAM lp) {
  auto* frame = reinterpret_cast<CFrameWnd*>(::GetWindowLongPtrA(window,GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    frame = static_cast<CFrameWnd*>(reinterpret_cast<CREATESTRUCTA*>(lp)->lpCreateParams);
    frame->m_hWnd = window;
    ::SetWindowLongPtrA(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(frame));
  }
  if (!frame) return ::DefWindowProcA(window,message,wp,lp);
  LRESULT result = frame->WindowProc(message,wp,lp);
  if (message == WM_NCDESTROY) {
    ::SetWindowLongPtrA(window,GWLP_USERDATA,0);
    frame->m_hWnd=nullptr;
  }
  return result;
}

BOOL CFrameWnd::CreateEx(DWORD ex, const char* name, const char* title, DWORD style,
                         int x, int y, int w, int h, HWND parent, HMENU menu) {
  auto instance = AfxGetInstanceHandle();
  CREATESTRUCTA cs{this, instance, menu, parent, h, w, y, x,
                   static_cast<LONG>(style), title, name, ex};
  if (!PreCreateWindow(cs)) return FALSE;
  WNDCLASSEXA wc{};
  wc.cbSize=sizeof(wc);
  wc.style=CS_DBLCLKS|CS_OWNDC;
  wc.lpfnWndProc=WindowEntry;
  wc.hInstance=instance;
  wc.hCursor=::LoadCursor(nullptr,IDC_ARROW);
  wc.hbrBackground=static_cast<HBRUSH>(::GetStockObject(BLACK_BRUSH));
  wc.lpszClassName=cs.lpszClass;
  wc.hIcon=::LoadIconA(instance,MAKEINTRESOURCEA(IDI_ICON2));
  if (!::RegisterClassExA(&wc) && ::GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return FALSE;
  return ::CreateWindowExA(cs.dwExStyle,cs.lpszClass,cs.lpszName,cs.style,cs.x,cs.y,cs.cx,cs.cy,
                           cs.hwndParent,cs.hMenu,cs.hInstance,this)!=nullptr;
}

#endif // player frame

CWnd* AfxGetMainWnd() {
  static CWnd empty;
  CWinApp* app=CWinApp::Current();
  return app && app->m_pMainWnd ? app->m_pMainWnd : &empty;
}

void CWinApp::ParseCommandLine(CCommandLineInfo& options) {
  int argc=0;
  auto args=::CommandLineToArgvW(::GetCommandLineW(),&argc);
  if (!args) return;
  for (int i=1;i<argc;++i) {
    int count=::WideCharToMultiByte(CP_ACP,0,args[i],-1,nullptr,0,nullptr,nullptr);
    if (!count) continue;
    std::vector<char> value(static_cast<size_t>(count));
    if (!::WideCharToMultiByte(CP_ACP,0,args[i],-1,value.data(),count,nullptr,nullptr)) continue;
    bool flag=value[0]=='-' || value[0]=='/';
    options.ParseParam(value.data()+(flag?1:0),flag,i+1==argc);
  }
  ::LocalFree(args);
}

BOOL CWinApp::PumpMessage() {
  int rc=::GetMessageA(&lastMessage_,nullptr,0,0);
  if (rc<=0) return FALSE;
  ::TranslateMessage(&lastMessage_);
  ::DispatchMessageA(&lastMessage_);
  return TRUE;
}

void CWinApp::DoWaitCursor(int change) {
  if (change>0 && waitDepth_++==0) savedCursor_=::SetCursor(::LoadCursor(nullptr,IDC_WAIT));
  if (change<0 && waitDepth_>0 && --waitDepth_==0) ::SetCursor(savedCursor_);
}

#ifndef DC_OPEN_EDITOR
INT_PTR CDialog::DoModal() {
  return ::DialogBoxParamA(AfxGetResourceHandle(),MAKEINTRESOURCEA(resource_),
                           parent_ ? parent_->m_hWnd : AfxGetMainWnd()->m_hWnd,
                           DialogEntry,reinterpret_cast<LPARAM>(this));
}

INT_PTR CALLBACK CDialog::DialogEntry(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
  auto* self=reinterpret_cast<CDialog*>(::GetWindowLongPtrA(window,DWLP_USER));
  if (msg==WM_INITDIALOG) {
    self=reinterpret_cast<CDialog*>(lp);
    self->m_hWnd=window;
    ::SetWindowLongPtrA(window,DWLP_USER,reinterpret_cast<LONG_PTR>(self));
    return self->OnInitDialog();
  }
  if (!self) return FALSE;
  if (msg==WM_COMMAND && LOWORD(wp)==IDOK) { self->OnOK(); return TRUE; }
  if (msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)) {
    ::EndDialog(window,IDCANCEL);
    return TRUE;
  }
  if (msg==WM_NCDESTROY) self->m_hWnd=nullptr;
  return FALSE;
}

#endif
void DDX_Text(CDataExchange* data, int id, CString& value) {
#ifdef DC_OPEN_EDITOR
  HWND item=data->PrepareEditCtrl(id);
#else
  HWND item=::GetDlgItem(data->window,id);
#endif
  if (data->m_bSaveAndValidate) {
    int count=::GetWindowTextLengthA(item);
    std::vector<char> text(static_cast<size_t>(count)+1);
    ::GetWindowTextA(item,text.data(),count+1);
    value=text.data();
  } else ::SetWindowTextA(item,value);
}

void DDX_Check(CDataExchange* data, int id, int& value) {
  if (data->m_bSaveAndValidate) value=::IsDlgButtonChecked(data->window,id);
  else ::CheckDlgButton(data->window,id,value);
}
