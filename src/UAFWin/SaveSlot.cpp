// Dungeon Craft continuation, 2026-11-24. GPL-2.0-or-later.
#include "..\Shared\stdafx.h"
#include "Externs.h"
#include "SaveSlot.h"
#include <wincrypt.h>

namespace {
struct Digest { BYTE bytes[32]; };
struct Receipt { DWORD magic; Digest oldFile, newFile; };
const DWORD receiptVersion = 0x31524344; // DCR1, little endian

CString WinError(const char *action, DWORD code)
{
  CString message;
  message.Format("%s (Windows error %lu).", action, code);
  return message;
}

void Require(BOOL ok, const char *action)
{
  if (!ok) throw WinError(action, GetLastError());
}

bool Exists(const CString& path)
{
  DWORD attrs = GetFileAttributes(path);
  if (attrs != INVALID_FILE_ATTRIBUTES)
  {
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) throw CString("A directory occupies a save file name.");
    return true;
  }
  DWORD code = GetLastError();
  if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return false;
  throw WinError("Cannot inspect save files", code);
}

struct HashHandles
{
  HCRYPTPROV provider;
  HCRYPTHASH hash;
  HashHandles() : provider(0), hash(0) {}
  ~HashHandles() { if (hash) CryptDestroyHash(hash); if (provider) CryptReleaseContext(provider, 0); }
};

Digest Fingerprint(CFile& file)
{
  HashHandles handles;
  Require(CryptAcquireContext(&handles.provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT), "Cannot initialize SHA-256");
  Require(CryptCreateHash(handles.provider, CALG_SHA_256, 0, 0, &handles.hash), "Cannot initialize save hash");
  BYTE buffer[16384];
  UINT n;
  while ((n = file.Read(buffer, sizeof(buffer))) != 0)
    Require(CryptHashData(handles.hash, buffer, n, 0), "Cannot hash save data");
  Digest digest;
  DWORD size = sizeof(digest);
  Require(CryptGetHashParam(handles.hash, HP_HASHVAL, digest.bytes, &size, 0), "Cannot finish save hash");
  file.SeekToBegin();
  return digest;
}

Digest Fingerprint(const CString& path)
{
  CFile file(path, CFile::modeRead | CFile::shareDenyWrite);
  return Fingerprint(file);
}

bool Same(const Digest& a, const Digest& b) { return memcmp(&a, &b, sizeof(a)) == 0; }

Receipt ReadReceipt(const CString& path)
{
  CFile file(path + ".txn", CFile::modeRead | CFile::shareDenyWrite);
  Receipt receipt;
  if (file.GetLength() != sizeof(receipt) || file.Read(&receipt, sizeof(receipt)) != sizeof(receipt)
      || receipt.magic != receiptVersion)
    throw CString("The recovery receipt is incomplete or unrecognized. Keep the files and use another slot.");
  return receipt;
}

void CreateExclusive(CFile& file, const CString& path)
{
  file.m_hFile = CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
  Require(file.m_hFile != INVALID_HANDLE_VALUE, "Cannot create a new save file");
}

void MoveIntoEmptyName(const CString& from, const CString& to)
{
  Require(MoveFileEx(from, to, MOVEFILE_WRITE_THROUGH), "Cannot rename save file");
}

// A prior interrupted or committed exchange may still own the fixed rollback
// names. Only retire a backup when the canonical file is a recorded generation.
void FinishPreviousExchange(const CString& path)
{
  const CString backup = path + ".bak";
  if (Exists(backup))
  {
    Receipt r = ReadReceipt(path);
    if (!Same(Fingerprint(backup), r.oldFile))
      throw CString("Recovery copy failed its SHA-256 check. Keep these files and use another slot.");
    if (!Exists(path)) MoveIntoEmptyName(backup, path);
    else
    {
      Digest present = Fingerprint(path);
      if (!Same(present, r.newFile) && !Same(present, r.oldFile))
        throw CString("Slot and recovery copy need review. Keep both and save to another slot.");
      Require(DeleteFile(backup), "Cannot retire the previous recovery copy");
    }
  }
  if (Exists(path + ".txn"))
    Require(DeleteFile(path + ".txn"), "Cannot retire the previous recovery receipt");
}

CString ExceptionText(CException *error)
{
  TCHAR buffer[512] = {};
  error->GetErrorMessage(buffer, _countof(buffer));
  error->Delete();
  return *buffer ? CString(buffer) : CString("File or archive operation failed.");
}

struct SlotLock
{
  HANDLE handle;
  explicit SlotLock(const CString& path)
    : handle(CreateFile(path + ".lock", GENERIC_READ | DELETE, 0, NULL, OPEN_ALWAYS,
                        FILE_FLAG_DELETE_ON_CLOSE, NULL))
  { Require(handle != INVALID_HANDLE_VALUE, "Cannot lock this save slot"); }
  ~SlotLock() { CloseHandle(handle); }
};
}

CString PlayerSlotPath(int number)
{
  CString leaf;
  leaf.Format("Save%c.pty", 'A' + number);
  return GetSavePath() + leaf;
}

bool PlayerSlotExists(int number)
{
  CString path = PlayerSlotPath(number);
  return FileExists(path) || FileExists(path + ".bak");
}

