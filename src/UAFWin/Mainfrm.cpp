// Modified 2026-12-09 for the independent LLVM-MinGW player migration.
/******************************************************************************
* Filename: Mainfrm.cpp
* Copyright (c) 2000, UAF Development Team (email CocoaSpud@hotmail.com)
*
* This program is free software; you can redistribute it and/or
* modify it under the terms of the GNU General Public License
* as published by the Free Software Foundation; either version 2
* of the License, or (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
******************************************************************************/

#include "..\Shared\stdafx.h"

#include "Dungeon.h"
#include "GetInput.h"
#include "CProcInp.h"
#include "MainFrm.h"
#include "SoundMgr.h"
#include "Graphics.h"
#include "PlayerDisplay.h"
#include "MouseThread.h"

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWnd)

// Activation and window/viewport changes can move the game beneath a
// stationary pointer without delivering WM_MOUSEMOVE.
static void RefreshPlayerCursor(HWND window)
{
  if (!UseCustomCursor) return;
  POINT point;
  RECT client;
  if (bActive && IsWindowEnabled(window) && !IsIconic(window) && GetCursorPos(&point)
      && WindowFromPoint(point) == window && ScreenToClient(window, &point)
      && GetClientRect(window, &client) && PtInRect(&client, point))
  {
    if (PlayerDisplayToGame(window, point))
    {
      SetCursor(NULL);
      MouseRender.OnMouseMove(point.x, point.y);
      return;
    }
    SetCursor(LoadCursor(NULL, IDC_ARROW));
  }
  MouseRender.OnMouseMove(-32, -32);
}

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
	//{{AFX_MSG_MAP(CMainFrame)
	ON_WM_DESTROY()
	ON_WM_KEYDOWN()
	ON_WM_TIMER()
	ON_WM_LBUTTONDOWN()
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONDBLCLK()
  ON_WM_PAINT()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CMainFrame construction/destruction

CMainFrame::CMainFrame() : winClassName(""), trackingMouse(false)
{



}

CMainFrame::~CMainFrame()
{
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs)
{

  winClassName = "DungeonCraft.Player";





  cs.lpszClass = winClassName;
  cs.lpszName = "Dungeon Craft";
  cs.style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
  cs.dwExStyle &= ~WS_EX_TOPMOST;
  return TRUE;
}

// CMainFrame diagnostics

#ifdef _DEBUG
void CMainFrame::AssertValid() const
{
	CFrameWnd::AssertValid();
}

void CMainFrame::Dump(CDumpContext& dc) const
{
	CFrameWnd::Dump(dc);
}

#endif //_DEBUG

/////////////////////////////////////////////////////////////////////////////
// CMainFrame message handlers


void CMainFrame::OnDestroy() 
{
	PlayerDisplay::Close(m_hWnd);
  CFrameWnd::OnDestroy();
	WriteDebugString("Processing WM_DESTROY\n");
}

void CMainFrame::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags) 
{
	//ProcInput.KeyPressed(nChar);
  if (nChar != VK_SHIFT)
  { //Skip shifts...makes breakpoints impossible!
    nChar &= 0xff;
    if (GetKeyState(VK_SHIFT) & 0x80000000) nChar |= (SHIFT_KEY<<8);
    inputQueue.OnKeyDown(nChar);
  };
	CFrameWnd::OnKeyDown(nChar, nRepCnt, nFlags);
}



void CMainFrame::OnTimer(UINT nIDEvent) 
{
  //WriteDebugString("Rcvd timer %u\n", nIDEvent);
  //KillTimer(nIDEvent);
  //ProcInput.handleTimer(nIDEvent);
  /*
  {
    TRACE("Killing event timer\n");
    KillTimer(nIDEvent);
  }
  else
  */
  CFrameWnd::OnTimer(nIDEvent);   
}


