// Modified 2026-12-09 for the independent LLVM-MinGW player migration.
// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-11-25: add read-only inspection and export hash access.
#pragma once


#include "../foss/compat/OpenPlatform.h"



#include <vector>

// Keep this lease through reads which must see the same design generation.
// The directory itself is stable. No design files are needed to obtain the lease.
class DesignReadGuard
{
public:
  DesignReadGuard();
  ~DesignReadGuard();
  bool Open(const CString& root, CString& error);
  // Acquire the same lease, leaving even interrupted generations untouched.
  bool OpenForInspection(const CString& root, CString& error);
  bool OpenOrReport(const CString& root);
private:
  friend class DesignSaveTransaction;
  DesignReadGuard(const DesignReadGuard&) = delete;
  DesignReadGuard& operator=(const DesignReadGuard&) = delete;
  bool Acquire(const CString& directory, CString& error);
  HANDLE mutex;
  CString root, identity;
};

// SHA-256 for a regular, readable file. Used by publication and export.
bool HashDesignFile(const CString& path, CString& digest, CString& error);

class DesignSaveTransaction
{
public:
  DesignSaveTransaction();
  ~DesignSaveTransaction();
  bool Begin(const CString& destination, CString& error);
  CString StageDir() const;
  bool Remove(const CString& relative, CString& error);
  bool Commit(CString& error, CString& cleanupWarning);
  void Abort(CString& error);
private:
  DesignSaveTransaction(const DesignSaveTransaction&) = delete;
  DesignSaveTransaction& operator=(const DesignSaveTransaction&) = delete;
  DesignReadGuard guard;
  bool staging;
  std::vector<CString> removals;
};

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
