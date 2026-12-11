// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "WallTexture.h"

class CWallTextureDlg : public CDialog
{
public:
  CWallTextureDlg(int selected, CWnd *parent);
  int slot, layer;
  CString importPath;
protected:
  BOOL OnInitDialog() override;
  void OnOK() override;
  BOOL OnCommand(WPARAM wParam, LPARAM lParam) override;
  afx_msg void OnTimer(UINT_PTR timer);
  afx_msg void OnDrawItem(int id, LPDRAWITEMSTRUCT item);
  DECLARE_MESSAGE_MAP()
private:
  CComboBox *Combo(int id) { return static_cast<CComboBox *>(GetDlgItem(id)); }
  void SuggestName();
  void MatchSlotFormat();
  bool Refresh();
  bool Number(int id, double &value);
  bool initialized = false;
  CString loadedPath, previousSuggestion;
  std::vector<WallTexture::Format> formats;
  WallTexture::Image texture, sheet, corridor;
};
