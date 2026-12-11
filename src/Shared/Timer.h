// Modified 2026-12-09 for the independent LLVM-MinGW player migration.
/******************************************************************************
* Filename: Timer.h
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
#ifndef __TIMER_H__
#define __TIMER_H__


#include "../foss/compat/OpenPlatform.h"



#include <mmsystem.h>

void CALLBACK TimerCallback(UINT id, UINT message, DWORD_PTR user, DWORD_PTR arg1, DWORD_PTR arg2);

class CTimer
{
public:
  const enum { DEFAULT_RES = 1 /* milliseconds */};

  CTimer(UINT TargetRes = DEFAULT_RES);
  virtual ~CTimer();

  BOOL StartOneTimeTimer(UINT MsInterval);
  BOOL StartPeriodicTimer(UINT MsInterval);
  VOID StopTimer();
  UINT Id() const { return m_TimerId; }
  BOOL Active() { return m_Active; }
  virtual VOID OnTimerEvent(UINT TimerId) = 0;

  friend void CALLBACK TimerCallback(UINT TimerId, UINT msg, 
                                     DWORD_PTR UserData, DWORD_PTR dw1, DWORD_PTR dw2);
private:
  UINT  m_TimerId;
  UINT  m_Resolution;
  BOOL  m_Periodic;
  BOOL  m_Active;
};

#endif
// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
