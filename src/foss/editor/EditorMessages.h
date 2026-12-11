// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Each dialog routes its own commands. Declining a message continues in its
// declared base class and ultimately in the native dialog or control procedure.
#define DECLARE_MESSAGE_MAP() public: bool RouteMessage(UINT,WPARAM,LPARAM,LRESULT&) override;
#define BEGIN_MESSAGE_MAP(cls,base) bool cls::RouteMessage(UINT message,WPARAM wp,LPARAM lp,LRESULT& result) { using RouteBase=base;
#define END_MESSAGE_MAP() return RouteBase::RouteMessage(message,wp,lp,result); }
#define DC_COMMAND(code,id,fn) if(message==WM_COMMAND && LOWORD(wp)==(id) && HIWORD(wp)==(code)){fn();result=0;return true;}
#define ON_BN_CLICKED(id,fn) DC_COMMAND(BN_CLICKED,id,fn)
#define ON_EN_CHANGE(id,fn) DC_COMMAND(EN_CHANGE,id,fn)
#define ON_EN_KILLFOCUS(id,fn) DC_COMMAND(EN_KILLFOCUS,id,fn)
#define ON_CBN_DROPDOWN(id,fn) DC_COMMAND(CBN_DROPDOWN,id,fn)
#define ON_CBN_KILLFOCUS(id,fn) DC_COMMAND(CBN_KILLFOCUS,id,fn)
#define ON_CBN_SELCHANGE(id,fn) DC_COMMAND(CBN_SELCHANGE,id,fn)
#define ON_LBN_SETFOCUS(id,fn) DC_COMMAND(LBN_SETFOCUS,id,fn)
#define ON_LBN_SELCHANGE(id,fn) DC_COMMAND(LBN_SELCHANGE,id,fn)
#define ON_LBN_DBLCLK(id,fn) DC_COMMAND(LBN_DBLCLK,id,fn)
#define ON_COMMAND(id,fn) if(message==WM_COMMAND && LOWORD(wp)==(id) && HIWORD(wp)<=1){fn();result=0;return true;}
#define ON_NOTIFY(code_,id,fn) if(message==WM_NOTIFY && lp && reinterpret_cast<NMHDR*>(lp)->idFrom==(id) && reinterpret_cast<NMHDR*>(lp)->code==(code_)){fn(reinterpret_cast<NMHDR*>(lp),&result);return true;}
#define ON_UPDATE_COMMAND_UI(id,fn) if(message==DC_WM_UPDATE_COMMAND_UI && wp==(id)){fn(reinterpret_cast<CCmdUI*>(lp));return true;}
#define ON_MESSAGE(id,fn) if(message==(id)){result=fn(wp,lp);return true;}
#define DC_VOID_WM(msg,call) if(message==(msg)){call;result=0;return true;}
#define ON_WM_DESTROY() DC_VOID_WM(WM_DESTROY,OnDestroy())
#define ON_WM_NCDESTROY() DC_VOID_WM(WM_NCDESTROY,OnNcDestroy())
#define ON_WM_CLOSE() DC_VOID_WM(WM_CLOSE,OnClose())
#define ON_WM_KEYDOWN() DC_VOID_WM(WM_KEYDOWN,OnKeyDown(UINT(wp),LOWORD(lp),HIWORD(lp)))
#define ON_WM_TIMER() DC_VOID_WM(WM_TIMER,OnTimer(wp))
#define DC_POINT CPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp))
#define ON_WM_LBUTTONDOWN() DC_VOID_WM(WM_LBUTTONDOWN,OnLButtonDown(UINT(wp),DC_POINT))
#define ON_WM_LBUTTONDBLCLK() DC_VOID_WM(WM_LBUTTONDBLCLK,OnLButtonDblClk(UINT(wp),DC_POINT))
#define ON_WM_LBUTTONUP() DC_VOID_WM(WM_LBUTTONUP,OnLButtonUp(UINT(wp),DC_POINT))
#define ON_WM_RBUTTONDOWN() DC_VOID_WM(WM_RBUTTONDOWN,OnRButtonDown(UINT(wp),DC_POINT))
#define ON_WM_RBUTTONUP() DC_VOID_WM(WM_RBUTTONUP,OnRButtonUp(UINT(wp),DC_POINT))
#define ON_WM_MOUSEMOVE() DC_VOID_WM(WM_MOUSEMOVE,OnMouseMove(UINT(wp),DC_POINT))
#define ON_WM_PAINT() DC_VOID_WM(WM_PAINT,OnPaint())
#define ON_WM_SIZE() DC_VOID_WM(WM_SIZE,OnSize(UINT(wp),LOWORD(lp),HIWORD(lp)))
#define ON_WM_MOVE() DC_VOID_WM(WM_MOVE,OnMove(GET_X_LPARAM(lp),GET_Y_LPARAM(lp)))
#define ON_WM_CREATE() if(message==WM_CREATE){result=OnCreate(reinterpret_cast<LPCREATESTRUCT>(lp));return true;}
#define ON_WM_KILLFOCUS() DC_VOID_WM(WM_KILLFOCUS,OnKillFocus(CWnd::FromHandle(reinterpret_cast<HWND>(wp))))
#define ON_WM_HSCROLL() DC_VOID_WM(WM_HSCROLL,OnHScroll(LOWORD(wp),HIWORD(wp),reinterpret_cast<CScrollBar*>(CWnd::FromHandle(reinterpret_cast<HWND>(lp)))))
#define ON_WM_VSCROLL() DC_VOID_WM(WM_VSCROLL,OnVScroll(LOWORD(wp),HIWORD(wp),reinterpret_cast<CScrollBar*>(CWnd::FromHandle(reinterpret_cast<HWND>(lp)))))
#define ON_WM_ERASEBKGND() if(message==WM_ERASEBKGND){CDC dc(reinterpret_cast<HDC>(wp));result=OnEraseBkgnd(&dc);return true;}
#define ON_WM_CTLCOLOR() if(message>=WM_CTLCOLORMSGBOX && message<=WM_CTLCOLORSTATIC){CDC dc(reinterpret_cast<HDC>(wp));result=reinterpret_cast<LRESULT>(OnCtlColor(&dc,CWnd::FromHandle(reinterpret_cast<HWND>(lp)),message-WM_CTLCOLORMSGBOX));return result!=0;}
#define ON_WM_DRAWITEM() DC_VOID_WM(WM_DRAWITEM,OnDrawItem(int(wp),reinterpret_cast<DRAWITEMSTRUCT*>(lp)))
#define ON_WM_HELPINFO() if(message==WM_HELP){result=OnHelpInfo(reinterpret_cast<HELPINFO*>(lp));return true;}
#define DECLARE_DYNAMIC(...)
#define IMPLEMENT_DYNAMIC(...)
constexpr UINT DC_WM_UPDATE_COMMAND_UI=WM_APP+0x131;
