// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-11-25: support side-effect-free design inspection and export.
#include "stdafx.h"
#include "DesignRecovery.h"
#include <wincrypt.h>
#include <algorithm>
#include <set>
#include <string>
#pragma comment(lib, "advapi32.lib")

// A named exception type keeps the emitted Windows RTTI independent of the checkout path.
namespace dc_design_recovery {
struct Failure { CString text; explicit Failure(const CString& s) : text(s) {} };
}

namespace {
const char *const prepName = ".dc-save-stage";
const char *const liveName = ".dc-save-txn";
const char *const trashName = ".dc-save-trash";
const char *const absent = "-";
const DWORD maxRecord = 16 * 1024 * 1024;
thread_local DesignSaveTransaction *writer = NULL;
thread_local CString writingIdentity;
thread_local bool publishing = false;

using dc_design_recovery::Failure;
void Reject(const CString& message) { throw Failure(message); }
void WinError(const char *action, const CString& path, DWORD code = GetLastError())
{
  CString message;
  message.Format("%s:\n%s\nWindows error %lu.", action, (LPCSTR)path, code);
  Reject(message);
}
struct Handle
{
  HANDLE h;
  explicit Handle(HANDLE h = INVALID_HANDLE_VALUE) : h(h) {}
  ~Handle() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
  void Close(const CString& path)
  {
    HANDLE old = h;
    h = INVALID_HANDLE_VALUE;
    if (!CloseHandle(old)) WinError("Could not close file", path);
  }
private:
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
};
struct Search
{
  HANDLE h;
  explicit Search(HANDLE handle) : h(handle) {}
  ~Search() { if (h != INVALID_HANDLE_VALUE) FindClose(h); }
};
struct CaseLess
{
  bool operator()(const CString& a, const CString& b) const { return a.CompareNoCase(b) < 0; }
};

CString Join(const CString& dir, const CString& leaf) { return dir + "\\" + leaf; }
DWORD Attr(const CString& path)
{
  DWORD attrs = GetFileAttributes(path);
  if (attrs == INVALID_FILE_ATTRIBUTES)
  {
    DWORD e = GetLastError();
    if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) WinError("Cannot inspect path", path, e);
  }
  return attrs;
}
bool Present(const CString& path) { return Attr(path) != INVALID_FILE_ATTRIBUTES; }
void Plain(const CString& path, DWORD a, bool directory)
{
  if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_REPARSE_POINT)
      || !!(a & FILE_ATTRIBUTE_DIRECTORY) != directory)
    Reject("Expected a regular " + CString(directory ? "directory" : "file") + " (no links):\n" + path);
}
void CheckDir(const CString& path) { Plain(path, Attr(path), true); }
void MakeDir(const CString& path)
{
  if (!CreateDirectory(path, NULL)) WinError("Could not create directory", path);
}
void Move(const CString& src, const CString& dst, bool replace = false)
{
  if (!MoveFileEx(src, dst, MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0)))
    WinError("Could not publish or rename", dst);
}
void MoveJournal(const CString& src, const CString& dst)
{
  // A scanner can hold a just-written journal open without sharing deletion.
  // Both call sites move an owned directory into an unoccupied sibling name.
  for (int attempt = 0; ; ++attempt)
  {
    if (MoveFileEx(src, dst, MOVEFILE_WRITE_THROUGH)) return;
    const DWORD code = GetLastError();
    if (attempt == 24 || (code != ERROR_ACCESS_DENIED && code != ERROR_SHARING_VIOLATION &&
                          code != ERROR_LOCK_VIOLATION) || Present(dst))
      WinError("Could not publish or rename", dst, code);
    CheckDir(src);
    Sleep(100);
  }
}

