// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-11-25: select export destinations with the Windows common item dialog.
#include "..\Shared\stdafx.h"
#include "UAFWinEd.h"
#include "GlobalData.h"
#include "resource.h"
#include "EditorFolderPicker.h"
#include "GameToolsDlg.h"
#include "EditorDialogLayout.h"

namespace {
using GameValidation::Severity;

const char *SeverityName(Severity severity)
{
  if (severity == Severity::Error) return "Error";
  if (severity == Severity::Warning) return "Warning";
  return "Information";
}

class ValidationDialog : public CDialog
{
public:
  ValidationDialog(CWnd &owner, const GameValidation::Findings &rows, bool exporting)
    : CDialog(IDD_GAME_VALIDATION, &owner), rows(rows), exporting(exporting), level(-1) {}
  int level;
protected:
  const GameValidation::Findings &rows;
  const bool exporting;
  CListCtrl list;
  CComboBox filter;
  BOOL OnInitDialog() override
  {
    CDialog::OnInitDialog();
    list.SubclassDlgItem(IDC_GV_LIST, this);
    filter.SubclassDlgItem(IDC_GV_FILTER, this);
    for (const char *label : {"All findings", "Errors", "Warnings", "Information"}) filter.AddString(label);
    filter.SetCurSel(0);
    list.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    CRect rc; list.GetClientRect(rc);
    int w = rc.Width() - GetSystemMetrics(SM_CXVSCROLL) - 3;
    list.InsertColumn(0, "Severity", LVCFMT_LEFT, w*14/100);
    list.InsertColumn(1, "Location", LVCFMT_LEFT, w*33/100);
    list.InsertColumn(2, "Finding", LVCFMT_LEFT, w*53/100);
    int errors=0, warnings=0;
    for (const auto &row : rows) {
      if (row.severity == Severity::Error) ++errors;
      if (row.severity == Severity::Warning) ++warnings;
    }
    CString summary;
    summary.Format("%d errors, %d warnings, %u informational findings.%s", errors, warnings,
                   (unsigned)(rows.size()-errors-warnings),
                   exporting && errors ? "  Correct the errors before exporting." : "");
    SetDlgItemText(IDC_GV_SUMMARY, summary);
    if (!exporting) GetDlgItem(IDOK)->ShowWindow(SW_HIDE);
    GetDlgItem(IDOK)->EnableWindow(exporting && !errors);
    auto &layout = EditorDialogLayout::Start(*this);
    auto anchor = [&](int id, int x, int y, int w, int h) {
      EditorDialogLayout::Anchor(layout, GetDlgItem(id)->m_hWnd, x, y, w, h);
    };
    anchor(IDC_GV_SUMMARY, 0, 0, 100, 0);
    anchor(IDC_GV_LIST, 0, 0, 100, 100);
    anchor(IDC_GV_DETAIL_LABEL, 0, 100, 0, 0);
    anchor(IDC_GV_DETAIL, 0, 100, 100, 0);
    anchor(IDC_GV_LEVEL, 0, 100, 0, 0);
    anchor(IDOK, 100, 100, 0, 0);
    anchor(IDCANCEL, 100, 100, 0, 0);
    Filter();
    return TRUE;
  }
  afx_msg void OnSize(UINT type, int cx, int cy)
  {
    CDialog::OnSize(type, cx, cy);
    if (!list.GetSafeHwnd() || list.GetHeaderCtrl()->GetItemCount() < 3) return;
    // Fill the space remaining after the user-adjustable severity and location columns.
    list.SetColumnWidth(2, LVSCW_AUTOSIZE_USEHEADER);
  }
  afx_msg void Filter()
  {
    int selected = filter.GetCurSel();
    list.SetRedraw(FALSE);
    list.DeleteAllItems();
    for (size_t i = 0; i < rows.size(); ++i) {
      const auto &row = rows[i];
      if ((selected == 1 && row.severity != Severity::Error) ||
          (selected == 2 && row.severity != Severity::Warning) ||
          (selected == 3 && row.severity != Severity::Info)) continue;
      int at = list.InsertItem(list.GetItemCount(), SeverityName(row.severity));
      list.SetItemText(at, 1, row.location);
      list.SetItemText(at, 2, row.description);
      list.SetItemData(at, i);
    }
    if (list.GetItemCount()) list.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    list.SetRedraw(TRUE);
    list.Invalidate();
    Detail();
  }
  void Detail()
  {
    int at = list.GetNextItem(-1, LVNI_SELECTED);
    CString detail;
    bool canGo = false;
    if (at >= 0) {
      const auto &row = rows[list.GetItemData(at)];
      detail = row.location + "\r\n" + row.description + "\r\n" + row.correction;
      canGo = row.level >= 0 && row.level < MAX_LEVELS && globalData.levelInfo.stats[row.level].used;
    }
    SetDlgItemText(IDC_GV_DETAIL, detail);
    GetDlgItem(IDC_GV_LEVEL)->EnableWindow(canGo);
  }
  afx_msg void Changed(NMHDR *, LRESULT *result) { Detail(); *result = 0; }
  afx_msg void Go()
  {
    int at = list.GetNextItem(-1, LVNI_SELECTED);
    if (at >= 0 && GetDlgItem(IDC_GV_LEVEL)->IsWindowEnabled()) {
      level = rows[list.GetItemData(at)].level;
      EndDialog(IDCANCEL);
    }
  }
  void OnOK() override {
    if (exporting && GetDlgItem(IDOK)->IsWindowEnabled()) CDialog::OnOK();
    else if (!exporting) CDialog::OnCancel();
  }
  DECLARE_MESSAGE_MAP()
};
BEGIN_MESSAGE_MAP(ValidationDialog, CDialog)
  ON_WM_SIZE()
  ON_CBN_SELCHANGE(IDC_GV_FILTER, Filter)
  ON_NOTIFY(LVN_ITEMCHANGED, IDC_GV_LIST, Changed)
  ON_BN_CLICKED(IDC_GV_LEVEL, Go)
END_MESSAGE_MAP()

class ExportDialog : public CDialog
{
public:
  ExportDialog(CWnd &owner, const GameExport::Options &initial)
    : CDialog(IDD_GAME_EXPORT, &owner), options(initial) {}
  CString output;
protected:
  GameExport::Options options;
  CComboBox slots;
  BOOL OnInitDialog() override
  {
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_GE_NAME, options.gameName);
    SetDlgItemText(IDC_GE_EXE, options.executableName);
    slots.SubclassDlgItem(IDC_GE_PARTY, this);
    slots.AddString("None");
    CString dir(options.designDir); dir.TrimRight("\\/");
    for (int letter='A'; letter<='Z'; ++letter) {
      CString file; file.Format("Save%c.pty", letter);
      DWORD attr = GetFileAttributes(dir + "\\Saves\\" + file);
      if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) slots.AddString(file);
    }
    slots.SetCurSel(0);
    return TRUE;
  }
  afx_msg void Browse()
  {
    CString folder, initial;
    GetDlgItemText(IDC_GE_PARENT, initial);
    if (ChooseEditorFolder(GetSafeHwnd(), L"Choose a folder to contain the exported game", initial, folder) == S_OK)
      SetDlgItemText(IDC_GE_PARENT, folder);
  }
  void OnOK() override
  {
    GetDlgItemText(IDC_GE_PARENT, options.destinationParent); options.destinationParent.Trim();
    GetDlgItemText(IDC_GE_NAME, options.gameName); options.gameName.Trim();
    GetDlgItemText(IDC_GE_EXE, options.executableName); options.executableName.Trim();
    options.partyFile.Empty();
    if (slots.GetCurSel() > 0) slots.GetLBText(slots.GetCurSel(), options.partyFile);
    options.includeCharacters = IsDlgButtonChecked(IDC_GE_CHARS) == BST_CHECKED;
    CString error;
    {
      CWaitCursor wait;
      if (GameExport::Publish(options, output, error)) { CDialog::OnOK(); return; }
    }
    MessageBox(error, "Export Game", MB_OK | MB_ICONWARNING);
  }
  DECLARE_MESSAGE_MAP()
};
BEGIN_MESSAGE_MAP(ExportDialog, CDialog)
  ON_BN_CLICKED(IDC_GE_BROWSE, Browse)
END_MESSAGE_MAP()
}

INT_PTR ReviewGame(CWnd &owner, const GameValidation::Findings &findings,
                   bool exporting, int &requestedLevel)
{
  ValidationDialog dlg(owner, findings, exporting);
  INT_PTR result = dlg.DoModal();
  requestedLevel = dlg.level;
  return result;
}

bool ChooseGamePackage(CWnd &owner, GameExport::Options options, CString &packageDir)
{
  ExportDialog dlg(owner, options);
  if (dlg.DoModal() != IDOK) return false;
  packageDir = dlg.output;
  return true;
}
