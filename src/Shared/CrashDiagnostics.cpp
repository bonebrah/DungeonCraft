// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "CrashDiagnostics.h"
#include <windows.h>
#include <dbghelp.h>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <cwchar>

#ifdef _MSC_VER
#pragma comment(lib, "dbghelp.lib")
#endif

namespace crash_diagnostics {
namespace {
constexpr unsigned maxFrames = 32;
wchar_t reportPath[MAX_PATH]{};
LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr;
volatile LONG reporting = 0;

// Module-relative addresses can be matched against the exact release linker map after ASLR.
void describe(const void* pc, char (&result)[MAX_PATH + 48]) {
  MEMORY_BASIC_INFORMATION memory{};
  char path[MAX_PATH]{};
  if (VirtualQuery(pc, &memory, sizeof(memory)) && memory.Type == MEM_IMAGE) {
    const DWORD length = GetModuleFileNameA(static_cast<HMODULE>(memory.AllocationBase), path, MAX_PATH);
    if (length && length < MAX_PATH) {
      const char* slash = std::strrchr(path, '\\');
      const auto rva = reinterpret_cast<std::uintptr_t>(pc) - reinterpret_cast<std::uintptr_t>(memory.AllocationBase);
      std::snprintf(result, sizeof(result), "%p %s+0x%llx", pc, slash ? slash + 1 : path,
                    static_cast<unsigned long long>(rva));
      return;
    }
  }
  std::snprintf(result, sizeof(result), "%p", pc);
}

void line(HANDLE file, const char* format, ...) {
  char buffer[512];
  va_list args;
  va_start(args, format);
  const int length = std::vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  if (length > 0 && static_cast<size_t>(length) < sizeof(buffer)) {
    DWORD written;
    WriteFile(file, buffer, static_cast<DWORD>(length), &written, nullptr);
  }
}

void faultStack(HANDLE file, const CONTEXT& registers) {
  CONTEXT context = registers;  // StackWalk64 can modify the supplied context.
  STACKFRAME64 frame{};
#if defined(_M_IX86) || defined(__i386__)
  const DWORD machine = IMAGE_FILE_MACHINE_I386;
  frame.AddrPC.Offset = context.Eip;
  frame.AddrStack.Offset = context.Esp;
  frame.AddrFrame.Offset = context.Ebp;
#elif defined(_M_X64) || defined(__x86_64__)
  const DWORD machine = IMAGE_FILE_MACHINE_AMD64;
  frame.AddrPC.Offset = context.Rip;
  frame.AddrStack.Offset = context.Rsp;
  frame.AddrFrame.Offset = context.Rbp;
#else
#error Unsupported Windows CPU for fault-context stack capture
#endif
  frame.AddrPC.Mode = frame.AddrStack.Mode = frame.AddrFrame.Mode = AddrModeFlat;
  line(file, "Context PC=0x%llx SP=0x%llx\r\n", frame.AddrPC.Offset, frame.AddrStack.Offset);

  // Limit DbgHelp to local symbols. Always leave the exception details and PC on disk
  // even if symbol initialization or walking a damaged stack fails.
  const HANDLE process = GetCurrentProcess();
  if (!SymInitialize(process, ".", TRUE)) return;
  for (unsigned i = 0; i < maxFrames; ++i) {
    const auto pc = frame.AddrPC.Offset, sp = frame.AddrStack.Offset;
    if (!StackWalk64(machine, process, GetCurrentThread(), &frame, &context, nullptr,
                     SymFunctionTableAccess64, SymGetModuleBase64, nullptr) ||
        !frame.AddrPC.Offset || (i > 0 && frame.AddrPC.Offset == pc && frame.AddrStack.Offset == sp)) break;
    char where[MAX_PATH + 48];
    describe(reinterpret_cast<const void*>(static_cast<std::uintptr_t>(frame.AddrPC.Offset)), where);
    line(file, "Frame %u: %s\r\n", i, where);
  }
  SymCleanup(process);
}

LONG WINAPI onUnhandled(EXCEPTION_POINTERS* fault) {
  // A second fault in the reporter, or a concurrent fatal thread, must not enter DbgHelp.
  if (InterlockedCompareExchange(&reporting, 1, 0) != 0) return EXCEPTION_CONTINUE_SEARCH;
  const HANDLE file = CreateFileW(reportPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                  CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file != INVALID_HANDLE_VALUE) {
    if (fault && fault->ExceptionRecord) {
      const auto& record = *fault->ExceptionRecord;
      char where[MAX_PATH + 48];
      describe(record.ExceptionAddress, where);
      line(file, "Unhandled Windows exception 0x%08lx flags=0x%08lx PID=%lu TID=%lu\r\nFault: %s\r\n",
           record.ExceptionCode, record.ExceptionFlags, GetCurrentProcessId(), GetCurrentThreadId(), where);
      for (DWORD i = 0; i < record.NumberParameters && i < EXCEPTION_MAXIMUM_PARAMETERS; ++i)
        line(file, "Parameter %lu=0x%llx\r\n", i, static_cast<unsigned long long>(record.ExceptionInformation[i]));
      if (fault->ContextRecord) faultStack(file, *fault->ContextRecord);
    }
    CloseHandle(file);
  }
  const LONG action = previousFilter ? previousFilter(fault) : EXCEPTION_CONTINUE_SEARCH;
  InterlockedExchange(&reporting, 0);
  return action;
}
} // namespace

void Install(const wchar_t* application) {
  wchar_t directory[MAX_PATH];
  const DWORD length = GetTempPathW(MAX_PATH, directory);
  if (!length || length >= MAX_PATH) return;
  FILETIME start;
  GetSystemTimeAsFileTime(&start);
  const int size = std::swprintf(reportPath, MAX_PATH, L"%ls%ls-crash-%lu-%08lx%08lx.log",
                                 directory, application, GetCurrentProcessId(), start.dwHighDateTime, start.dwLowDateTime);
  if (size <= 0 || size >= MAX_PATH) return;
  previousFilter = SetUnhandledExceptionFilter(onUnhandled);
}

void WriteCurrentStack(std::FILE* stream) {
  if (!stream) return;
  void* frames[maxFrames];
  const USHORT count = CaptureStackBackTrace(1, maxFrames, frames, nullptr);
  std::fputs("Current thread stack:\n", stream);
  for (USHORT i = 0; i < count; ++i) {
    char where[MAX_PATH + 48];
    describe(frames[i], where);
    std::fprintf(stream, "Frame %u: %s\n", static_cast<unsigned>(i), where);
  }
  std::fflush(stream);
}
} // namespace crash_diagnostics
