// SPDX-License-Identifier: GPL-2.0-or-later
#include "..\Shared\stdafx.h"
#include "resource.h"
#include "UAFWinEd.h"
#include "GlobalData.h"
#include "Level.h"
#include "GeneratedWallArt.h"
#include "WallTextureDlg.h"
#include "EditorDialogLayout.h"
#include <algorithm>
#include <cmath>

BEGIN_MESSAGE_MAP(CWallTextureDlg, CDialog)
  ON_WM_TIMER()
  ON_WM_DRAWITEM()
END_MESSAGE_MAP()

CWallTextureDlg::CWallTextureDlg(int selected, CWnd *parent)
  : CDialog(IDD_WALL_TEXTURE_GENERATOR, parent), slot(selected), layer(0)
{
  if (slot <= 0 || slot >= MAX_WALLSETS) slot = 1;
}

BOOL CWallTextureDlg::OnInitDialog()
{
  CDialog::OnInitDialog();
  Combo(IDC_WT_LAYER)->AddString("Wall");
  Combo(IDC_WT_LAYER)->AddString("Door");
  Combo(IDC_WT_LAYER)->AddString("Overlay");
  Combo(IDC_WT_LAYER)->SetCurSel(0);
  Combo(IDC_WT_FILTER)->AddString("Nearest neighbor");
  Combo(IDC_WT_FILTER)->AddString("Smooth");
  Combo(IDC_WT_FILTER)->SetCurSel(0);
  SetDlgItemInt(IDC_WT_SLOT, slot, FALSE);
  formats = WallTexture::ActiveFormats();
  for (const auto &f : formats) Combo(IDC_WT_FORMAT)->AddString(f.name);
  Combo(IDC_WT_FORMAT)->SetCurSel(formats.empty() ? -1 : 0);
  MatchSlotFormat();
  auto &layout = EditorDialogLayout::Start(*this);
  auto anchor = [&](int id, int x, int y, int w, int h) {
    EditorDialogLayout::Anchor(layout, GetDlgItem(id)->m_hWnd, x, y, w, h);
  };
  anchor(IDC_WT_SOURCE, 0, 0, 100, 0);
  anchor(IDC_WT_BROWSE, 100, 0, 0, 0);
  anchor(IDC_WT_FILENAME, 0, 0, 100, 0);
  anchor(IDC_WT_MAPPING_GROUP, 0, 0, 100, 0);
  anchor(IDC_WT_ORIGINAL, 0, 0, 25, 100);
  anchor(IDC_WT_SHEET_LABEL, 25, 0, 0, 0);
  anchor(IDC_WT_SHEET, 25, 0, 35, 100);
  anchor(IDC_WT_CORRIDOR_LABEL, 60, 0, 0, 0);
  anchor(IDC_WT_CORRIDOR, 60, 0, 40, 100);
  anchor(IDC_WT_STATUS, 0, 100, 100, 0);
  anchor(IDOK, 100, 100, 0, 0);
  anchor(IDCANCEL, 100, 100, 0, 0);
  for (int id = IDC_WT_REPEAT_X; id <= IDC_WT_OFFSET_Y; ++id)
    SetDlgItemText(id, id <= IDC_WT_SCALE ? "1" : "0");
  SetDlgItemText(IDC_WT_DARKEN, "0");
  CheckDlgButton(IDC_WT_ASPECT, BST_CHECKED);
  SuggestName();
  initialized = true;
  Refresh();
  return TRUE;
}

void CWallTextureDlg::SuggestName()
{
  CString name, source;
  GetDlgItemText(IDC_WT_FILENAME, name);
  if (!name.IsEmpty() && name != previousSuggestion) return;
  GetDlgItemText(IDC_WT_SOURCE, source);
  StripFilenamePath(source);
  const int ext = source.ReverseFind('.');
  if (ext > 0) source = source.Left(ext);
  if (source.IsEmpty()) source = "texture";
  const char *prefix[] = {"wa_", "dr_", "ov_"};
  const int selected = Combo(IDC_WT_LAYER)->GetCurSel();
  previousSuggestion = prefix[selected < 0 ? 0 : selected] + source + ".png";
  SetDlgItemText(IDC_WT_FILENAME, previousSuggestion);
}

