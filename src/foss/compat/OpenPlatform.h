// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#ifdef DC_OPEN_EDITOR
#include <commdlg.h>
#undef GetFileTitle // Keep the archive method name independent of common-dialog header order.
#endif
#include <mmsystem.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <tchar.h>
#include <process.h>
#include <direct.h>
#include <io.h>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstring>
#include <limits>
#include <mutex>
#include <utility>
#include <type_traits>
#include <cstdio>

// Legacy rules compare values with mixed integer widths. Evaluate each operand once.
template<class A, class B> inline auto min(A a, B b) -> std::common_type_t<A, B> { return a < b ? a : b; }
template<class A, class B> inline auto max(A a, B b) -> std::common_type_t<A, B> { return a > b ? a : b; }

struct CPoint : POINT {
  CPoint(LONG px = 0, LONG py = 0) : POINT{px, py} {}
  CPoint(POINT p) : POINT(p) {}
  bool operator==(POINT p) const { return x == p.x && y == p.y; }
  bool operator!=(POINT p) const { return !(*this == p); }
};
struct CSize : SIZE {
  CSize(LONG w = 0, LONG h = 0) : SIZE{w, h} {}
  bool operator==(SIZE size) const { return cx==size.cx && cy==size.cy; }
  CSize operator+(SIZE size) const { return CSize(cx+size.cx,cy+size.cy); }
  CSize operator-(SIZE size) const { return CSize(cx-size.cx,cy-size.cy); }
};
struct CRect : RECT {
  CRect() : RECT{} {}
  CRect(RECT r) : RECT(r) {}
  CRect(POINT origin,SIZE size) : RECT{origin.x,origin.y,origin.x+size.cx,origin.y+size.cy} {}
  CRect(int l, int t, int r, int b) : RECT{l,t,r,b} {}
  operator RECT*() { return this; }
  operator const RECT*() const { return this; }
  int Width() const { return right-left; }
  int Height() const { return bottom-top; }
  void SetRectEmpty() { ::SetRectEmpty(this); }
  BOOL UnionRect(const RECT* a, const RECT* b) { return ::UnionRect(this,a,b); }
  CSize Size() const { return CSize(Width(),Height()); }
  BOOL IsRectEmpty() const { return ::IsRectEmpty(this); }
  BOOL IntersectRect(const RECT* a,const RECT* b){return ::IntersectRect(this,a,b);}
  void DeflateRect(int l,int t,int r,int b) { left+=l; top+=t; right-=r; bottom-=b; }
  void DeflateRect(int x,int y){::InflateRect(this,-x,-y);}
  void InflateRect(int x,int y){::InflateRect(this,x,y);}
  void OffsetRect(int x,int y){::OffsetRect(this,x,y);}
  void OffsetRect(POINT p){OffsetRect(p.x,p.y);}
  void SetRect(int l,int t,int r,int b){::SetRect(this,l,t,r,b);}
  CPoint TopLeft() const {return CPoint(left,top);}
  CPoint BottomRight() const {return CPoint(right,bottom);}
  BOOL PtInRect(POINT p) const { return ::PtInRect(this,p); }
};

class CCriticalSection {
  CRITICAL_SECTION section_;
public:
  CCriticalSection() { InitializeCriticalSection(&section_); }
  ~CCriticalSection() { DeleteCriticalSection(&section_); }
  CCriticalSection(const CCriticalSection&) = delete;
  BOOL Lock() { EnterCriticalSection(&section_); return TRUE; }
  BOOL Unlock() { LeaveCriticalSection(&section_); return TRUE; }
};
class CSingleLock {
  CCriticalSection* section_;
  bool held_ = false;
public:
  explicit CSingleLock(CCriticalSection* section, BOOL acquire = FALSE) : section_(section) { if (acquire) Lock(); }
  ~CSingleLock() { Unlock(); }
  CSingleLock(const CSingleLock&) = delete;
  BOOL Lock() { if (!held_) held_ = section_->Lock() != FALSE; return held_; }
  BOOL Unlock() { if (held_) { section_->Unlock(); held_=false; } return TRUE; }
};

#ifndef ASSERT
#define ASSERT(e) assert(e)
#endif
#define _ASSERT(e) assert(e)
#define VERIFY(e) ((void)(e))
#define TRACE(...) ((void)0)
#define ASSERT_VALID(e) ASSERT(e)
#define afx_msg
#define AFXAPI
#define AFX_CDECL __cdecl
#include "CompatCore.h"
#include "CompatArchive.h"
#include "CompatWindow.h"
