// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "../foss/compat/CompatString.h"




namespace GameExport
{
  struct Options
  {
    CString designDir, playerPath, destinationParent;
    CString gameName, executableName;
    CString partyFile;             // Empty, or an explicitly selected SaveA.pty ... SaveZ.pty.
    bool includeCharacters = false; // Explicitly include the design's .chr roster.
  };

  // Publish a new child of destinationParent. The caller must resolve any
  // unsaved draft and pass whole-game validation for this saved generation.
  bool Publish(const Options& options, CString& packageDir, CString& error);
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