LRESULT CMainFrame::WindowProc(UINT message, WPARAM wParam, LPARAM lParam) 
{
  switch (message)
  {

  case WM_DESTROY:
    OnDestroy();
    return 0;
  case WM_KEYDOWN:
    OnKeyDown(static_cast<UINT>(wParam),LOWORD(lParam),HIWORD(lParam));
    break;
  case WM_TIMER:
    OnTimer(static_cast<UINT>(wParam));
    break;
  case WM_LBUTTONDOWN:
  case WM_LBUTTONDBLCLK:
  case WM_MOUSEMOVE: {
    CPoint point(static_cast<short>(LOWORD(lParam)),static_cast<short>(HIWORD(lParam)));
    if (message==WM_MOUSEMOVE) OnMouseMove(static_cast<UINT>(wParam),point);
    else if (message==WM_LBUTTONDOWN) OnLButtonDown(static_cast<UINT>(wParam),point);
    else OnLButtonDblClk(static_cast<UINT>(wParam),point);
    break;
  }
  case WM_PAINT:
    OnPaint();
    return 0;

  case WM_SYSKEYDOWN:
    if ((lParam & (1L << 29)) && (wParam == VK_RETURN || wParam == 'D'))
    {
      if (!(lParam & (1L << 30)))
      {
        if (wParam == VK_RETURN)
        {
          PlayerDisplay::ToggleFullscreen(m_hWnd);
          RefreshPlayerCursor(m_hWnd);
        }
        else PostMessage(WM_COMMAND, ID_DISPLAY_SETTINGS);
      }
      return 0;
    }
    break;
  case WM_SYSCHAR:
    if (wParam == VK_RETURN || wParam == 'd' || wParam == 'D') return 0;
    break;
  case WM_COMMAND:
    if (LOWORD(wParam) == ID_DISPLAY_SETTINGS)
    {
      PlayerDisplay::Settings(m_hWnd);
      RefreshPlayerCursor(m_hWnd);
      return 0;
    }
    break;
  case WM_POWERBROADCAST:
    if (wParam == PBT_APMQUERYSUSPEND) return BROADCAST_QUERY_DENY;
    return TRUE;
  case WM_ACTIVATEAPP:
    bActive = wParam != 0;
    if (pSndMgr)
    {
      if (bActive) pSndMgr->UnMuteVolume();
      else pSndMgr->MuteVolume();
    }
    RefreshPlayerCursor(m_hWnd);
    if (bActive) Invalidate(FALSE);
    break;
  case WM_SYSCOMMAND:
    if (((wParam & 0xFFF0) == SC_SCREENSAVE || (wParam & 0xFFF0) == SC_MONITORPOWER)
        && !DisableScreenSaver) return 0;
    if ((wParam & 0xFFF0) == SC_MAXIMIZE) PlayerDisplay::RememberWindow(m_hWnd);
    break;
  case WM_EXITSIZEMOVE:
    PlayerDisplay::RememberWindow(m_hWnd);
    break;
  case WM_DPICHANGED:
    PlayerDisplay::DisplayChanged(m_hWnd, (const RECT*)lParam);
    return 0;
  case WM_DISPLAYCHANGE:
    PlayerDisplay::DisplayChanged(m_hWnd, NULL);
    break;
  case WM_SIZE:
    RefreshPlayerCursor(m_hWnd);
    if (wParam != SIZE_MINIMIZED) Invalidate(FALSE);
    break;
  case WM_MOVE:
    RefreshPlayerCursor(m_hWnd);
    break;
  case WM_PRINTCLIENT:
    GraphicsMgr.PresentFrame((HDC)wParam);
    return 0;
  case WM_ERASEBKGND:
    return TRUE; // PresentFrame draws the entire client, including its black margins.
  case WM_MOUSELEAVE:
    trackingMouse = false;
    MouseRender.OnMouseMove(-32, -32);
    return 0;
  case WM_SETCURSOR:
    if (LOWORD(lParam) == HTCLIENT && UseCustomCursor)
    {
      POINT point;
      if (::GetCursorPos(&point) && ::ScreenToClient(m_hWnd, &point) && PlayerDisplayToGame(m_hWnd, point))
      {
        ::SetCursor(NULL);
        return TRUE;
      }
    }
    break;
  }
  return CFrameWnd::WindowProc(message, wParam, lParam);
}

void CMainFrame::OnLButtonDown(UINT flags, CPoint point)
{
  POINT logical = point;
  if ((flags & MK_LBUTTON) && PlayerDisplayToGame(m_hWnd, logical))
    inputQueue.OnLButtonDown(logical.x, logical.y);
  CFrameWnd::OnLButtonDown(flags, point);
}

void CMainFrame::OnPaint()
{
  CPaintDC dc(this);
  GraphicsMgr.PresentFrame(dc.GetSafeHdc());
}

void CMainFrame::OnLButtonDblClk(UINT flags, CPoint point)
{
  CFrameWnd::OnLButtonDblClk(flags, point);
}

void CMainFrame::OnMouseMove(UINT flags, CPoint point)
{
  if (!trackingMouse)
  {
    TRACKMOUSEEVENT track = {sizeof(track), TME_LEAVE, m_hWnd, 0};
    trackingMouse = ::TrackMouseEvent(&track) != FALSE;
  }
  POINT logical = point;
  if (PlayerDisplayToGame(m_hWnd, logical))
  {
    MouseRender.OnMouseMove(logical.x, logical.y);
    inputQueue.OnMouseMove(flags, logical);
  }
  else MouseRender.OnMouseMove(-32, -32);
  CFrameWnd::OnMouseMove(flags, point);
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
