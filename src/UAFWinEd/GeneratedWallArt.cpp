// SPDX-License-Identifier: GPL-2.0-or-later
#include "..\Shared\stdafx.h"
#include "UAFWinEd.h"
#include "GlobalData.h"
#include "Level.h"
#include "GeneratedWallArt.h"

bool SameDesignFile(const CString &a, const CString &b);

namespace GeneratedWallArt
{
namespace
{
struct Import
{
  CString folder, path, leaf, authorizedTarget, before;
  void Clean() const
  {
    if (!path.IsEmpty()) ::DeleteFile(path);
    if (!before.IsEmpty()) ::DeleteFile(before);
    if (!folder.IsEmpty()) ::RemoveDirectory(folder);
  }
};
struct Imports
{
  std::vector<Import> entries;
  ~Imports() { for (const Import &i : entries) i.Clean(); }
};
Imports &pending() { static Imports list; return list; }

CString &file(WallSetSlotMemType &slot, int layer)
{
  if (layer == 1) return slot.doorFile;
  if (layer == 2) return slot.overlayFile;
  return slot.wallFile;
}

bool safeLeaf(const CString &leaf)
{
  if (leaf.GetLength() <= 4 || leaf.GetLength() > 100 || leaf.Right(4).CompareNoCase(".png")
      || leaf[0] == '.' || leaf[0] == ' ' || leaf.FindOneOf("\\/:*?\"<>|") >= 0) return false;
  for (int i = 0; i < leaf.GetLength(); ++i) if ((unsigned char)leaf[i] < 32) return false;
  // Windows interprets device names even when followed by an extension.
  CString stem(leaf.Left(leaf.Find('.')));
  stem.TrimRight();
  stem.MakeUpper();
  return stem != "CON" && stem != "PRN" && stem != "AUX" && stem != "NUL"
         && stem != "CONIN$" && stem != "CONOUT$"
         && !(stem.GetLength() == 4 && (stem.Left(3) == "COM" || stem.Left(3) == "LPT")
              && (stem[3] >= '0' && stem[3] <= '9'));
}

const Import *lookup(const CString &path)
{
  for (const Import &i : pending().entries)
    if (!i.path.CompareNoCase(path)) return &i;
  return NULL;
}

bool noFile(DWORD attributes, DWORD why)
{
  return attributes == INVALID_FILE_ATTRIBUTES && (why == ERROR_FILE_NOT_FOUND || why == ERROR_PATH_NOT_FOUND);
}
}

bool Create(CDialog &owner, const WallTexture::Image &image, const CString &leaf,
            int slot, int layer, CString &path, CString &error)
{
  if (!safeLeaf(leaf)) { error = "Enter a Windows filename ending in .png, without a folder (up to 100 characters)."; return false; }
  const CString target = rte.WallArtDir() + leaf;
  for (int s = 1; s < MAX_WALLSETS; ++s) for (int l = 0; l < 3; ++l)
  {
    const CString &other = file(WallSets[s], l);
    if ((s == slot && l == layer) || other.IsEmpty()) continue;
    CString basename(other);
    StripFilenamePath(basename);
    if (!basename.CompareNoCase(leaf) && other != basename && other.CompareNoCase(target))
    {
      error = "Another imported picture already uses this filename. Choose another filename.";
      return false;
    }
  }
  DWORD attributes = ::GetFileAttributes(target), why = ::GetLastError();
  const bool exists = !noFile(attributes, why);
  Import entry;
  if (exists)
  {
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))
        || !WallTexture::IsGeneratedPng(target))
    {
      error = "This name is already in use. Choose another filename to preserve the existing artwork.";
      return false;
    }
  }
  TCHAR temp[MAX_PATH]; GUID id;
  DWORD n = ::GetTempPath(_countof(temp), temp);
  if (!n || n >= _countof(temp) || FAILED(::CoCreateGuid(&id)))
  { error = "Cannot locate a private folder for the generated image."; return false; }
  WCHAR guid[40];
  ::StringFromGUID2(id, guid, _countof(guid));
  entry.folder = CString(temp) + "DC-wall-" + CString(guid);
  if (entry.folder.GetLength() + 2 + leaf.GetLength() >= MAX_PATH || !::CreateDirectory(entry.folder, NULL))
  { error = "Cannot create a private folder for the generated image. Check the temporary path."; return false; }
  entry.path = entry.folder + "\\" + leaf;
  if (exists)
  {
    entry.before = entry.folder + "\\original.snapshot";
    entry.authorizedTarget = target;
    if (!::CopyFile(target, entry.before, TRUE) || !WallTexture::IsGeneratedPng(entry.before))
    { entry.Clean(); error = "The existing generated image could not be checked. Choose another filename."; return false; }
    ::SetFileAttributes(entry.before, FILE_ATTRIBUTE_NORMAL);
    const int reply = owner.MessageBox("Replace this previously generated sheet when saving the design?\n"
      "All slots using this file will see the new artwork.\n\n" + target +
      "\n\nYes replaces it. No lets you choose a different filename.",
      "Replace generated artwork?", MB_YESNOCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2);
    if (reply != IDYES) { entry.Clean(); error.Empty(); if (reply == IDCANCEL) owner.EndDialog(IDCANCEL); return false; }
  }
  entry.leaf = leaf;
  if (!WallTexture::WriteNewPng(entry.path, image, error)) { entry.Clean(); return false; }
  pending().entries.push_back(entry);
  path = entry.path;
  return true;
}

