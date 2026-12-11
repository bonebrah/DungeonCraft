// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "../foss/compat/OpenPlatform.h"



#include <vector>

namespace GameValidation
{
  enum class Severity { Error, Warning, Info };
  struct Finding
  {
    Severity severity;
    CString location, description, correction;
    int level; // Zero-based level index, or -1 for the whole design.
  };
  typedef std::vector<Finding> Findings;
  // Caller holds the read-only design lease. Includes unsaved current map edits.
  void Run(Findings &findings);
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