struct Sha256
{
  HCRYPTPROV provider;
  HCRYPTHASH hash;
  Sha256() : provider(0), hash(0)
  {
    if (!CryptAcquireContext(&provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT))
      WinError("Cannot initialize SHA-256", "");
    if (!CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash))
    {
      DWORD e = GetLastError();
      CryptReleaseContext(provider, 0);
      WinError("Cannot create SHA-256", "", e);
    }
  }
  ~Sha256() { CryptDestroyHash(hash); CryptReleaseContext(provider, 0); }
  void Add(const void *p, DWORD n)
  {
    if (!CryptHashData(hash, (const BYTE*)p, n, 0)) WinError("Cannot hash design bytes", "");
  }
  CString Finish()
  {
    BYTE bytes[32];
    DWORD n = sizeof(bytes);
    if (!CryptGetHashParam(hash, HP_HASHVAL, bytes, &n, 0) || n != sizeof(bytes))
      WinError("Cannot finish SHA-256", "");
    static const char hex[] = "0123456789abcdef";
    char out[65];
    for (unsigned i = 0; i != n; ++i)
    {
      out[i*2] = hex[bytes[i] >> 4];
      out[i*2+1] = hex[bytes[i] & 15];
    }
    out[64] = 0;
    return out;
  }
};
CString FileHash(const CString& p)
{
  DWORD a = Attr(p);
  if (a == INVALID_FILE_ATTRIBUTES) return absent;
  Plain(p, a, false);
  Handle f(CreateFile(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                      FILE_FLAG_SEQUENTIAL_SCAN, NULL));
  if (f.h == INVALID_HANDLE_VALUE) WinError("Cannot read design file", p);
  Sha256 hash;
  BYTE buffer[32768];
  for (;;)
  {
    DWORD n;
    if (!ReadFile(f.h, buffer, sizeof(buffer), &n, NULL)) WinError("Cannot read design file", p);
    if (!n) break;
    hash.Add(buffer, n);
  }
  f.Close(p);
  return hash.Finish();
}
CString Sum(const CString& bytes)
{
  Sha256 hash;
  hash.Add((LPCSTR)bytes, bytes.GetLength());
  return hash.Finish();
}
void FlushPrivate(const CString& path)
{
  DWORD a = Attr(path);
  Plain(path, a, false);
  bool ro = (a & FILE_ATTRIBUTE_READONLY) != 0;
  if (ro && !SetFileAttributes(path, a & ~FILE_ATTRIBUTE_READONLY))
    WinError("Cannot flush read-only staging file", path);
  Handle f(CreateFile(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL));
  if (f.h == INVALID_HANDLE_VALUE || !FlushFileBuffers(f.h)) WinError("Cannot flush staged file", path);
  f.Close(path);
  if (ro && !SetFileAttributes(path, a)) WinError("Cannot restore staging file attributes", path);
}
void CopyChecked(const CString& from, const CString& to, const CString& expected)
{
  if (!CopyFile(from, to, TRUE)) WinError("Cannot copy design file", to);
  FlushPrivate(to);
  if (FileHash(to) != expected) Reject("Copied file did not match its SHA-256:\n" + to);
}
void WriteRecord(const CString& dir, const char *name, const CString& body)
{
  CString temp = Join(dir, CString(name) + ".part");
  Handle f(CreateFile(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL));
  if (f.h == INVALID_HANDLE_VALUE) WinError("Cannot create recovery record", temp);
  DWORD n = 0;
  if (!WriteFile(f.h, (LPCSTR)body, body.GetLength(), &n, NULL) || n != (DWORD)body.GetLength()
      || !FlushFileBuffers(f.h)) WinError("Cannot write recovery record", temp);
  f.Close(temp);
  Move(temp, Join(dir, name));
}
CString ReadRecord(const CString& dir, const char *name)
{
  CString path = Join(dir, name);
  Plain(path, Attr(path), false);
  Handle f(CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL));
  if (f.h == INVALID_HANDLE_VALUE) WinError("Cannot read recovery record", path);
  LARGE_INTEGER size;
  if (!GetFileSizeEx(f.h, &size)) WinError("Cannot size recovery record", path);
  if (size.QuadPart < 1 || size.QuadPart > maxRecord) Reject("Invalid recovery record size:\n" + path);
  std::vector<char> buf((size_t)size.QuadPart);
  DWORD n;
  if (!ReadFile(f.h, buf.data(), (DWORD)buf.size(), &n, NULL) || n != buf.size())
    WinError("Cannot read complete recovery record", path);
  f.Close(path);
  if (memchr(buf.data(), 0, n)) Reject("Invalid recovery record encoding:\n" + path);
  return CString(buf.data(), n);
}
CString Owner(const CString& id) { return "Dungeon Craft design recovery 1\n" + id + "\n"; }
void CheckOwner(const CString& dir, const CString& id)
{
  CheckDir(dir);
  if (ReadRecord(dir, "owner") != Owner(id))
    Reject("Recovery directory does not belong to this design:\n" + dir);
}
bool ValidName(const CString& name)
{
  if (name.IsEmpty() || name.GetLength() > 255 || name.Right(1) == "." || name.Right(1) == " "
      || name.FindOneOf("\\/:*?\"<>|") >= 0 || name.Left(9).CompareNoCase(".dc-save-") == 0) return false;
  for (int i = 0; i < name.GetLength(); ++i)
    if ((unsigned char)name[i] < 32) return false;
  CString stem = name.SpanExcluding(".");
  stem.TrimRight();
  stem.MakeUpper();
  if (stem == "CON" || stem == "AUX" || stem == "PRN" || stem == "NUL" || stem == "CONIN$" || stem == "CONOUT$")
    return false;
  return !(stem.GetLength() == 4 && (stem.Left(3) == "COM" || stem.Left(3) == "LPT")
           && stem[3] >= '0' && stem[3] <= '9');
}
bool ManagedDir(const CString& d)
{
  return d.CompareNoCase("Data") == 0 || d.CompareNoCase("Resources") == 0 || d.CompareNoCase("Saves") == 0;
}
bool ValidFile(const CString& rel)
{
  int i = rel.Find('\\');
  return i < 0 ? ValidName(rel) && !ManagedDir(rel) :
    ManagedDir(rel.Left(i)) && ValidName(rel.Mid(i+1));
}
bool AllowedRemoval(const CString& rel)
{
  if (rel.CompareNoCase("Data\\Verify.txt") == 0) return true;
  return rel.GetLength() == 17 && rel.Left(10).CompareNoCase("Data\\Level") == 0
     && isdigit((unsigned char)rel[10]) && isdigit((unsigned char)rel[11]) && isdigit((unsigned char)rel[12])
     && rel.Right(4).CompareNoCase(".lvl") == 0;
}
bool Digest(const CString& s)
{
  return s == absent || (s.GetLength() == 64 && s.SpanIncluding("0123456789abcdef").GetLength() == 64);
}
template<class Visit> void Enumerate(const CString& dir, Visit visit)
{
  CheckDir(dir);
  WIN32_FIND_DATA item;
  Search find(FindFirstFile(Join(dir, "*"), &item));
  if (find.h == INVALID_HANDLE_VALUE)
  {
    DWORD e = GetLastError();
    if (e == ERROR_FILE_NOT_FOUND) return;
    WinError("Cannot enumerate directory", dir, e);
  }
  do
  {
    CString n(item.cFileName);
    if (n != "." && n != "..") visit(n, item.dwFileAttributes);
  } while (FindNextFile(find.h, &item));
  if (GetLastError() != ERROR_NO_MORE_FILES) WinError("Incomplete directory enumeration", dir);
}
void RemovePrivateFile(const CString& p)
{
  DWORD a = Attr(p);
  if (a == INVALID_FILE_ATTRIBUTES) return;
  Plain(p, a, false);
  if ((a & FILE_ATTRIBUTE_READONLY) && !SetFileAttributes(p, a & ~FILE_ATTRIBUTE_READONLY))
    WinError("Cannot clear private file attributes", p);
  if (!DeleteFile(p)) WinError("Cannot remove private file", p);
}
// Only call on our already detached, owner-checked work directory.
// Keeping the ownership record until last also makes interrupted cleanup repeatable.
void EmptyPrivate(const CString& dir, bool keepOwner)
{
  Enumerate(dir, [&](const CString& leaf, DWORD attrs)
  {
    if (keepOwner && leaf.CompareNoCase("owner") == 0) return;
    CString path = Join(dir, leaf);
    if (attrs & FILE_ATTRIBUTE_REPARSE_POINT) Reject("Unexpected link in private recovery directory:\n" + path);
    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
    {
      EmptyPrivate(path, false);
      if (!RemoveDirectory(path)) WinError("Cannot clean private directory", path);
    }
    else RemovePrivateFile(path);
  });
}
void Fault(const char *point)
{
#ifdef DC_DESIGN_RECOVERY_TEST
  char setting[80] = {};
  DWORD n = GetEnvironmentVariable("DC_DESIGN_RECOVERY_FAULT", setting, sizeof(setting));
  if (!n || n >= sizeof(setting)) return;
  CString value(setting);
  if (value == CString("stop-") + point) TerminateProcess(GetCurrentProcess(), 91);
  if (value == CString("pause-") + point)
  {
    CString eventName;
    eventName.Format("Local\\DungeonCraft-DesignRecovery-Test-%lu-%s", GetCurrentProcessId(), point);
    Handle event(CreateEvent(NULL, TRUE, FALSE, eventName));
    if (event.h && SetEvent(event.h)) Sleep(INFINITE);
    Reject("Could not signal test pause.");
  }
  if (value == CString("fail-") + point) Reject("Injected design recovery error at " + CString(point));
#else
  (void)point;
#endif
}
struct Change { CString rel, before, after; };
struct Plan
{
  std::vector<CString> dirs;
  std::vector<Change> files;
  CString checksum;
};
CString Backup(const CString& journal, size_t index)
{
  CString name;
  name.Format("%u", (unsigned)index);
  return Join(Join(journal, "old"), name);
}
CString Seal(const Plan& p, const CString& id)
{
  CString body = Owner(id);
  for (const auto& d : p.dirs) body += "D\t" + d + "\n";
  for (const auto& e : p.files) body += "F\t" + e.before + "\t" + e.after + "\t" + e.rel + "\n";
  return Sum(body) + "\n" + body;
}
Plan ParsePlan(const CString& dir, const CString& id)
{
  CString record = ReadRecord(dir, "plan");
  CString body = record.Mid(65);
  Plan p;
  p.checksum = record.Left(64);
  CString prefix = Owner(id);
  if (record.GetLength() < 65 || record[64] != '\n' || p.checksum != Sum(body) || body.Left(prefix.GetLength()) != prefix)
    Reject("Recovery manifest is incomplete or has an invalid SHA-256:\n" + dir);
  std::set<CString, CaseLess> seen;
  for (int i = prefix.GetLength(); i < body.GetLength();)
  {
    int end = body.Find('\n', i);
    if (end < 0) Reject("Truncated recovery manifest:\n" + dir);
    CString line = body.Mid(i, end-i);
    if (line.Left(2) == "D\t" && ManagedDir(line.Mid(2)) && seen.insert(line.Mid(2)).second)
      p.dirs.push_back(line.Mid(2));
    else
    {
      int a = line.Find('\t', 2), b = a < 0 ? -1 : line.Find('\t', a+1);
      if (line.Left(2) != "F\t" || a < 0 || b < 0) Reject("Invalid recovery manifest entry:\n" + dir);
      Change e = {line.Mid(b+1), line.Mid(2,a-2), line.Mid(a+1,b-a-1)};
      if (!ValidFile(e.rel) || !seen.insert(e.rel).second || !Digest(e.before) || !Digest(e.after)
          || e.before == e.after || (e.after == absent && !AllowedRemoval(e.rel))
          || (e.rel.Left(6).CompareNoCase("Saves\\") == 0 && e.before != absent))
        Reject("Invalid or duplicate recovery path in:\n" + dir);
      p.files.push_back(e);
    }
    i = end+1;
  }
  return p;
}

