// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later

  virtual ~CWnd();
  void SetRedraw(BOOL enable=TRUE){SendMessage(WM_SETREDRAW,enable);}
  BOOL OpenClipboard(){return ::OpenClipboard(m_hWnd);}
  BOOL ValidateRect(const RECT* rect){return ::ValidateRect(m_hWnd,rect);}
  BOOL SetForegroundWindow(){return ::SetForegroundWindow(m_hWnd);}
  virtual bool ReflectNotify(NMHDR*,LRESULT&){return false;}
  virtual bool RouteMessage(UINT,WPARAM,LPARAM,LRESULT&) { return false; }
  virtual LRESULT WindowProc(UINT,WPARAM,LPARAM);
  virtual BOOL OnCommand(WPARAM,LPARAM);
  virtual BOOL PreTranslateMessage(MSG*) { return FALSE; }
  virtual void PreSubclassWindow() {}
  virtual void PostNcDestroy() {}
  virtual void OnDestroy() {}
  virtual void OnTimer(UINT_PTR) {}
  virtual void OnDrawItem(int,LPDRAWITEMSTRUCT) {}
  virtual void OnSize(UINT,int,int) {}
  virtual void OnLButtonDown(UINT,POINT) {}
  virtual void OnLButtonUp(UINT,POINT) {}
  virtual void OnLButtonDblClk(UINT,POINT) {}
  virtual void OnRButtonDown(UINT,POINT) {}
  virtual void OnRButtonUp(UINT,POINT) {}
  virtual void OnMouseMove(UINT,POINT) {}
  virtual void OnMove(int,int) {}
  virtual void OnKillFocus(CWnd*) {}
  virtual void OnHScroll(UINT,UINT,CScrollBar*) {}
  virtual void OnVScroll(UINT,UINT,CScrollBar*) {}
  HBRUSH OnCtlColor(CDC*,CWnd*,UINT);
  BOOL OnEraseBkgnd(CDC*);
  BOOL SubclassWindow(HWND handle);
  BOOL SubclassDlgItem(UINT id,CWnd* parent) { return SubclassWindow(::GetDlgItem(parent->m_hWnd,id)); }
  static CWnd* FromHandle(HWND);
  static CWnd* FromHandlePermanent(HWND);
  CWnd* GetDlgItem(int id) const { return FromHandle(::GetDlgItem(m_hWnd,id)); }
  CWnd* GetParent() const { return FromHandle(::GetParent(m_hWnd)); }
  CWnd* GetWindow(UINT cmd) const { return FromHandle(::GetWindow(m_hWnd,cmd)); }
  CWnd* GetNextWindow(UINT cmd=GW_HWNDNEXT) const { return GetWindow(cmd); }
  int GetDlgCtrlID() const { return ::GetDlgCtrlID(m_hWnd); }
  BOOL EnableWindow(BOOL enable=TRUE) { return ::EnableWindow(m_hWnd,enable); }
  BOOL IsWindowEnabled() const { return ::IsWindowEnabled(m_hWnd); }
  BOOL IsWindowVisible() const { return ::IsWindowVisible(m_hWnd); }
  void GetWindowText(CString&) const;
  int GetWindowText(char* buf,int count) const { return ::GetWindowTextA(m_hWnd,buf,count); }
  int GetWindowTextLength() const { return ::GetWindowTextLengthA(m_hWnd); }
  void SetDlgItemText(int id,const char* v) { ::SetDlgItemTextA(m_hWnd,id,v); }
  void GetDlgItemText(int id,CString& v) const;
  int GetDlgItemText(int id,char* buf,int n) const { return ::GetDlgItemTextA(m_hWnd,id,buf,n); }
  void SetDlgItemInt(int id,UINT n,BOOL sign=TRUE) { ::SetDlgItemInt(m_hWnd,id,n,sign); }
  UINT GetDlgItemInt(int id,BOOL* good=nullptr,BOOL sign=TRUE) const { return ::GetDlgItemInt(m_hWnd,id,good,sign); }
  UINT IsDlgButtonChecked(int id) const { return ::IsDlgButtonChecked(m_hWnd,id); }
  void CheckDlgButton(int id,UINT check) { ::CheckDlgButton(m_hWnd,id,check); }
  void CheckRadioButton(int first,int last,int id) { ::CheckRadioButton(m_hWnd,first,last,id); }
  LRESULT SendMessage(UINT msg,WPARAM wp=0,LPARAM lp=0) const { return ::SendMessageA(m_hWnd,msg,wp,lp); }
  LRESULT SendDlgItemMessage(int id,UINT msg,WPARAM wp=0,LPARAM lp=0) { return ::SendDlgItemMessageA(m_hWnd,id,msg,wp,lp); }
  DWORD GetStyle() const { return DWORD(::GetWindowLongPtrA(m_hWnd,GWL_STYLE)); }
  BOOL ModifyStyle(DWORD remove,DWORD add,UINT flags=0);
  void SetFont(CFont* font,BOOL redraw=TRUE);
  CFont* GetFont();
  CDC* GetDC(); int ReleaseDC(CDC*);
  void GetWindowRect(RECT* r) const { ::GetWindowRect(m_hWnd,r); }
  void GetClientRect(RECT* r) const { ::GetClientRect(m_hWnd,r); }
  void ScreenToClient(POINT* p) const { ::ScreenToClient(m_hWnd,p); }
  void ScreenToClient(RECT* r) const { ::MapWindowPoints(nullptr,m_hWnd,reinterpret_cast<POINT*>(r),2); }
  void ClientToScreen(POINT* p) const { ::ClientToScreen(m_hWnd,p); }
  void ClientToScreen(RECT* r) const { ::MapWindowPoints(m_hWnd,nullptr,reinterpret_cast<POINT*>(r),2); }
  BOOL MoveWindow(int x,int y,int w,int h,BOOL draw=TRUE) { return ::MoveWindow(m_hWnd,x,y,w,h,draw); }
  BOOL MoveWindow(const RECT* r,BOOL draw=TRUE) { return MoveWindow(r->left,r->top,r->right-r->left,r->bottom-r->top,draw); }
  BOOL SetWindowPos(const CWnd* after,int x,int y,int w,int h,UINT flags);
  void CenterWindow(CWnd* parent=nullptr);
  BOOL RedrawWindow(const RECT* r=nullptr,HRGN region=nullptr,UINT flags=RDW_INVALIDATE|RDW_UPDATENOW|RDW_ERASE) { return ::RedrawWindow(m_hWnd,r,region,flags); }
  void InvalidateRect(const RECT* r,BOOL erase=TRUE) { ::InvalidateRect(m_hWnd,r,erase); }
  UINT_PTR SetTimer(UINT_PTR id,UINT ms,TIMERPROC proc=nullptr) { return ::SetTimer(m_hWnd,id,ms,proc); }
  BOOL KillTimer(UINT_PTR id) { return ::KillTimer(m_hWnd,id); }
  int MessageBox(const char* text,const char* title=nullptr,UINT type=MB_OK) { return ::MessageBoxA(m_hWnd,text,title,type); }
  BOOL LockWindowUpdate() {return ::LockWindowUpdate(m_hWnd);}
  void UnlockWindowUpdate() {::LockWindowUpdate(nullptr);}
  void SetCapture() {::SetCapture(m_hWnd);}
  operator HWND() const { return m_hWnd; }
  static CWnd wndTop,wndBottom,wndTopMost,wndNoTopMost;
