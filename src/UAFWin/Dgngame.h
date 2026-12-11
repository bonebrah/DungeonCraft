// Modified 2026-12-09 for the independent LLVM-MinGW player migration.
/******************************************************************************
* Filename: Dgngame.h
* Copyright (c) 2000, UAF Development Team (email CocoaSpud@hotmail.com)
* Modified 2026-11-25: validate suspended events before installing a saved game.
* Modified 2026-11-24: Return recoverable save-load diagnostics to the slot menu.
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
#ifndef DGNGAME_H_
#define DGNGAME_H_

#include "dungeon.h"




class SavedEventStack;
BOOL serializeGame(BOOL save, int num, CString *detail, SavedEventStack *savedStack = NULL);
BOOL readDatabase(void);
void scheduler( void );
BOOL InitGame(HWND hwnd);
void ShutdownGame(void);
void InitGameStructures(void);
void ResetAdventureData(void);
BOOL LoadOffscreenWalkingSurfaces(void);
BOOL LoadOffscreenCombatSurfaces(BOOL UseOutdoor);
BOOL DesignAvail(const char *path);
BOOL InitDesignData();
void StartBackgroundMusic();
void StartBackgroundZoneOnlyMusic();
void StopBackgroundMusic();


#endif


// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