void SafeParent(const CString& root, const CString& rel)
{
  int slash = rel.Find('\\');
  if (slash >= 0)
  {
    CString parent = Join(root, rel.Left(slash));
    DWORD a = Attr(parent);
    if (a != INVALID_FILE_ATTRIBUTES) Plain(parent, a, true);
  }
}
void CheckSharing(const CString& file)
{
  Handle probe(CreateFile(file, DELETE | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                          NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL));
  if (probe.h == INVALID_HANDLE_VALUE) WinError("Cannot replace the design file. Close programs using it", file);
  probe.Close(file);
}
bool RequiredDataOutput(const CString& rel)
{
#ifdef UAFEDITOR
  // These are rewritten on Save even when the serialized bytes match.
  // Files merely copied into the stage are left alone if unchanged.
  if (rel.Left(5).CompareNoCase("Data\\") != 0) return false;
  const char *const databases[] = {"game.dat", ITEM_DB_NAME, MONSTER_DB_NAME, SPELL_DB_NAME,
    RACE_DB_NAME, CLASS_DB_NAME, BASE_CLASS_DB_NAME, ABILITY_DB_NAME, SPECAB_DB_NAME
#ifdef USE_TRAITS
    , TRAIT_DB_NAME
#endif
  };
  CString file = rel.Mid(5);
  for (const char *name : databases) if (file.CompareNoCase(name) == 0) return true;
#endif
  return false;
}
void Gather(const CString& stage, const CString& root, std::set<CString, CaseLess>& files, Plan& p)
{
  Enumerate(stage, [&](const CString& leaf, DWORD attr)
  {
    if (attr & FILE_ATTRIBUTE_DIRECTORY)
    {
      if (!ManagedDir(leaf)) Reject("Unexpected directory in staged design:\n" + Join(stage, leaf));
      Plain(Join(stage, leaf), attr, true);
      CString to = Join(root, leaf);
      DWORD target = Attr(to);
      if (target == INVALID_FILE_ATTRIBUTES) p.dirs.push_back(leaf);
      else Plain(to, target, true);
      Enumerate(Join(stage, leaf), [&](const CString& name, DWORD bits)
      {
        CString rel = Join(leaf, name);
        if (!ValidFile(rel)) Reject("Invalid staged filename:\n" + rel);
        Plain(Join(stage, rel), bits, false);
        files.insert(rel);
      });
    }
    else
    {
      if (!ValidFile(leaf)) Reject("Invalid staged filename:\n" + leaf);
      Plain(Join(stage, leaf), attr, false);
      files.insert(leaf);
    }
  });
}
Plan Prepare(const CString& root, const CString& id, const std::vector<CString>& removals)
{
  CString prep = Join(root, prepName), stage = Join(prep, "stage");
  CheckOwner(prep, id);
  CheckDir(Join(prep, "old"));
  Plan p;
  std::set<CString, CaseLess> files;
  Gather(stage, root, files, p);
  if (files.find("Data\\game.dat") == files.end()) Reject("Missing staged design data:\n" + stage);
  for (const auto& rel : removals)
  {
    if (!files.insert(rel).second) Reject("Design file is both written and removed:\n" + rel);
  }
  for (const auto& rel : files)
  {
    SafeParent(root, rel);
    CString dest = Join(root, rel), desired = Join(stage, rel);
    Change e = {rel, FileHash(dest), FileHash(desired)};
    if (e.before != absent && (e.before != e.after || RequiredDataOutput(rel))) CheckSharing(dest);
    if (e.before == e.after) continue;
    if (e.before != absent && rel.Left(6).CompareNoCase("Saves\\") == 0)
      Reject("An existing player save must be preserved:\n" + dest);
    if (e.after == absent && !AllowedRemoval(rel)) Reject("Unexpected missing staged file:\n" + desired);
    if (e.after != absent) FlushPrivate(desired);
    p.files.push_back(e);
  }
  // A first-save folder gets its discoverable game header only after all of its
  // other files have been installed. Participating readers also take the lease.
  auto game = std::find_if(p.files.begin(), p.files.end(), [](const Change& e)
  { return e.rel.CompareNoCase("Data\\game.dat") == 0; });
  if (game != p.files.end() && game->before == absent) std::rotate(game, game+1, p.files.end());
  for (size_t i = 0; i < p.files.size(); ++i)
  {
    const Change& e = p.files[i];
    if (e.before != absent) CopyChecked(Join(root, e.rel), Backup(prep, i), e.before);
  }
  CString sealed = Seal(p, id);
  if ((DWORD)sealed.GetLength() > maxRecord) Reject("Design recovery manifest exceeds its supported size.");
  WriteRecord(prep, "plan", sealed);
  return ParsePlan(prep, id); // Read back what a fresh process will use.
}
void CheckMaterial(const CString& journal, const Plan& p)
{
  CString stage = Join(journal, "stage");
  CheckDir(stage);
  CheckDir(Join(journal, "old"));
  for (size_t i = 0; i < p.files.size(); ++i)
  {
    const Change& e = p.files[i];
    SafeParent(stage, e.rel);
    if (FileHash(Backup(journal, i)) != e.before || FileHash(Join(stage, e.rel)) != e.after)
      Reject("Recovery material is missing or has an unexpected SHA-256 for:\n" + e.rel);
  }
}
enum State { Original, Either, Updated };
void CheckLive(const CString& root, const Plan& p, State state)
{
  for (const auto& d : p.dirs)
  {
    CString dir = Join(root, d);
    DWORD a = Attr(dir);
    if (a != INVALID_FILE_ATTRIBUTES) Plain(dir, a, true);
    if ((state == Updated && a == INVALID_FILE_ATTRIBUTES) || (state == Original && a != INVALID_FILE_ATTRIBUTES))
      Reject("Design directory differs from the recorded generation:\n" + dir);
  }
  for (const auto& e : p.files)
  {
    SafeParent(root, e.rel);
    CString path = Join(root, e.rel), hash = FileHash(path);
    if (!((state != Updated && hash == e.before) || (state != Original && hash == e.after)))
      Reject("Live file differs from the recorded generation. Preserve it for inspection:\n" + path);
  }
}
// Keep both recorded images intact. Only a verified expendable copy is moved
// over a live name; renaming away an intended deletion is also repeatable.
void Install(const CString& root, const CString& journal, const Change& e, size_t index, bool forward)
{
  CString dest = Join(root, e.rel), temp = Join(journal, "transfer");
  CString expected = forward ? e.after : e.before;
  CString current = FileHash(dest);
  if (current == expected) return;
  if (current != (forward ? e.before : e.after)) Reject("Design changed during publication:\n" + dest);
  RemovePrivateFile(temp);
  if (expected == absent)
    Move(dest, temp);
  else
  {
    CString source = forward ? Join(Join(journal, "stage"), e.rel) : Backup(journal, index);
    CopyChecked(source, temp, expected);
    Move(temp, dest, true);
  }
  if (FileHash(dest) != expected) Reject("Installed file did not verify:\n" + dest);
}
void RollBack(const CString& root, const CString& journal, const Plan& p)
{
  CheckLive(root, p, Either);
  bool restored = false;
  for (size_t i = p.files.size(); i-- > 0;)
  {
    const Change& e = p.files[i];
    if (FileHash(Join(root, e.rel)) != e.before)
    {
      Install(root, journal, e, i, false);
      if (!restored) Fault("rollback");
      restored = true;
    }
  }
  for (auto i = p.dirs.rbegin(); i != p.dirs.rend(); ++i)
  {
    CString dir = Join(root, *i);
    if (Present(dir) && !RemoveDirectory(dir)) WinError("Cannot restore the original directory layout", dir);
  }
  CheckLive(root, p, Original);
}
void CleanTrash(const CString& trash, const CString& id)
{
  CheckOwner(trash, id);
  EmptyPrivate(trash, true);
  RemovePrivateFile(Join(trash, "owner"));
  if (!RemoveDirectory(trash)) WinError("Cannot finish recovery cleanup", trash);
}
void Retire(const CString& root, const CString& journal, const CString& id, CString& warning)
{
  // Never delete an active plan or its backup files in place. A killed
  // cleanup may leave only a subset of files, but only in the trash state.
  try
  {
    Fault("cleanup");
    CString trash = Join(root, trashName);
    MoveJournal(journal, trash);
    CleanTrash(trash, id);
  }
  catch (const Failure& e)
  {
    warning = "Design cleanup is pending. Close programs holding recovery files and reopen the design.\n" + e.text;
  }
}
CString RecoveryError(const CString& root, const CString& detail)
{
  return "Design save recovery could not finish. Close other programs using this design and reopen it. "
         "If this persists, keep a copy of the entire design folder including its .dc-save directories "
         "for recovery or restore a verified complete backup.\n" + root + "\n\n" + detail;
}
// A detached cleanup failure cannot invalidate an already verified generation.
void Recover(const CString& root, const CString& id, CString& warning)
{
  CString trash = Join(root, trashName), prep = Join(root, prepName), live = Join(root, liveName);
  if (Present(trash))
  {
    CheckDir(trash);
    if (!Present(Join(trash, "owner")))
    {
      // A process may have exited between removing the last record and
      // removing the now-empty detached folder. Do not delete unowned names.
      bool empty = true;
      Enumerate(trash, [&](const CString&, DWORD){ empty = false; });
      if (!empty) Reject("Unrecognized recovery cleanup directory:\n" + trash);
      warning = "Design cleanup is pending. Inspect and remove the empty directory:\n" + trash;
    }
    else
    {
      CheckOwner(trash, id);
      try { CleanTrash(trash, id); }
      catch (const Failure& e) { warning = "Design cleanup is pending:\n" + e.text; }
    }
  }
  bool active = Present(live), staged = Present(prep);
  if (active && staged) Reject("Conflicting recovery directories:\n" + live + "\n" + prep);
  if (!active && !staged) return;
  CString journal = active ? live : prep;
  CheckOwner(journal, id);
  if (active)
  {
    Plan p = ParsePlan(journal, id);
    if (Present(Join(journal, "commit")))
    {
      if (ReadRecord(journal, "commit") != p.checksum + "\n") Reject("Commit record differs from the sealed plan:\n" + journal);
      CheckLive(root, p, Updated);
      // The committed live files are already verified. An inaccessible
      // private backup prevents cleanup, not reading those live files.
      try { CheckMaterial(journal, p); }
      catch (const Failure& e)
      {
        warning = "The committed design is verified and can be opened. Private recovery material could not "
                  "be verified. Keep the recovery directory and inspect it before another save.\n"
                  + journal + "\n" + e.text;
        return;
      }
    }
    else
    {
      CheckMaterial(journal, p);
      RollBack(root, journal, p);
    }
  }
  Retire(root, journal, id, warning);
}
} // namespace

