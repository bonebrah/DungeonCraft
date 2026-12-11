// SPDX-License-Identifier: GPL-2.0-or-later
// Original Dungeon Craft continuation implementation, 2026-11-25.

#include "../foss/compat/CompatString.h"



#include <memory>
#include <shobjidl.h>
#include "EditorFolderPicker.h"

namespace {
struct Release { void operator()(IUnknown* p) const { p->Release(); } };
struct FreePath { void operator()(wchar_t* p) const { CoTaskMemFree(p); } };
}

HRESULT ChooseEditorFolder(HWND owner, LPCWSTR title, const CString& initial, CString& folder)
{
  // The editor initializes COM on its UI thread before opening a design.
  IFileOpenDialog* rawDialog = nullptr;
  HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&rawDialog));
  std::unique_ptr<IFileOpenDialog, Release> dialog(rawDialog);
  FILEOPENDIALOGOPTIONS options = 0;
  if (SUCCEEDED(hr)) hr = dialog->GetOptions(&options);
  if (SUCCEEDED(hr)) hr = dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM |
                                             FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR);
  if (SUCCEEDED(hr)) hr = dialog->SetTitle(title);
  if (SUCCEEDED(hr) && !initial.IsEmpty()) {
    IShellItem* start = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(CStringW(initial), NULL, IID_PPV_ARGS(&start))))
    {
      std::unique_ptr<IShellItem, Release> initialItem(start);
      dialog->SetFolder(initialItem.get()); // The initial location is a hint.
    }
  }
  if (SUCCEEDED(hr)) hr = dialog->Show(owner);
  if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) return S_FALSE;
  IShellItem* rawItem = nullptr;
  if (SUCCEEDED(hr)) hr = dialog->GetResult(&rawItem);
  std::unique_ptr<IShellItem, Release> item(rawItem);
  PWSTR rawPath = nullptr;
  if (SUCCEEDED(hr)) hr = item->GetDisplayName(SIGDN_FILESYSPATH, &rawPath);
  std::unique_ptr<wchar_t, FreePath> path(rawPath);
  if (SUCCEEDED(hr)) {
    // Existing design and runtime paths use the Windows ANSI code page.
    CString selected(path.get());
    if (wcscmp(CStringW(selected).GetString(), path.get()) != 0 || selected.GetLength() >= MAX_PATH) {
      ::MessageBoxW(owner, L"Choose a shorter folder path that can be represented in the Windows system code page.",
                    title, MB_OK | MB_ICONERROR);
      return E_INVALIDARG;
    }
    folder = selected;
    return S_OK;
  }
  wchar_t error[80];
  swprintf(error, 80, L"Windows could not select a filesystem folder (0x%08lX).", static_cast<unsigned long>(hr));
  ::MessageBoxW(owner, error, title, MB_OK | MB_ICONERROR);
  return hr;
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
