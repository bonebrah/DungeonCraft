// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <cstring>
#include <string>

// Players on different Win32 desktops cannot interact with each other's windows.
// The design-file lease still protects the same adventure across all desktops.
inline HANDLE CreatePlayerInstanceEvent()
{
  static const std::string name = []() -> std::string {
    const char *legacy = "UAFWINENG_EVENT";
    char station[MAX_PATH], desktop[MAX_PATH];
    DWORD bytes;
    if (!GetUserObjectInformationA(GetProcessWindowStation(), UOI_NAME, station, sizeof station, &bytes)
        || !GetUserObjectInformationA(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME,
                                      desktop, sizeof desktop, &bytes)
        || (!_stricmp(station, "WinSta0") && !_stricmp(desktop, "Default")))
      return legacy;
    // Length-prefix the station so two different station/desktop pairs cannot alias.
    return std::string(legacy) + "-" + std::to_string(std::strlen(station)) + "-" + station + "-" + desktop;
  }();
  return CreateEventA(NULL, FALSE, FALSE, name.c_str());
}