bool HashDesignFile(const CString& path, CString& digest, CString& error)
{
  try
  {
    digest = FileHash(path);
    if (digest == absent) Reject("Missing file: " + path);
    return true;
  }
  catch (const Failure& failure) { error = failure.text; return false; }
}

DesignReadGuard::DesignReadGuard() : mutex(NULL) {}
DesignReadGuard::~DesignReadGuard()
{
  if (mutex) { ReleaseMutex(mutex); CloseHandle(mutex); }
}
bool DesignReadGuard::Acquire(const CString& directory, CString& error)
{
  if (mutex) { error = "This design-access lease is already in use."; return false; }
  root = directory;
  root.TrimRight("\\/");
  if (root.IsEmpty() || root.Right(1) == ":") { error = "Choose a design folder."; return false; }
  Handle dir(CreateFile(root, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL));
  BY_HANDLE_FILE_INFORMATION info;
  if (dir.h == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(dir.h, &info)
      || !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !(info.nFileIndexHigh || info.nFileIndexLow))
  {
    error = "Cannot identify the design directory for safe access:\n" + root;
    return false;
  }
  identity.Format("%08lx-%08lx%08lx", info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow);
  HANDLE handle = CreateMutex(NULL, FALSE, "Global\\DungeonCraft-Design-" + identity);
  if (handle)
  {
    DWORD wait = WaitForSingleObject(handle, 0);
    if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
    {
      mutex = handle;
      return true;
    }
    CloseHandle(handle);
  }
  error = "Cannot access this design while another player or editor is using it. "
          "Close that session and try again.\n" + root;
  return false;
}
bool DesignReadGuard::Open(const CString& directory, CString& error)
{
  error.Empty();
  if (!Acquire(directory, error)) return false;
  if (writer && identity == writingIdentity)
  {
    if (!publishing) return true;
    error = "The design is being published. Retry when saving finishes.\n" + root;
    return false;
  }
  try
  {
    Recover(root, identity, error); // A verified generation may have a cleanup warning.
    return true;
  }
  catch (const Failure& e) { error = RecoveryError(root, e.text); return false; }
}
bool DesignReadGuard::OpenForInspection(const CString& directory, CString& error)
{
  error.Empty();
  if (!Acquire(directory, error)) return false;
  try
  {
    if ((writer && identity == writingIdentity) || Present(Join(root, prepName))
        || Present(Join(root, liveName)) || Present(Join(root, trashName)))
      Reject("A saved generation needs recovery or cleanup. Reopen the design normally before validating or exporting.\n" + root);
    return true;
  }
  catch (const Failure& failure) { error = failure.text; return false; }
}
bool DesignReadGuard::OpenOrReport(const CString& directory)
{
  CString error;
  if (Open(directory, error))
  {
    // A nested level read must not repeat the same warning during startup.
    static thread_local CString previousWarning;
    if (!error.IsEmpty() && error != previousWarning)
      ::MessageBox(NULL, error, "Design Save Recovery", MB_OK | MB_ICONWARNING);
    previousWarning = error;
    return true;
  }
  ::MessageBox(NULL, error, "Design Save Recovery", MB_OK | MB_ICONERROR);
  return false;
}

