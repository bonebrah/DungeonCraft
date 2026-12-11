/******************************************************************************
* Filename: MouseRender.cpp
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
//#include "externs.h"
#include "Graphics.h"
//#include "Screen.h"
#include "PicSlot.h"
#include "GetInput.h"
#include "CProcInp.h"

#include "MouseThread.h"
#include "PlayerDisplay.h"

#ifdef _DEBUG
#undef THIS_FILE
static char THIS_FILE[]=__FILE__;
#define new DEBUG_NEW
#endif


CMouseRender MouseRender;

CMouseRender::CMouseRender()
{
  m_ShowCursor=TRUE;
  ForceWaitCursor=FALSE;
  UseCustomCursor=FALSE;
}

CMouseRender::~CMouseRender()
{
  UseCustomCursor=FALSE;
}

void CMouseRender::ShowMouseCursor(BOOL show)
{ 
  if (!UseCustomCursor) return;
  if (show==m_ShowCursor) return;
  m_ShowCursor=show;
  GraphicsMgr.PresentFrame();
}

BOOL CMouseRender::LoadSurfaces()
{ 
  UseCustomCursor = GraphicsMgr.AddMouseSurfaces(CursorArt.filename);
  
  if (!UseCustomCursor)
  {
    WriteDebugString("Cursor Art %s not found\n",CursorArt.filename);
    //if (CursorArt.filename.Find(DEFAULT_CURSOR)<0)
    if (CursorArt.filename.CompareNoCase(DEFAULT_CURSOR)!=0)
    {      
      //CursorArt.filename = rte.CursorArtDir() + DEFAULT_CURSOR;
      CursorArt.filename = DEFAULT_CURSOR;
      WriteDebugString("Cursor Art now trying default %s\n", CursorArt.filename);
      UseCustomCursor = GraphicsMgr.AddMouseSurfaces(CursorArt.filename);
      if (!UseCustomCursor)
        WriteDebugString("Cursor Art default also failed\n");
    }
  }

  if (UseCustomCursor)
  {
    CursorArt.key = MOUSEBUFFERNUM;
    CursorArt.FrameHeight = 32;
    CursorArt.FrameWidth = 32;
    CursorArt.NumFrames = 15;
    CursorArt.picType = TransBufferDib;
    CursorArt.style = PIC_DATA::AS_None;
    CursorArt.timeDelay = 0;
    POINT point;
    HWND window = AfxGetMainWnd()->GetSafeHwnd();
    bool inside = GetCursorPos(&point) && ScreenToClient(window, &point) &&
                  PlayerDisplayToGame(window, point);
    CursorArt.sx = inside ? point.x : -32;
    CursorArt.sy = inside ? point.y : -32;
  }
  return TRUE;
}

void CMouseRender::ExitInstance()
{
  UseCustomCursor = FALSE;
}

void CMouseRender::EnableWaitCursor() 
{ 
  if (!UseCustomCursor) return;
  ForceWaitCursor=TRUE;
  GraphicsMgr.PresentFrame();
  theApp.AppSleep(50); // to allow cursor to change
}
void CMouseRender::DisableWaitCursor() 
{ 
  if (!UseCustomCursor) return;
  ForceWaitCursor=FALSE; 
  CursorArt.SetFirstFrame(); 
  GraphicsMgr.PresentFrame();
  theApp.AppSleep(50); // to allow cursor to change
}

bool CMouseRender::GetPosition(POINT &point)
{
  if (!UseCustomCursor || !m_ShowCursor || CursorArt.sx < 0 || CursorArt.sy < 0)
    return false;
  if (ForceWaitCursor) CursorArt.SetFrame(WAIT_CURSOR);
  point.x = CursorArt.sx;
  point.y = CursorArt.sy;
  return true;
}

void CMouseRender::OnMouseMove(int x, int y)
{
  if (CursorArt.sx == x && CursorArt.sy == y) return;
  CursorArt.sx = x;
  CursorArt.sy = y;
  if (UseCustomCursor && m_ShowCursor) GraphicsMgr.PresentFrame();
}