bool OpenPlayerSlot(const CString& path, CFile& file, CString& detail)
{
  try
  {
    if (!Exists(path + ".bak"))
    {
      if (!file.Open(path, CFile::modeRead | CFile::shareDenyWrite))
        throw CString("Cannot open this slot. Close any other writer and retry.");
      return true;
    }
    Receipt r = ReadReceipt(path);
    if (Exists(path))
    {
      CFileException e;
      if (!file.Open(path, CFile::modeRead | CFile::shareDenyWrite, &e))
        throw WinError("Cannot open the current save", e.m_lOsError);
      Digest d = Fingerprint(file);
      if (Same(d, r.newFile) || Same(d, r.oldFile)) return true;
      file.Close();
    }
    if (!file.Open(path + ".bak", CFile::modeRead | CFile::shareDenyWrite)
        || !Same(Fingerprint(file), r.oldFile))
      throw CString("No verified recovery copy is available for this slot.");
    detail = "Recovered the previous save from its verified backup.";
    WriteDebugString("%s: %s\n", (LPCSTR)path, (LPCSTR)detail);
    return true;
  }
  catch (const CString& reason) { detail = reason; }
  catch (CException *error) { detail = ExceptionText(error); }
  file.Abort();
  WriteDebugString("Cannot open %s: %s\n", (LPCSTR)path, (LPCSTR)detail);
  return false;
}

#ifdef DC_SAVE_TEST
void SaveSlotTestPoint(int number, const char *point)
{
  char slot[4] = {}, selected[64] = {};
  if (GetEnvironmentVariableA("DC_SAVE_TEST_SLOT", slot, sizeof(slot)) != 1
      || slot[0] != 'A' + number) return;
  DWORD length = GetEnvironmentVariableA("DC_SAVE_TEST_POINT", selected, sizeof(selected));
  if (!length || length >= sizeof(selected) || strcmp(selected, point)) return;
  SetEnvironmentVariableA("DC_SAVE_TEST_POINT", NULL);
  WriteDebugString("SAVE TEST CHECKPOINT %s\n", point);
  if (!strncmp(point, "pause-", 6)) Sleep(INFINITE);
  throw CString("Injected failure at ") + point + ".";
}
#endif

bool WritePlayerSlot(int number, void (*serialize)(CFile&, int), CString& detail)
{
  const CString path = PlayerSlotPath(number);
  const CString backup = path + ".bak", journal = path + ".txn";
  CString stage;
  bool ownStage = false, ownReceipt = false, movedOld = false, committed = false;
  CFile output;
  try
  {
    SlotLock lock(path);
    // Keep serialization, rollback and cleanup inside the same writer lock.
    try
    {
      GUID id;
      if (FAILED(CoCreateGuid(&id))) throw CString("Cannot name the staging file.");
      WCHAR uuid[40];
      StringFromGUID2(id, uuid, _countof(uuid));
      stage = path + "." + CString(uuid) + ".tmp";
      SaveSlotTestPoint(number, "create");
      CreateExclusive(output, stage);
      ownStage = true;
      serialize(output, number);
      SaveSlotTestPoint(number, "flush");
      output.Flush();
      SaveSlotTestPoint(number, "close");
      output.Close();

      FinishPreviousExchange(path);
      if (Exists(path))
      {
        Receipt r = {receiptVersion};
        r.oldFile = Fingerprint(path);
        r.newFile = Fingerprint(stage);
        CreateExclusive(output, journal);
        ownReceipt = true;
        output.Write(&r, sizeof(r));
        output.Flush();
        output.Close();
      }
      SaveSlotTestPoint(number, "pause-before-replace");
      if (ownReceipt)
      {
        MoveIntoEmptyName(path, backup);
        movedOld = true;
        SaveSlotTestPoint(number, "pause-between-renames");
      }
      SaveSlotTestPoint(number, "replace");
      MoveIntoEmptyName(stage, path);
      committed = true;
      ownStage = false;
      SaveSlotTestPoint(number, "pause-after-replace");
      if (movedOld)
      {
        SaveSlotTestPoint(number, "cleanup");
        Require(DeleteFile(backup), "Cannot remove recovery copy");
        movedOld = false;
        Require(DeleteFile(journal), "Cannot remove recovery receipt");
        ownReceipt = false;
      }
    }
    catch (const CString& reason) { detail = reason; }
    catch (CException *error) { detail = ExceptionText(error); }
    catch (...) { detail = "Save serialization failed."; }
    output.Abort();
    if (!committed && movedOld)
    {
      if (MoveFileEx(backup, path, MOVEFILE_WRITE_THROUGH)) movedOld = false;
      else detail += " The previous generation is retained for recovery.";
    }
    if (!committed && ownReceipt && !movedOld && !DeleteFile(journal))
      WriteDebugString("Retained %s (Windows error %lu).\n", (LPCSTR)journal, GetLastError());
    if (ownStage && !DeleteFile(stage))
      WriteDebugString("Retained unused stage %s (Windows error %lu).\n", (LPCSTR)stage, GetLastError());
  }
  catch (const CString& reason) { detail = reason; }
  if (committed && !detail.IsEmpty()) detail = "Save complete. Cleanup pending. " + detail;
  WriteDebugString("%s slot %c: %s %s\n", committed ? "Saved" : "Cannot save", 'A' + number,
                   (LPCSTR)path, (LPCSTR)detail);
  return committed;
}