void CWallTextureDlg::MatchSlotFormat()
{
  BOOL valid = FALSE;
  const UINT index = GetDlgItemInt(IDC_WT_SLOT, &valid, FALSE);
  if (!valid || index < 1 || index >= MAX_WALLSETS) return;
  for (size_t n = 0; n < formats.size(); ++n)
    if (formats[n].index == WallSets[index].SlotType)
    { Combo(IDC_WT_FORMAT)->SetCurSel((int)n); return; }
}

BOOL CWallTextureDlg::OnCommand(WPARAM wParam, LPARAM lParam)
{
  const int id = LOWORD(wParam), notification = HIWORD(wParam);
  if (initialized && id == IDC_WT_BROWSE && notification == BN_CLICKED)
  {
    CFileDialog picker(TRUE, "png", NULL, OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY,
                       "PNG textures (*.png)|*.png||", this);
    if (picker.DoModal() == IDOK) SetDlgItemText(IDC_WT_SOURCE, picker.GetPathName());
    return TRUE;
  }
  if (initialized && id >= IDC_WT_SOURCE && id <= IDC_WT_DARKEN
      && (notification == EN_CHANGE || notification == CBN_SELCHANGE || notification == BN_CLICKED))
  {
    if (id == IDC_WT_SLOT) MatchSlotFormat();
    if (id == IDC_WT_SOURCE || id == IDC_WT_LAYER) SuggestName();
    SetTimer(1, 140, NULL);
  }
  return CDialog::OnCommand(wParam, lParam);
}

void CWallTextureDlg::OnTimer(UINT_PTR timer)
{
  if (timer != 1) { CDialog::OnTimer(timer); return; }
  KillTimer(timer);
  Refresh();
}

bool CWallTextureDlg::Number(int id, double &value)
{
  CString text;
  GetDlgItemText(id, text);
  text.Trim();
  char *end;
  value = strtod(text, &end);
  return !text.IsEmpty() && *end == '\0' && std::isfinite(value);
}

bool CWallTextureDlg::Refresh()
{
  CString source, error;
  GetDlgItemText(IDC_WT_SOURCE, source);
  source.Trim();
  if (source.IsEmpty()) error = "Choose a PNG texture to preview the wall.";
  if (source != loadedPath || texture.pixels.empty())
  {
    texture = WallTexture::Image();
    loadedPath = source;
    if (!source.IsEmpty()) WallTexture::LoadPng(source, texture, error);
  }
  WallTexture::Settings s;
  const int format = Combo(IDC_WT_FORMAT)->GetCurSel();
  if (format < 0) error = "This design has no supported five-wall layout.";
  if (error.IsEmpty() && (!Number(IDC_WT_REPEAT_X, s.repeatX) || !Number(IDC_WT_REPEAT_Y, s.repeatY)
      || !Number(IDC_WT_SCALE, s.scale) || !Number(IDC_WT_OFFSET_X, s.offsetX)
      || !Number(IDC_WT_OFFSET_Y, s.offsetY) || !Number(IDC_WT_DARKEN, s.darkening)))
    error = "Enter numeric repeat, scale, offset and darkening values.";
  s.darkening /= 100;
  s.preserveAspect = IsDlgButtonChecked(IDC_WT_ASPECT) == BST_CHECKED;
  s.smooth = Combo(IDC_WT_FILTER)->GetCurSel() == 1;
  sheet = WallTexture::Image();
  corridor = WallTexture::Image();
  if (error.IsEmpty() && WallTexture::Generate(texture, formats[format], s, sheet, error))
    WallTexture::CorridorPreview(sheet, formats[format], corridor);
  SetDlgItemText(IDC_WT_STATUS, error);
  GetDlgItem(IDOK)->EnableWindow(!sheet.pixels.empty());
  for (int id = IDC_WT_ORIGINAL; id <= IDC_WT_CORRIDOR; ++id) GetDlgItem(id)->Invalidate(FALSE);
  return !sheet.pixels.empty();
}

