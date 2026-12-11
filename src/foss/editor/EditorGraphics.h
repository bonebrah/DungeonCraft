// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <cstring>
#include <memory>
#include <type_traits>

template<class Handle> class EditorGdiObject {
protected:
  bool owned_ = false;
public:
  Handle m_hObject = nullptr;
  EditorGdiObject() = default;
  EditorGdiObject(const EditorGdiObject&)=delete;
  virtual ~EditorGdiObject(){ DeleteObject(); }
  bool DeleteObject(){bool ok=!owned_ || !m_hObject || ::DeleteObject(m_hObject); owned_=false; m_hObject=nullptr; return ok;}
  bool Attach(Handle h){DeleteObject();m_hObject=h;owned_=h!=nullptr;return owned_;}
  Handle Detach(){owned_=false;auto h=m_hObject;m_hObject=nullptr;return h;}
  void Borrow(Handle h){DeleteObject();m_hObject=h;}
  operator Handle() const { return m_hObject; }
  Handle GetSafeHandle() const { return m_hObject; }
};
class CFont : public EditorGdiObject<HFONT> {
public:
  BOOL CreateFontIndirect(const LOGFONT* f){return Attach(::CreateFontIndirect(f));}
  BOOL CreatePointFont(int tenths,const char* face,CDC* dc=nullptr);
  int GetLogFont(LOGFONT* f) const {return ::GetObject(m_hObject,sizeof(*f),f);}
};
class CBrush : public EditorGdiObject<HBRUSH> {
public:
  CBrush()=default; explicit CBrush(COLORREF color){CreateSolidBrush(color);}
  BOOL CreateSolidBrush(COLORREF color){return Attach(::CreateSolidBrush(color));}
};
class CPen : public EditorGdiObject<HPEN> {
public:
  CPen()=default; CPen(int style,int w,COLORREF color){Attach(::CreatePen(style,w,color));}
};
class CBitmap : public EditorGdiObject<HBITMAP> {
public:
  BOOL LoadBitmap(UINT id){return Attach(::LoadBitmapA(::GetModuleHandle(nullptr),MAKEINTRESOURCEA(id)));}
};
class CDC {
  bool owned_ = false;
public:
  HDC m_hDC = nullptr;
  CDC()=default; explicit CDC(HDC h):m_hDC(h){} CDC(const CDC&)=delete;
  virtual ~CDC(){if(owned_ && m_hDC)::DeleteDC(m_hDC);}
  static CDC* FromHandle(HDC h){static thread_local CDC obj;obj.m_hDC=h;return h?&obj:nullptr;}
  BOOL Attach(HDC h){m_hDC=h;return h!=nullptr;}
  HDC Detach(){owned_=false;auto h=m_hDC;m_hDC=nullptr;return h;}
  HDC GetSafeHdc() const {return m_hDC;}
  BOOL CreateCompatibleDC(CDC* other){m_hDC=::CreateCompatibleDC(other?other->m_hDC:nullptr);return owned_=m_hDC!=nullptr;}
  int SaveDC(){return ::SaveDC(m_hDC);}
  BOOL RestoreDC(int id){return ::RestoreDC(m_hDC,id);}
  int GetDeviceCaps(int n) const {return ::GetDeviceCaps(m_hDC,n);}
  int GetClipBox(RECT* r) const {return ::GetClipBox(m_hDC,r);}
  int SetBkMode(int n){return ::SetBkMode(m_hDC,n);}
  int SetMapMode(int n){return ::SetMapMode(m_hDC,n);}
  COLORREF SetBkColor(COLORREF color){return ::SetBkColor(m_hDC,color);}
  COLORREF SetTextColor(COLORREF color){return ::SetTextColor(m_hDC,color);}
  BOOL GetTextMetrics(TEXTMETRIC* m){return ::GetTextMetrics(m_hDC,m);}
  CSize GetTextExtent(const char* s,int n=-1){SIZE v{};::GetTextExtentPoint32A(m_hDC,s,n<0?int(strlen(s)):n,&v);return CSize(v.cx,v.cy);}
  int GetTextFace(int n,char* name){return ::GetTextFaceA(m_hDC,n,name);}
  void FillSolidRect(const RECT* rect,COLORREF c){HBRUSH b=::CreateSolidBrush(c);::FillRect(m_hDC,rect,b);::DeleteObject(b);}
  int FillRect(const RECT* rect,CBrush* b){return ::FillRect(m_hDC,rect,b->m_hObject);}
  void FillSolidRect(int x,int y,int w,int h,COLORREF c){RECT r{x,y,x+w,y+h};FillSolidRect(&r,c);}
  void Draw3dRect(const RECT* r,COLORREF light,COLORREF dark){FillSolidRect(r->left,r->top,r->right-r->left,1,light);FillSolidRect(r->left,r->top,1,r->bottom-r->top,light);FillSolidRect(r->left,r->bottom-1,r->right-r->left,1,dark);FillSolidRect(r->right-1,r->top,1,r->bottom-r->top,dark);}
  int DrawText(const char* s,int n,RECT* r,UINT flags){return ::DrawTextA(m_hDC,s,n,r,flags);}
  int DrawText(const CString& s,RECT* r,UINT flags){return DrawText(s,s.GetLength(),r,flags);}
  BOOL MoveTo(int x,int y){return ::MoveToEx(m_hDC,x,y,nullptr);}
  BOOL MoveTo(POINT p){return MoveTo(p.x,p.y);}
  BOOL LineTo(int x,int y){return ::LineTo(m_hDC,x,y);}
  BOOL LineTo(POINT p){return LineTo(p.x,p.y);}
  BOOL PatBlt(int x,int y,int w,int h,DWORD rop){return ::PatBlt(m_hDC,x,y,w,h,rop);}
  template<class T> T* SelectObject(T* p){using H=decltype(p->m_hObject);auto h=reinterpret_cast<H>(::SelectObject(m_hDC,p->m_hObject)); static thread_local T last;last.Borrow(h);return &last;}
};