bool ValidateStaged(CString &error)
{
  if (pending().entries.empty()) return true;
  for (int s = 1; s < MAX_WALLSETS; ++s) for (int l = 0; l < 3; ++l)
  {
    const Import *i = lookup(file(WallSets[s], l));
    if (!i) continue;
    const CString dest = rte.WallArtDir() + i->leaf;
    const DWORD attr = ::GetFileAttributes(dest), why = ::GetLastError();
    if (!noFile(attr, why) && (attr == INVALID_FILE_ATTRIBUTES || (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        || (!SameDesignFile(dest, i->path)
            && (i->authorizedTarget.CompareNoCase(dest) || !SameDesignFile(dest, i->before)))))
    { error = "The destination artwork has changed or already exists. Choose a different generated filename or design folder:\n" + dest; return false; }
    // Detect a second import with the same basename or a failed copy before publication.
    if (!SameDesignFile(i->path, DesignSaveOutputPath(dest)))
    { error = "The generated image could not be staged intact. Check the resource filename:\n" + dest; return false; }
  }
  return true;
}

void PortableLevelReferences()
{
  if (pending().entries.empty()) return;
  for (int s = 1; s < MAX_WALLSETS; ++s) for (int l = 0; l < 3; ++l)
  {
    const Import *i = lookup(file(WallSets[s], l));
    if (i) file(levelData.m_WallSets[s], l) = i->leaf;
  }
}

void Published()
{
  if (pending().entries.empty()) return;
  for (int s = 1; s < MAX_WALLSETS; ++s) for (int l = 0; l < 3; ++l)
  {
    CString &live = file(WallSets[s], l);
    const Import *i = lookup(live);
    if (!i) continue;
    const CString dest = rte.WallArtDir() + i->leaf;
    // All layers sharing a replaced PNG must reload its published contents.
    if (pWallSlotMgr)
    {
      pWallSlotMgr->InvalidateSurface(i->path);
      pWallSlotMgr->InvalidateSurface(i->leaf);
      pWallSlotMgr->InvalidateSurface(dest);
    }
    for (int t = 1; t < MAX_WALLSETS; ++t) for (int k = 0; k < 3; ++k)
    {
      WallSetSlotMemType &slot = WallSets[t];
      CString &name = file(slot, k);
      if (name.CompareNoCase(i->path) && name.CompareNoCase(i->leaf) && name.CompareNoCase(dest)) continue;
      name = i->leaf;
      if (k == 0) { slot.wallHash = 0; slot.wallSurface = -1; }
      else if (k == 1) { slot.doorHash = 0; slot.doorSurface = -1; }
      else { slot.overlayHash = 0; slot.overlaySurface = -1; }
    }
  }
  Discard();
}

size_t Mark() { return pending().entries.size(); }

void Rewind(size_t mark)
{
  auto &entries = pending().entries;
  while (entries.size() > mark) { entries.back().Clean(); entries.pop_back(); }
}
void Discard() { Rewind(0); }
}
