// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "GameValidation.h"
#include "GameExport.h"

// Returns IDOK to continue an export or IDCANCEL to close the report.
// A requestedLevel >= 0 opens the editor's normal level picker after review.
INT_PTR ReviewGame(CWnd &owner, const GameValidation::Findings &findings,
                   bool exporting, int &requestedLevel);
bool ChooseGamePackage(CWnd &owner, GameExport::Options options, CString &packageDir);