DesignSaveTransaction::DesignSaveTransaction() : staging(false) {}
DesignSaveTransaction::~DesignSaveTransaction()
{
  CString ignored;
  Abort(ignored);
}
CString DesignSaveTransaction::StageDir() const { return Join(Join(guard.root, prepName), "stage\\"); }
bool DesignSaveTransaction::Begin(const CString& dest, CString& error)
{
  error.Empty();
  if (writer) { error = "A design save is already active."; return false; }
  if (!guard.Acquire(dest, error)) return false;
  try
  {
    CString warning;
    Recover(guard.root, guard.identity, warning);
    if (!warning.IsEmpty()) Reject(warning);
    CString prep = Join(guard.root, prepName);
    MakeDir(prep);
    WriteRecord(prep, "owner", Owner(guard.identity));
    staging = true;
    writer = this;
    writingIdentity = guard.identity;
    MakeDir(Join(prep, "stage"));
    MakeDir(Join(prep, "old"));
    return true;
  }
  catch (const Failure& e) { error = RecoveryError(guard.root, e.text); Abort(error); return false; }
}
bool DesignSaveTransaction::Remove(const CString& relative, CString& error)
{
  if (!staging || !AllowedRemoval(relative)) { error = "Invalid design file removal:\n" + relative; return false; }
  removals.push_back(relative);
  return true;
}
void DesignSaveTransaction::Abort(CString& error)
{
  if (staging)
  {
    CString warning;
    Retire(guard.root, Join(guard.root, prepName), guard.identity, warning);
    if (!warning.IsEmpty()) error += "\n" + warning;
    staging = false;
  }
  if (writer == this) { writer = NULL; writingIdentity.Empty(); publishing = false; }
}
bool DesignSaveTransaction::Commit(CString& error, CString& warning)
{
  error.Empty();
  warning.Empty();
  if (!staging) { error = "Design save was not prepared."; return false; }
  CString prep = Join(guard.root, prepName), live = Join(guard.root, liveName);
  bool committed = false;
  try
  {
    Fault("staging");
    Plan p = Prepare(guard.root, guard.identity, removals);
    CheckMaterial(prep, p);
    CheckLive(guard.root, p, Original);
    MoveJournal(prep, live);
    staging = false;
    publishing = true;
    for (const auto& d : p.dirs) MakeDir(Join(guard.root, d));
    for (size_t i = 0; i < p.files.size(); ++i)
    {
      Install(guard.root, live, p.files[i], i, true);
      if (i == 0) Fault("publishing");
      if (i == 1) Fault("second-publish");
    }
    CheckLive(guard.root, p, Updated);
    // This flushed, atomically named decision is the commit point.
    WriteRecord(live, "commit", p.checksum + "\n");
    committed = true;
    Fault("committed");
    Retire(guard.root, live, guard.identity, warning);
  }
  catch (const Failure& e)
  {
    if (committed) warning = "The design was saved. Cleanup is pending.\n" + e.text;
    else
    {
      error = e.text;
      if (!staging)
      {
        try
        {
          CString recoveryWarning;
          Recover(guard.root, guard.identity, recoveryWarning);
          if (!recoveryWarning.IsEmpty()) error += "\n" + recoveryWarning;
        }
        catch (const Failure& r) { error += "\n" + RecoveryError(guard.root, r.text); }
      }
    }
  }
  Abort(error);
  return committed;
}