void CWallTextureDlg::OnOK()
{
  KillTimer(1);
  if (!Refresh()) return;
  BOOL valid = FALSE;
  slot = GetDlgItemInt(IDC_WT_SLOT, &valid, FALSE);
  if (!valid || slot <= 0 || slot >= MAX_WALLSETS)
  {
    CString message;
    message.Format("Choose a wall slot from 1 to %d.", MAX_WALLSETS-1);
    SetDlgItemText(IDC_WT_STATUS, message);
    GetDlgItem(IDC_WT_SLOT)->SetFocus();
    return;
  }
  layer = Combo(IDC_WT_LAYER)->GetCurSel();
  const auto &target = WallSets[slot];
  const auto &f = formats[Combo(IDC_WT_FORMAT)->GetCurSel()];
  if (((layer != 0 && !target.wallFile.IsEmpty()) || (layer != 1 && !target.doorFile.IsEmpty())
      || (layer != 2 && !target.overlayFile.IsEmpty())) && f.index != target.SlotType)
  { SetDlgItemText(IDC_WT_STATUS, "Choose the format of the other artwork in this slot, or choose an empty slot."); return; }
  CString leaf, error;
  GetDlgItemText(IDC_WT_FILENAME, leaf);
  if (!GeneratedWallArt::Create(*this, sheet, leaf, slot, layer, importPath, error))
  {
    if (GetSafeHwnd() && !error.IsEmpty()) SetDlgItemText(IDC_WT_STATUS, error);
    if (GetSafeHwnd()) GetDlgItem(IDC_WT_FILENAME)->SetFocus();
    return;
  }
  CDialog::OnOK();
}

void CWallTextureDlg::OnDrawItem(int id, LPDRAWITEMSTRUCT item)
{
  if (id < IDC_WT_ORIGINAL || id > IDC_WT_CORRIDOR) { CDialog::OnDrawItem(id, item); return; }
  CDC *dc = CDC::FromHandle(item->hDC);
  const CRect box(item->rcItem);
  dc->FillSolidRect(box, RGB(44,44,44));
  const WallTexture::Image &image = id == IDC_WT_ORIGINAL ? texture : id == IDC_WT_SHEET ? sheet : corridor;
  if (image.pixels.empty()) return;
  const double factor = (std::min)(double(box.Width())/image.width, double(box.Height())/image.height);
  const int w = (std::max)(1, int(image.width*factor)), h = (std::max)(1, int(image.height*factor));
  // Composite on a checker at display resolution. The source preview stays bounded even for large PNGs.
  std::vector<WallTexture::Pixel> pixels(w*h);
  for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
  {
    const size_t iy = size_t(static_cast<ULONGLONG>(y)*image.height/h);
    const size_t ix = size_t(static_cast<ULONGLONG>(x)*image.width/w);
    const auto &p = image.pixels[iy*image.width + ix];
    const int bg = ((x/6 + y/6) & 1) ? 156 : 192;
    auto &d = pixels[y*w+x];
    d.b = BYTE((p.b*p.a + bg*(255-p.a) + 127)/255);
    d.g = BYTE((p.g*p.a + bg*(255-p.a) + 127)/255);
    d.r = BYTE((p.r*p.a + bg*(255-p.a) + 127)/255);
    d.a = 255;
  }
  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = w;
  info.bmiHeader.biHeight = -h;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  ::SetDIBitsToDevice(item->hDC, box.left+(box.Width()-w)/2, box.top+(box.Height()-h)/2,
                      w, h, 0, 0, 0, h, pixels.data(), &info, DIB_RGB_COLORS);
}
