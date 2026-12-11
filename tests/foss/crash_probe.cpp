// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../src/Shared/CrashDiagnostics.h"
#include <windows.h>
#include <cstring>

LONG WINAPI previous(EXCEPTION_POINTERS* fault) {
  // Avoid Windows Error Reporting in the disposable child and verify filter chaining.
  const bool expected = fault && fault->ExceptionRecord && fault->ExceptionRecord->ExceptionCode == 0xe0444301;
  TerminateProcess(GetCurrentProcess(), expected ? 83 : 84);
  return EXCEPTION_CONTINUE_SEARCH;
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
  SetUnhandledExceptionFilter(previous);
  crash_diagnostics::Install(L"DungeonCraftProbe");
  if (std::strcmp(argv[1], "current") == 0) {
    crash_diagnostics::WriteCurrentStack(nullptr);
    crash_diagnostics::WriteCurrentStack(stdout);
    return 0;
  }
  if (std::strcmp(argv[1], "unhandled") != 0) return 2;
  const ULONG_PTR arguments[] = {0x3412, 0xcafe};
  RaiseException(0xe0444301, EXCEPTION_NONCONTINUABLE, 2, arguments);
  return 1;
}
