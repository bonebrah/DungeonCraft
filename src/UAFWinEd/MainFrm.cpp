/******************************************************************************
* Filename: MainFrm.cpp
* Modified 2026-11-25: choose Open and Save As folders with the Windows common item dialog.
* Modified 2026-11-25: group native authoring commands in a DPI-sized, labeled toolbar.
* Modified 2026-11-25: preserve the draft while validating and exporting a whole game.
* Copyright (c) 2000, UAF Development Team (email CocoaSpud@hotmail.com)
* Modified 2026-11-25: publish Save As through the same recoverable design writer as Save.
* Modified 2026-11-25: guard transitions until the editor has a save decision.
* Modified 2026-11-24: allow Save As in ordinary writable folders.
*
* This program is free software; you can redistribute it and/or
* modify it under the terms of the GNU General Public License
* as published by the Free Software Foundation; either version 2
* of the License, or (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
******************************************************************************/

#include "..\Shared\stdafx.h"
//#include "..\Shared\Version.h"
#include "resource.h"
#pragma warning (disable:4091)
#include "imagehlp.h"

#include "UAFWinEd.h"
#include "DesignRecovery.h"
#include "PlayerInstance.h"
#include "GameToolsDlg.h"

#include "Help.h"

#include <shlwapi.h>

#include "UAFWinEdDoc.h"
#include "UAFWinEdView.h"
#include "GameEvent.h"

#include "CharacterEditor.h"
#include "ChurchDlg.h"
#include "ShopDlg.h"
#include "SpellDlg.h"
#include "ItemEditor.h"
#include "EventViewer.h"
#include "EditWallSlots.h"
#include "EditBGSlots.h"
#include "ItemKeyQuestDlg.h"
#include "GlobalDataDlg.h"
#include "DesignList.h"
#include "SelectLevel.h"
#include "ZoneDlg.h"
#include "SmallPicPoolDlg.h"
#include "IconPicPoolDlg.h"
#include "MonsterEditor.h"
#include "SpellEditor.h"
#include "DbUtils.h"
#include "EntryPointDlg.h"
#include "StepEventDlg.h"
#include "Graphics.h"
#include "MainFrm.h"
#include "FileParse.h"
#include "ItemDB.h"
#include "VersionDlg.h"
#include "ImportFRUAData.h"
#include "ConfigFile.h"
#include "AskSureDlg.h"
#include "SoundMgr.h"
#include "ScrollPicDlg.h"
#include "Party.h"
#include "EditorOptions.h"
#include "DesignStatsDlg.h"
#include "JournalDataDlg.h"
#include "GameResChange.h"
#include "TestPartySelectDlg.h"
#include "SearchParamDlg.h"
#include "EditorFolderPicker.h"
#include <shellapi.h>
#include "CrossReference.h"

#include "ChooseSpeclAbDlg.h"
//#include "..\UAFWinEd\Resource.h"
#include "..\UAFWinEd\ImportWarning.h"

extern HBRUSH m_ColorBrushes[MAX_COLOR_SLOTS];
extern void TestAllSpecialAbilities(A_SPECABILITY_DEF_L *pAbilities);

extern const double VersionSpellNames;
extern const double VersionSpellIDs;



void CrossReferenceResources(CR_LIST *pCRList);
void CrossReferenceSavedCharacters(CR_LIST *pCRList);
void CheckSkills(void);


#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

BOOL ScreenModeChanged = FALSE;
BOOL IsTopMost=FALSE;
//BOOL IsDCConfigPresent = FALSE;
BOOL IsUAFConfigPresent = FALSE;

CList <CString, CString&> PartyList;

DWORD timerId;
const DWORD SCREEN_CAP_TIMER = 121933;

void PumpWinMsgs()
{

  MSG msg;
  while (::PeekMessage(&msg,NULL,0,0,PM_NOREMOVE))
  {
    if (GetMessage(&msg, NULL, 0, 0) > 0)
    {
       ::TranslateMessage(&msg);
       ::DispatchMessage(&msg);
    }
  }
}

/////////////////////////////////////////////////////////////////////////////
// CMainFrame

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWnd)

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
	//{{AFX_MSG_MAP(CMainFrame)
	ON_COMMAND(ID_ITEMS_EVENT, OnItemsEvent)
	ON_UPDATE_COMMAND_UI(ID_ITEMS_EVENT, OnUpdateItemsEvent)
	ON_COMMAND(ID_ITEMS_STARTLOC, OnItemsStartloc)
	ON_UPDATE_COMMAND_UI(ID_ITEMS_STARTLOC, OnUpdateItemsStartloc)
	ON_COMMAND(ID_ITEMS_WALL, OnItemsWall)
	ON_UPDATE_COMMAND_UI(ID_ITEMS_WALL, OnUpdateItemsWall)
	ON_COMMAND(ID_ITEM_ZONE, OnItemZone)
	ON_UPDATE_COMMAND_UI(ID_ITEM_ZONE, OnUpdateItemZone)
	ON_COMMAND(ID_ITEMS_BACKDROP, OnItemsBackdrop)
	ON_UPDATE_COMMAND_UI(ID_ITEMS_BACKDROP, OnUpdateItemsBackdrop)
	ON_COMMAND(ID_VIEW_BACKDROPS, OnViewBackdrops)
	ON_COMMAND(ID_VIEW_WALLSETS, OnViewWallsets)
	ON_COMMAND(ID_VIEW_ZONES, OnViewZones)
	ON_COMMAND(ID_FILE_OPEN_MAP, OnFileOpenMap)
	ON_COMMAND(ID_PASSTHRUWALLS, OnPassthruwalls)
	ON_UPDATE_COMMAND_UI(ID_PASSTHRUWALLS, OnUpdatePassthruwalls)
	ON_COMMAND(ID_VIEW_CHARS, OnViewChars)
	ON_COMMAND(ID_ITEMS_ACCESS, OnItemsAccess)
	ON_UPDATE_COMMAND_UI(ID_ITEMS_ACCESS, OnUpdateItemsAccess)
	ON_COMMAND(ID_VIEW_ENTRYPOINTS, OnViewEntrypoints)
	ON_COMMAND(ID_VIEW_GLOBALDATA, OnViewGlobaldata)
	ON_COMMAND(ID_VIEW_KEYS, OnViewKeys)
	ON_COMMAND(ID_VIEW_LEVELDATA, OnViewLeveldata)
	ON_COMMAND(ID_VIEWAREAMAP, OnViewareamap)
	ON_UPDATE_COMMAND_UI(ID_VIEWAREAMAP, OnUpdateViewareamap)
	ON_COMMAND(ID_FILE_SAVE_AS_MAP, OnFileSaveAsMap)
	ON_COMMAND(ID_FILE_SAVE_MAP, OnFileSaveMap)
  ON_UPDATE_COMMAND_UI(ID_FILE_SAVE_MAP, OnUpdateFileSaveMap)
	ON_COMMAND(ID_VIEW_SPIC_POOL, OnViewSpicPool)
	ON_COMMAND(ID_VIEW_ICON_POOL, OnViewIconPool)
	ON_COMMAND(ID_EDIT_ITEMS, OnEditItems)
	ON_COMMAND(ID_EDIT_MONSTERS, OnEditMonsters)
	ON_COMMAND(ID_EDIT_SPELLS, OnEditSpells)
  ON_COMMAND(ID_EDIT_SPECIAL_ABILITIES, OnEditSpecialAbilities)
  ON_COMMAND(ID_TEST_SPECIAL_ABILITIES, OnTestSpecialAbilities)
	ON_COMMAND(ID_IMPORTEXPORT, OnImportexport)
  ON_COMMAND(IDM_CheckSkills, OnCheckSkills)
	ON_COMMAND(ID_ITEMS_ENTRYPOINT, OnItemsEntrypoint)
	ON_UPDATE_COMMAND_UI(ID_ITEMS_ENTRYPOINT, OnUpdateItemsEntrypoint)
	ON_UPDATE_COMMAND_UI(ID_VIEW_ENTRYPOINTS, OnUpdateViewEntrypoints)
	ON_COMMAND(ID_CLEAR_LEVELDATA, OnClearLeveldata)
	ON_UPDATE_COMMAND_UI(ID_CLEAR_LEVELDATA, OnUpdateClearLeveldata)
	ON_COMMAND(ID_VIEW_STEPEVENTS, OnViewStepevents)
	ON_UPDATE_COMMAND_UI(ID_VIEW_STEPEVENTS, OnUpdateViewStepevents)
	ON_COMMAND(ID_CLEAR_DESIGNDATA, OnClearDesigndata)
	ON_COMMAND(ID_FILE_NEW_MAP, OnFileNewMap)
	ON_COMMAND(ID_DOUBLEFILLWALLSLOT, OnDoublefillwallslot)
	ON_UPDATE_COMMAND_UI(ID_DOUBLEFILLWALLSLOT, OnUpdateDoublefillwallslot)
	ON_COMMAND(ID_VIEW_EVENTS, OnViewEvents)
	ON_UPDATE_COMMAND_UI(ID_VIEW_EVENTS, OnUpdateViewEvents)
	ON_WM_CREATE()
	ON_COMMAND(ID_UNDOLAST, OnUndolast)
	ON_UPDATE_COMMAND_UI(ID_UNDOLAST, OnUpdateUndolast)
	ON_COMMAND(ID_VALIDATE_DESIGN, OnValidateDesign)
  ON_COMMAND(ID_GAME_VALIDATE, OnValidateGame)
  ON_COMMAND(ID_GAME_EXPORT, OnExportGame)
	ON_COMMAND(ID_GAME_VERSION, OnGameVersion)
//	ON_COMMAND(ID_IMPORTFRUA, OnImportfrua)
	ON_UPDATE_COMMAND_UI(IDC_BLOCK_Type, OnUpdateBLOCKType)
	ON_COMMAND(IDC_BLOCK_Type, OnBLOCKType)
	ON_UPDATE_COMMAND_UI(IDC_KwikKlik, OnUpdateKwikKlik)
	ON_COMMAND(IDC_KwikKlik, OnKwikKlik)
	ON_UPDATE_COMMAND_UI(ID_VALIDATE_DESIGN, OnUpdateValidateDesign)
	ON_COMMAND(IDC_TILEMAPDATA, OnTilemapdata)
	ON_UPDATE_COMMAND_UI(IDC_TILEMAPDATA, OnUpdateTilemapdata)
	//ON_COMMAND(ID_EDIT_CONFIG, OnEditConfig)
	//ON_COMMAND(ID_RELOAD_CONFIG, OnReloadConfig)
	ON_COMMAND(ID_HOMEPAGE, OnHomepage)
	ON_COMMAND(ID_GLOBAL_TESTSAVEDDESIGN, OnGlobalTestsaveddesign)
	ON_COMMAND(ID_GLOBAL_TESTSAVEDDESIGNFROMSTART, OnGlobalTestsaveddesignfromstart)
	ON_UPDATE_COMMAND_UI(ID_VIEW_WALLSETS, OnUpdateViewWallsets)
	ON_UPDATE_COMMAND_UI(ID_VIEW_BACKDROPS, OnUpdateViewBackdrops)
	ON_COMMAND(ID_DOWNLOADS, OnDownloads)
	ON_COMMAND(ID_LOG_EVENT_TEXT, OnLogEventText)
	ON_UPDATE_COMMAND_UI(ID_LOG_EVENT_TEXT, OnUpdateLogEventText)
	ON_COMMAND(ID_QUADFILLBGSLOT, OnQuadfillbgslot)
	ON_UPDATE_COMMAND_UI(ID_QUADFILLBGSLOT, OnUpdateQuadfillbgslot)
	ON_COMMAND(ID_FILLALLMAPDISTANTBGOFF, OnFillallmapdistantbgoff)
	ON_COMMAND(ID_FILLALLMAPDISTANTBGON, OnFillallmapdistantbgon)
	ON_COMMAND(ID_FILLALLMAPZONE, OnFillallmapzone)
	ON_UPDATE_COMMAND_UI(ID_FILLALLMAPDISTANTBGON, OnUpdateFillallmapdistantbgon)
	ON_UPDATE_COMMAND_UI(ID_FILLALLMAPDISTANTBGOFF, OnUpdateFillallmapdistantbgoff)
	ON_UPDATE_COMMAND_UI(ID_FILLALLMAPZONE, OnUpdateFillallmapzone)
	ON_COMMAND(ID_TOGGLE_TOPMOST, OnToggleTopmost)
	ON_UPDATE_COMMAND_UI(ID_TOGGLE_TOPMOST, OnUpdateToggleTopmost)
	ON_COMMAND(ID_LAUNCHUACONFIG, OnLaunchuaconfig)
	ON_COMMAND(ID_FILLALLBACKDROP_ALLDIR, OnFillallbackdropAlldir)
	ON_UPDATE_COMMAND_UI(ID_FILLALLBACKDROP_ALLDIR, OnUpdateFillallbackdropAlldir)
	ON_COMMAND(ID_FILLALLBACKDROP_EASTDIR, OnFillallbackdropEastdir)
	ON_COMMAND(ID_FILLALLBACKDROP_NORTHDIR, OnFillallbackdropNorthdir)
	ON_COMMAND(ID_FILLALLBACKDROP_SOUTHDIR, OnFillallbackdropSouthdir)
	ON_COMMAND(ID_FILLALLBACKDROP_WESTDIR, OnFillallbackdropWestdir)
	ON_UPDATE_COMMAND_UI(ID_FILLALLBACKDROP_WESTDIR, OnUpdateFillallbackdropWestdir)
	ON_UPDATE_COMMAND_UI(ID_FILLALLBACKDROP_SOUTHDIR, OnUpdateFillallbackdropSouthdir)
	ON_UPDATE_COMMAND_UI(ID_FILLALLBACKDROP_NORTHDIR, OnUpdateFillallbackdropNorthdir)
	ON_UPDATE_COMMAND_UI(ID_FILLALLBACKDROP_EASTDIR, OnUpdateFillallbackdropEastdir)
	ON_COMMAND(ID_FILLUNUSEDBACKDROP_ALLDIR, OnFillunusedbackdropAlldir)
	ON_UPDATE_COMMAND_UI(ID_FILLUNUSEDBACKDROP_ALLDIR, OnUpdateFillunusedbackdropAlldir)
	ON_COMMAND(ID_FILLUNUSEDBACKDROP_EASTDIR, OnFillunusedbackdropEastdir)
	ON_UPDATE_COMMAND_UI(ID_FILLUNUSEDBACKDROP_EASTDIR, OnUpdateFillunusedbackdropEastdir)
	ON_COMMAND(ID_FILLUNUSEDBACKDROP_NORTHDIR, OnFillunusedbackdropNorthdir)
	ON_UPDATE_COMMAND_UI(ID_FILLUNUSEDBACKDROP_NORTHDIR, OnUpdateFillunusedbackdropNorthdir)
	ON_COMMAND(ID_FILLUNUSEDBACKDROP_SOUTHDIR, OnFillunusedbackdropSouthdir)
	ON_UPDATE_COMMAND_UI(ID_FILLUNUSEDBACKDROP_SOUTHDIR, OnUpdateFillunusedbackdropSouthdir)
	ON_COMMAND(ID_FILLUNUSEDBACKDROP_WESTDIR, OnFillunusedbackdropWestdir)
	ON_UPDATE_COMMAND_UI(ID_FILLUNUSEDBACKDROP_WESTDIR, OnUpdateFillunusedbackdropWestdir)
	ON_COMMAND(ID_APP_HELPCONTENTS, OnAppHelpcontents)
	ON_COMMAND(ID_GLOBAL_VIEWARTASTRANSPARENT, OnGlobalViewartastransparent)
	ON_COMMAND(ID_EDITOROPTIONS, OnEditoroptions)
	ON_UPDATE_COMMAND_UI(ID_LAUNCHUACONFIG, OnUpdateLaunchuaconfig)
	ON_COMMAND(ID_LAUNCHDCCONFIG, OnLaunchdcconfig)
	ON_UPDATE_COMMAND_UI(ID_LAUNCHDCCONFIG, OnUpdateLaunchdcconfig)
	ON_COMMAND(ID_GAME_STATS, OnGameStats)
	ON_COMMAND(ID_VIEWJOURNAL, OnViewjournal)
	ON_UPDATE_COMMAND_UI(ID_GLOBAL_TESTSAVEDDESIGN, OnUpdateGlobalTestsaveddesign)
	ON_UPDATE_COMMAND_UI(ID_GLOBAL_TESTSAVEDDESIGNFROMSTART, OnUpdateGlobalTestsaveddesignfromstart)
	ON_COMMAND(ID_APP_SCREENCAPTURE, OnAppScreencapture)
	ON_WM_TIMER()
	ON_COMMAND(ID_GLOBAL_SETTESTPARTY, OnGlobalSettestparty)
	ON_COMMAND(ID_GLOBAL_TESTSAVEDDESIGN_VIEWERRORLOG, OnGlobalTestsaveddesignViewerrorlog)
	ON_COMMAND(ID_GAME_ERRORLOG, OnGameErrorlog)
	//}}AFX_MSG_MAP
  // Global help commands
  ON_COMMAND(ID_HELP_FINDER, CFrameWnd::OnHelpFinder)
  ON_COMMAND(ID_HELP, CFrameWnd::OnHelp)
  ON_COMMAND(ID_CONTEXT_HELP, CFrameWnd::OnContextHelp)




  ON_MESSAGE(ID_DOSCREENCAP,  OnDoScreenCap)
  ON_MESSAGE(MSG_CLOSESEARCHDLG, OnMsgCloseSearchDlg)      

END_MESSAGE_MAP()


static UINT indicators[] =
{
	ID_SEPARATOR,           // status line indicator
	ID_INDICATOR_CAPS,
	ID_INDICATOR_NUM,
	ID_INDICATOR_SCRL,
};

/////////////////////////////////////////////////////////////////////////////
// CMainFrame construction/destruction


CMainFrame::CMainFrame() : CFrameWnd()
{
	// TODO: add member initialization code here
	
}

CMainFrame::~CMainFrame()
{
}

bool CMainFrame::ConfigureAuthoringToolbar()
{
  // Segoe MDL2 Assets is supplied by Windows. Render its documented glyphs at
  // the system DPI. The original resource is available on machines without it.
  struct Tool { UINT id; WCHAR glyph; LPCSTR label; };
  static const Tool tools[] = {
    {ID_FILE_OPEN_MAP, 0xe838, "Open"}, {ID_FILE_SAVE_MAP, 0xe74e, "Save"},
    {ID_UNDOLAST, 0xe7a7, "Undo"}, {},
    {ID_ITEMS_WALL, 0xf0e2, "Walls"}, {ID_ITEMS_BACKDROP, 0xeb9f, "Backdrops"},
    {ID_ITEMS_EVENT, 0xe90a, "Events"}, {ID_ITEM_ZONE, 0xe81e, "Zones"},
    {ID_ITEMS_ENTRYPOINT, 0xe707, "Entry"}, {ID_ITEMS_STARTLOC, 0xe7c1, "Start"}, {},
    {ID_GAME_VALIDATE, 0xe9d5, "Validate"}, {ID_GAME_EXPORT, 0xe72d, "Export"},
    {ID_GLOBAL_TESTSAVEDDESIGNFROMSTART, 0xe768, "Play"}
  };

  auto textOnly = [&]() {
    std::vector<UINT> ids;
    for (const auto& tool : tools) ids.push_back(tool.id);
    if (!m_wndToolBar.SetButtons(ids.data(), static_cast<int>(ids.size()))) return false;
    for (size_t n=0;n<ids.size();++n) {
      if (!ids[n]) continue;
      TBBUTTONINFOA info = {};
      info.cbSize = sizeof(info); info.dwMask = TBIF_IMAGE; info.iImage = I_IMAGENONE;
      ::SendMessageA(m_wndToolBar.m_hWnd, TB_SETBUTTONINFOA, ids[n], reinterpret_cast<LPARAM>(&info));
      m_wndToolBar.SetButtonText(static_cast<int>(n), tools[n].label);
    }
    ::SendMessage(m_wndToolBar.m_hWnd, TB_AUTOSIZE, 0, 0);
    return true;
  };

  CClientDC screen(this);
  const int dpi = screen.GetDeviceCaps(LOGPIXELSY);
  const int size = MulDiv(20, dpi, 96);
  CDC dc;
  CFont symbols;
  LOGFONTA fontInfo = {};
  fontInfo.lfHeight = -size;
  fontInfo.lfWeight = FW_NORMAL;
  fontInfo.lfCharSet = DEFAULT_CHARSET;
  fontInfo.lfQuality = ANTIALIASED_QUALITY;
  lstrcpynA(fontInfo.lfFaceName, "Segoe MDL2 Assets", LF_FACESIZE);
  if (!dc.CreateCompatibleDC(&screen) || !symbols.CreateFontIndirect(&fontInfo))

    return textOnly();



  CFont *oldFont = dc.SelectObject(&symbols);
  char face[LF_FACESIZE] = {};
  dc.GetTextFace(LF_FACESIZE, face);
  if (lstrcmpi(face, "Segoe MDL2 Assets") || !m_toolbarImages.Create(size, size, ILC_COLOR32, 12, 1))
  {
    dc.SelectObject(oldFont);

    return textOnly();



  }
  BITMAPINFO info = {};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = size;
  info.bmiHeader.biHeight = -size;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  DWORD *pixels = NULL;
  CBitmap icon;
  if (!icon.Attach(CreateDIBSection(dc.GetSafeHdc(), &info, DIB_RGB_COLORS, (void**)&pixels, NULL, 0)))
  {
    dc.SelectObject(oldFont);
    return false;
  }
  dc.SetTextColor(RGB(255,255,255));
  dc.SetBkMode(TRANSPARENT);
  const COLORREF ink = GetSysColor(COLOR_BTNTEXT);
  UINT commands[_countof(tools)];
  for (int i = 0; i < _countof(tools); ++i)
  {
    commands[i] = tools[i].id;
    if (!commands[i]) continue;
    CBitmap *oldBitmap = dc.SelectObject(&icon);
    dc.PatBlt(0, 0, size, size, BLACKNESS);
    CRect bounds(0, 0, size, size);
    ::DrawTextW(dc.GetSafeHdc(), &tools[i].glyph, 1, bounds, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    ::GdiFlush();
    // A grayscale glyph mask becomes a premultiplied ARGB image for comctl32.
    for (int n = 0; n < size * size; ++n)
    {
      DWORD a = pixels[n] & 255;
      pixels[n] = (a << 24) | ((GetRValue(ink) * a / 255) << 16)
                            | ((GetGValue(ink) * a / 255) << 8) | (GetBValue(ink) * a / 255);
    }
    dc.SelectObject(oldBitmap);
    if (::ImageList_Add(m_toolbarImages, icon, NULL) < 0)
    {
      dc.SelectObject(oldFont);
      return false;
    }
  }
  dc.SelectObject(oldFont);
  if (!m_wndToolBar.SetButtons(commands, _countof(commands))) return false;
  m_toolbarFont.CreatePointFont(90, "Segoe UI");
  m_wndToolBar.SetFont(&m_toolbarFont);
  m_wndToolBar.GetToolBarCtrl().SetImageList(&m_toolbarImages);
  for (int i = 0; i < _countof(tools); ++i)
    if (commands[i]) m_wndToolBar.SetButtonText(i, tools[i].label);
  m_wndToolBar.GetToolBarCtrl().SetMaxTextRows(1);
  m_wndToolBar.SetSizes(CSize(MulDiv(64, dpi, 96), MulDiv(45, dpi, 96)), CSize(size,size));
  return true;
}

int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CFrameWnd::OnCreate(lpCreateStruct) == -1)
		return -1;
	
  // *** this code requires VC6 or higher to compile
  //
	//if (!m_wndToolBar.CreateEx(this, 
  //                           TBSTYLE_FLAT, 
  //                           WS_CHILD | WS_VISIBLE | CBRS_TOP | CBRS_GRIPPER | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC))      
	//{
	//	TRACE("Failed to create toolbar\n");
	//	return -1;      // fail to create
	//}

	if (!m_wndToolBar.CreateEx(this, TBSTYLE_FLAT,
                           WS_CHILD | WS_VISIBLE



                           ))
	{
		TRACE("Failed to create toolbar\n");
		return -1;      // fail to create
	}


  if (!ConfigureAuthoringToolbar())



	{
		TRACE("Failed to load toolbar\n");
		return -1;      // fail to load
	}

  if (!m_wndStatusBar.Create(this) ||
		!m_wndStatusBar.SetIndicators(indicators,
		  sizeof(indicators)/sizeof(UINT)))
	{
		TRACE("Failed to create status bar\n");
		return -1;      // fail to create
	}

  if (m_toolbarFont.GetSafeHandle()) m_wndStatusBar.SetFont(&m_toolbarFont);






  CString appName;  
  appName = ede.EditorExecutableDir();
  appName += "UAFConfig\\UAFConfig.exe";
  IsUAFConfigPresent = FileExists(appName);
  
  //appName = m_installDir;
  //appName += "\\UAFConfig\\DCConfig.exe";
  //IsDCConfigPresent = FileExists(appName);

	return 0;
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs)
{ 
  //cs.dwExStyle |= WS_EX_TOPMOST;
  cs.style |= (WS_CLIPCHILDREN|WS_CLIPSIBLINGS);
	return (CFrameWnd::PreCreateWindow(cs));
}

/////////////////////////////////////////////////////////////////////////////
// CMainFrame diagnostics

#ifdef _DEBUG
void CMainFrame::AssertValid() const
{
	CFrameWnd::AssertValid();
}

void CMainFrame::Dump(CDumpContext& dc) const
{
	CFrameWnd::Dump(dc);
}

#endif //_DEBUG


bool AskAreYouSure(void)
{
  static bool dontask=false;
  if (dontask) return true;
  AskSureDlg dlg;
  int result=dlg.DoModal();
  if (dlg.m_dontAsk) dontask=true;
  return (result==IDOK);
}


/////////////////////////////////////////////////////////////////////////////
// CMainFrame message handlers

//*****************************************************************************
// NAME:    CMainFrame::OnItemsEvent
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemsEvent() 
{
  flushOldImages();
	m_mode = EVENT_MODE;
   if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemsEvent
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemsEvent(CCmdUI* pCmdUI) 
{
  if (m_mode == EVENT_MODE)
     pCmdUI->SetCheck(TRUE);
  else
     pCmdUI->SetCheck(FALSE);	
}

//*****************************************************************************
// NAME:    CMainFrame::OnItemsStartloc
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemsStartloc() 
{
  flushOldImages();
	m_mode = START_LOC_MODE;	
   if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemsStartloc
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemsStartloc(CCmdUI* pCmdUI) 
{
  /*
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }
  else*/
    pCmdUI->Enable(TRUE);


  if (m_mode == START_LOC_MODE)
      pCmdUI->SetCheck(TRUE);
  else
      pCmdUI->SetCheck(FALSE);
}

//*****************************************************************************
// NAME:    CMainFrame::OnItemsWall
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemsWall() 
{
   flushOldImages();
   m_mode = WALL_MODE;
   if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemsWall
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemsWall(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }
  else
    pCmdUI->Enable(TRUE);

  if (m_mode == WALL_MODE)
      pCmdUI->SetCheck(TRUE);
  else
      pCmdUI->SetCheck(FALSE);
}

//*****************************************************************************
// NAME:    CMainFrame::OnItemZone
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemZone() 
{
   flushOldImages();
   m_mode = ZONE_MODE;	
   if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemZone
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemZone(CCmdUI* pCmdUI) 
{
  if (m_mode == ZONE_MODE)
      pCmdUI->SetCheck(TRUE);
  else
      pCmdUI->SetCheck(FALSE);	
}

//*****************************************************************************
// NAME:    CMainFrame::OnItemsBackdrop
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemsBackdrop() 
{
  flushOldImages();
  if (m_mapType == OVERLAND_TYPE)
    m_mode = BLOCKAGE_MODE;
  else
    m_mode = BG_MODE;	

  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemsBackdrop
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemsBackdrop(CCmdUI* pCmdUI) 
{
  if (m_mode == BLOCKAGE_MODE)
  {
    pCmdUI->SetCheck(TRUE);
    pCmdUI->SetText("Place &Blockage");
  }
  else if (m_mode == BG_MODE)
  {
    pCmdUI->SetCheck(TRUE);
    pCmdUI->SetText("Place &Backdrop");
  }
  else
    pCmdUI->SetCheck(FALSE);
}

//*****************************************************************************
// NAME:    CMainFrame::OnItemsEntrypoint
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemsEntrypoint() 
{	
  flushOldImages();
  m_mode = ENTRY_POINT_MODE;	

  CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
  if (pView != NULL)
    pView->m_oldEP = -1;


  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemsEntrypoint
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemsEntrypoint(CCmdUI* pCmdUI) 
{
    if (m_mode == ENTRY_POINT_MODE)
        pCmdUI->SetCheck(TRUE);
    else
        pCmdUI->SetCheck(FALSE);
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewBackdrops
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewBackdrops() 
{
  CEditBGSlots dlg;
  if (dlg.DoModal() == IDOK)
  {
    CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
    if (pView != NULL) pView->m_oldBG = -1;
    currBkGnd = dlg.m_Slot;

    GraphicsMgr.ReleaseSurface(BackgroundSets[currBkGnd].backgroundSurfaceAlt);
    BackgroundSets[currBkGnd].backgroundFileAltHash=0;
    //SurfaceType type = (BackgroundSets[currBkGnd].useTransparency?TransBufferDib:BackGndDib);
    //BackgroundSets[currBkGnd].backgroundSurfaceAlt = GraphicsMgr.AddSurface(BackgroundSets[currBkGnd].backgroundFileAlt, type);
    BackgroundSets[currBkGnd].GetBackgroundAltSurface();

    if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
  }
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewWallsets
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewWallsets() 
{
  CEditWallSlots dlg;
  if (dlg.DoModal() == IDOK)
  {
    currWallSlot = dlg.m_Slot;
    currBlockage = dlg.m_Obstruction;
    CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
    if (pView != NULL) pView->m_oldWall = -1;    
    if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
  }
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewZones
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewZones() 
{
   CZoneDlg dlg(levelData.zoneData, currZone);

   DWORD result = dlg.DoModal();

   if (result == IDOK)
   {
      CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
      if (pView != NULL)
        pView->m_oldZone = -1;

      SET_MODIFIED;
      levelData.zoneData = dlg.m_zones;
      currZone = dlg.m_ZoneNum-1;

      if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
         ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
   }
   flushOldImages();
}





//*****************************************************************************
// NAME:    CMainFrame::OnFileSaveAsMap
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnFileSaveAsMap()
{
  SaveAs(rte.DesignDir());
}

static bool ConfirmDesignLocation(const CString& pathname)
{
  CString upper = pathname;
  upper.MakeUpper();
  if (upper.Find("PROGRAM FILES") >= 0)
  {
    CImportWarning dlg;
    dlg.m_warning = "Windows may redirect files saved under Program Files. "
                    "To use this folder, enter the number shown below.";
    int answer;
    if (dlg.DoModal() != IDOK || sscanf(dlg.m_numeric, "%d", &answer) != 1 || answer != dlg.m_i)
      return false;
  }
  return true;
}

CMainFrame::DraftOutcome CMainFrame::SaveAs(const CString& suggestedDesignDir)
{
  if (globalData.designName == "Untitled" &&
      MessageBox("Save this design with the name 'Untitled'?", "Warning", MB_YESNO | MB_ICONWARNING) != IDYES)
    return Cancelled;

  CString initial = suggestedDesignDir.IsEmpty() ? rte.RootDir() : suggestedDesignDir;
  CString pathname;
  HRESULT choice = ChooseEditorFolder(GetSafeHwnd(), L"Select a Folder to Contain the Design", initial, pathname);
  if (choice != S_OK) return choice == S_FALSE ? Cancelled : SaveFailed;
  if (!ConfirmDesignLocation(pathname)) return Cancelled;
  pathname.TrimRight('\\');
  RUNTIME_ENVIRONMENT target;
  target.DefaultFoldersFromDesign(pathname + "\\", true);
  if (((CUAFWinEdApp*)AfxGetApp())->ProtectedNewDestination(target.DesignDir()))
  {
    MsgBoxError("Choose a different folder. This folder contains the active design or the editor template.", "Save Design Error");
    return SaveFailed;
  }
  if (!FolderIsEmpty(target.DesignDir()))
  {
    CString question;
    question.Format("That folder is not empty. Do you want to overwrite the design files in:\n%s", (LPCSTR)target.DesignDir());
    if (MessageBox(question, "Warning", MB_YESNO | MB_ICONQUESTION) != IDYES)
      return Cancelled;
  }

  CWaitCursor cursor;
  CString copyFrom;
  if (target.DesignDir().CompareNoCase(rte.DesignDir()) != 0)
    copyFrom = rte.DesignDir().IsEmpty() ? ede.TemplateDir() : rte.DesignDir();
  const RUNTIME_ENVIRONMENT original = rte;
  const CString originalName = globalData.designName;
  rte = target;
  if (originalName.IsEmpty()) globalData.designName = "Default Design";
  DraftOutcome outcome = WriteCurrentDesign(copyFrom);
  if (outcome != Saved)
  {
    rte = original;
    globalData.designName = originalName;
  }
  else
  {
    CloseErrorLog();
    UseErrorLog = TRUE;
    WriteDebugString("Finished 'Save As' operation\n");
  }
  ((CUAFWinEdApp*)AfxGetApp())->SetTitle();
  return outcome;
}

CMainFrame::DraftOutcome CMainFrame::WriteCurrentDesign(const CString& copyFrom)
{
  CWaitCursor cursor;
  CString error;
  BOOL cancelled = FALSE;
  if (!saveDesign(&error, &cancelled, copyFrom))
  {
    if (cancelled) return Cancelled;
    MsgBoxError(error, "Save Design Error");
    return SaveFailed;
  }
  CLEAR_MODIFIED;
  CUAFWinEdApp *app = (CUAFWinEdApp*)AfxGetApp();
  if (app->m_pDoc != NULL) app->m_pDoc->UpdateAllViews(NULL);
  app->SetTitle();
  WriteDebugString("Finished saving design files\n");
  return Saved;
}

CMainFrame::DraftOutcome CMainFrame::SaveCurrentDesign()
{
  if (globalData.designName.IsEmpty()) return SaveAs(rte.DesignDir());
  if (globalData.version < VersionSpellNames)
  {
    CImportWarning dlg;
    dlg.m_warning = "Saving will replace this older design with the current format. "
                    "Make a backup or use Save As to keep the original. "
                    "To overwrite the original, enter the number shown below.";
    int answer;
    if (dlg.DoModal() != IDOK || sscanf(dlg.m_numeric, "%d", &answer) != 1 || answer != dlg.m_i)
      return Cancelled;
  }
  return WriteCurrentDesign();
}

void CMainFrame::OnFileSaveMap()
{
  SaveCurrentDesign();
}

CMainFrame::DraftOutcome CMainFrame::DecideDraft(bool quiet)
{
  if (!IS_MODIFIED) return NoChanges;
  if (!quiet)
  {
    int answer = MessageBox("Save changes to the current design before continuing?",
                            "Design Warning", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (answer == IDNO) return Discarded;
    if (answer != IDYES) return Cancelled;
  }
  return SaveCurrentDesign();
}

bool CMainFrame::CanLeaveDraft(bool quiet)
{
  DraftOutcome outcome = DecideDraft(quiet);
  return outcome == NoChanges || outcome == Saved || outcome == Discarded;
}

void RUNTIME_ENVIRONMENT::DefaultFoldersFromRoot(const CString& root, const CString& name)
{
  m_rootDir = root;
  DefaultFoldersFromDesign(m_rootDir + name + "\\");
}

BOOL CMainFrame::LoadDesign(LPCSTR name, int startLvl)
{
  DesignReadGuard design;
  if (!design.OpenOrReport(name)) return FALSE;
  BOOL success = TRUE;
  CWaitCursor cursor;   
  DWORD lvlCount=0;
  BOOL UsingGlobalStart=TRUE;

  CopyEventData.Clear();
  levelData.Clear();
  UndoData.RemoveAll();
  
  CString msg;
  msg.Format("Begin loading design data for %s\n",name);
  WriteDebugString(msg);   
  
  if (loadDesign(name))
  {
    WriteDebugString("Finished loading design data\n");

    //CString temp;

    //StripOneFolderFromFilenamePath(name, temp);
    rte.DefaultFoldersFromDesign(name);


    bool found=false;
    int lvl;

    if (startLvl >= 0)
    {
      lvl = startLvl;
      UsingGlobalStart=FALSE;
    }
    else
    {
      lvl = globalData.startLevel;
      UsingGlobalStart=TRUE;
    }

    while ((!found)&&(lvlCount<MAX_LEVELS))
    {
      if (levelExists(lvl))
      {
         WriteDebugString("About to call LoadLevel for LEVEL%.3i.LVL.\n", lvl+1);

         if (LoadLevel(lvl))
         {
           found=true;
           CLEAR_MODIFIED;
           globalData.currLevel = lvl;

           if (!globalData.levelInfo.stats[lvl].used)
           {
             WriteDebugString("Adjusting globalData level 'Used' to TRUE for start level\n");
             globalData.levelInfo.stats[lvl].used=TRUE;
           }

           if ((UsingGlobalStart)&&(lvl!=globalData.startLevel))
           {               
             CString message;
             message.Format("The original start level %i could not be loaded.\nIt has been changed to be level %i\n",
                        globalData.startLevel+1, lvl+1);               
             MsgBoxError(message);
             globalData.startLevel=lvl;
           }
         }
      }
      else
      {
        if ((UsingGlobalStart)&&(lvl==globalData.startLevel))
        {
          WriteDebugString("Start level LEVEL%.3i.LVL doesn't exist, searching for valid level\n", lvl+1);
        }
        else if ((!UsingGlobalStart) && (lvl==startLvl))
        {
          WriteDebugString("Start level LEVEL%.3i.LVL doesn't exist, searching for valid level\n", lvl+1);
        }
        else if (globalData.levelInfo.stats[lvl].used)
        {
          WriteDebugString("Level LEVEL%.3i.LVL doesn't exist, searching for valid level\n", lvl+1);
        }
      }

      lvl++;lvlCount++;
      // no need to retry same level
      if ((UsingGlobalStart) && (lvl==globalData.startLevel)) lvl++;
      if ((!UsingGlobalStart) && (lvl==startLvl)) lvl++;

      if (lvl >= MAX_LEVELS) lvl=0;
    }

    if (!found)
    {
       MsgBoxError("Failed to load start level for design","Level Loading Error");
       clearDesign();
       success = FALSE;
    }
  }
  else
  {
    MsgBoxError("Failed to load design data file","Design Loading Error");
    clearDesign();
    success = FALSE;
  }

  //if (success)
  {
    m_mapType = (globalData.levelInfo.stats[globalData.currLevel].overland ? OVERLAND_TYPE : DUNGEON_TYPE);

    if (m_mapType == OVERLAND_TYPE)
    {
      if (m_mode == WALL_MODE)
        m_mode = BLOCKAGE_MODE;
    }
  }

  return success;
}

void CMainFrame::OnFileOpenMap()
{
  CString selected;
  if (ChooseEditorFolder(GetSafeHwnd(), L"Search for Design folder", rte.RootDir(), selected) != S_OK)
    return;
  if (!ConfirmDesignLocation(selected) || !CanLeaveDraft()) return;
  OpenSelectedDesign(selected);
}

void CMainFrame::OpenSelectedDesign(const CString& selected)
{
  CString newDesignDir(selected);
  newDesignDir.TrimRight('\\');
  newDesignDir += '\\';
  DesignReadGuard design;
  if (!design.OpenOrReport(newDesignDir)) return;
  if (!FileExists(newDesignDir + "Data\\game.dat"))
  {
    MsgBoxError("Could not find " + newDesignDir + "Data\\game.dat", "Design Loading Error");
    return;
  }
  RUNTIME_ENVIRONMENT original = rte;
  rte.DefaultFoldersFromDesign(newDesignDir, true);
  if (!LoadConfigFile(rte.ConfigDir()))
  {
    rte = original;
    return;
  }
  {
    for (int i=0;i<MAX_COLOR_SLOTS;i++)
    {
      ::DeleteObject(m_ColorBrushes[i]);
      m_ColorBrushes[i] = ::CreateSolidBrush(m_Colors[i]);
    };
  };


  if (LoadDesign(newDesignDir))
  {
    currX = globalData.startX;
    currY = globalData.startY;

    if ((currX < 0) || (currX >= globalData.levelInfo.stats[globalData.startLevel].area_width))
    {
      currX  = max(0, currX);
      currX  = min(globalData.levelInfo.stats[globalData.startLevel].area_width-1, currX);
    }
    if ((currY < 0) || (currY >= globalData.levelInfo.stats[globalData.startLevel].area_height))
    {
      currY  = max(0, currY);
      currY  = min(globalData.levelInfo.stats[globalData.startLevel].area_height-1, currY);
    }
    currFacing = globalData.startFacing;
    party.facing = currFacing;
    party.Posy = currY;
    party.Posx = currX;
  }
  else
  {
    if (!LoadDesign(ede.TemplateDir()))
    {
      MessageBox("Cannot load Default Design"," Fatal Error", MB_ICONSTOP|MB_OK);
      abort();
    };
  };

  WriteDebugString("About to call ResetView.\n");
  CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
  if (pView != NULL) pView->ResetView();

  WriteDebugString("About to call UpdateAllViews.\n");
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
  ((CUAFWinEdApp*)AfxGetApp())->SetTitle();
  WriteDebugString("Exiting CMainFrame::OnFileOpenMap\n");
}


BOOL CMainFrame::ConfigureNewDesign(CGlobalDataDlg *dlg)
{
  do
  {
    int result;
    result = dlg->DoModal();
    if (result != IDOK)
    {
      return FALSE;
    };
    dlg->GetData(globalData);
    if (globalData.designName == "")
    {
      MsgBoxInfo("You must supply a 'Design Name'","Error");
    };
  } while (globalData.designName == "");

  return TRUE;
}

BOOL CMainFrame::SaveNewDesign(void)
{
  CString root;
  StripOneFolderFromFilenamePath(rte.RootDir(), root);
  CString suggestion = root;
  bool madeSuggestion = false;
  if (globalData.designName.FindOneOf("\\/:*?\"<>|") == -1)
  {
    CString namedFolder = root + globalData.designName + ".dsn";
    madeSuggestion = CreateDirectory(namedFolder, NULL) != FALSE;
    if (madeSuggestion || PathIsDirectory(namedFolder)) suggestion = namedFolder;
  }
  DraftOutcome result = SaveAs(suggestion);
  // RemoveDirectory only removes empty folders and never removes their contents.
  if (madeSuggestion && result != Saved) RemoveDirectory(suggestion);
  else if (madeSuggestion && (suggestion + "\\").CompareNoCase(rte.DesignDir()) != 0)
    RemoveDirectory(suggestion);
  return result == Saved;
}


//*****************************************************************************
// NAME:    CMainFrame::OnNewdesign
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnFileNewMap()
{
  if (!CanLeaveDraft()) return;
  CString created;
  if (((CUAFWinEdApp*)AfxGetApp())->RunNewDesignWizard(created))
    OpenSelectedDesign(created);
}

//*****************************************************************************
// NAME:    CMainFrame::OnPassthruwalls
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnPassthruwalls() 
{
	PassThruWalls = !PassThruWalls;	
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdatePassthruwalls
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdatePassthruwalls(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }
  else
    pCmdUI->Enable(TRUE);

	pCmdUI->SetCheck(PassThruWalls);	
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewChars
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewChars() 
{
	CCharacterEditor dlg;
  dlg.DoModal();
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnItemsAccess
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnItemsAccess() 
{
   m_accessMode=!m_accessMode;
   if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateItemsAccess
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateItemsAccess(CCmdUI* pCmdUI) 
{  
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }

  pCmdUI->Enable( (m_mode == WALL_MODE) );
  if (m_mode == WALL_MODE)
    pCmdUI->SetCheck(m_accessMode);
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewEntrypoints
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewEntrypoints() 
{
	CEntryPointDlg dlg(globalData.levelInfo.stats[globalData.currLevel], currEntryPoint);

  if (dlg.DoModal() == IDOK)
  {
     dlg.GetData(globalData.levelInfo.stats[globalData.currLevel]);
     SET_MODIFIED;

     if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
       ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
  }
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewGlobaldata
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewGlobaldata() 
{
	CGlobalDataDlg dlg(globalData);	
	if (dlg.DoModal() == IDOK)
  {
		dlg.GetData(globalData);	
    SET_MODIFIED;
    if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    {
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);   
      ((CUAFWinEdApp*)AfxGetApp())->SetTitle();
    }
  }
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewKeys
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewKeys() 
{
	CItemKeyQuestDlg dlg(ITEM_FLAG | KEY_FLAG | QUEST_FLAG,&globalData);	
	if (dlg.DoModal()==IDOK)
  { 
    dlg.GetData(&globalData);
  };
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewLeveldata
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewLeveldata()
{
  ShowLevelPicker(globalData.currLevel);
}

void CMainFrame::ShowLevelPicker(int initialLevel)
{
  BOOL ok = FALSE;

  // until the editor gets better error handling, it is important
  // that a valid level is loaded or created before leaving this
  // function. Thus, the while loop.
  while (!ok)
  {
    // this dialog is not supposed to exit until a valid 'used'
    // level is chosen. That doesn't guarantee the level will load.
    CString ovName="";
    if (globalData.levelInfo.stats[globalData.currLevel].overland)
      ovName = BackgroundSets[1].backgroundFile;

    levelData.GetSlots();

    CSelectLevel dlg(initialLevel);
    dlg.m_ovName = ovName;

    DWORD result = dlg.DoModal();

    if (result == IDOK)
    {    
      if (globalData.currLevel != dlg.m_level)
      {
        if (!CanLeaveDraft()) return;

        currX=0;
        currY=0;
        currFacing=FACE_EAST;
        party.facing = currFacing;
        // if level exists, load it
        // else working with new un-saved level
        if (levelExists(dlg.m_level))
        {
          if (!LoadLevel(dlg.m_level))
          {
            MsgBoxError("Failed to load level", "Level Loading Error");
          }
          else
          {
            ok = TRUE; // existing level loaded ok
          }
        }
        else
          ok = TRUE; // new level     

        if (ok)
          globalData.currLevel = dlg.m_level; // new or loaded level
      }
      else
      {
        levelData.SetSlots();
        ok=TRUE; // using same level
      }
    }
    else
    {
      levelData.SetSlots();
      return; // Cancel leaves the view, cursor and editing mode in place.
    }
  }

  m_mapType = (globalData.levelInfo.stats[globalData.currLevel].overland ? OVERLAND_TYPE : DUNGEON_TYPE);

  if (m_mapType == OVERLAND_TYPE)
    m_mode = BLOCKAGE_MODE;
  else
    m_mode = WALL_MODE;  

  levelData.area_height = globalData.levelInfo.stats[globalData.currLevel].area_height;
  levelData.area_width = globalData.levelInfo.stats[globalData.currLevel].area_width;

  if ((currX < 0) || (currX >= levelData.area_width))
    currX = 0;
  if ((currY < 0) || (currY >= levelData.area_height))
    currY = 0;

  if (pWallSlotMgr!=NULL) pWallSlotMgr->Clear(); 
  if (pBgSlotMgr!=NULL) pBgSlotMgr->Clear();

  CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
  if (pView != NULL)
    pView->ResetView();

  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);   
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewareamap
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewareamap() 
{
  globalData.useAreaView = !globalData.useAreaView;	

  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateViewareamap
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateViewareamap(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }
  else
    pCmdUI->Enable(TRUE);

  pCmdUI->SetCheck(globalData.useAreaView);
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateFileSaveMap
//
// PURPOSE: Disable save when using editor's default design
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateFileSaveMap(CCmdUI* pCmdUI) 
{
  
  pCmdUI->Enable(
               (rte.DesignDir() != ede.TemplateDir())
            && (rte.DesignDir() != ""));
  return;
}




//*****************************************************************************
// NAME:    CMainFrame::OnViewSpicPool
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewSpicPool() 
{
  CSmallPicPoolDlg dlg;
  dlg.DoModal();
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewIconPool
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewIconPool() 
{
  CIconPicPoolDlg dlg;
  dlg.DoModal();
  flushOldImages();
}


//*****************************************************************************
// NAME:    CMainFrame::OnEditItems
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnEditItems() 
{ 
  ITEM_DATA_TYPE tempItemData;
  BOOL SaveChangeFlag = IS_MODIFIED;
  CItemEditor dlg;

  tempItemData=itemData;  // Save in case edit is canceled.
  dlg.m_pItemData=&itemData;
  if (dlg.DoModal()!=IDOK)
  {
    if (!(tempItemData==itemData))  // Was anything changed?
    {
      if (AskAreYouSure()) // Are you sure you want to lose your changes?
      {
        itemData=tempItemData;  // Restore old values
        if (!SaveChangeFlag) CLEAR_MODIFIED;
      };
    };
  };
  flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnEditMonsters
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnEditMonsters() 
{ 
  MONSTER_DATA_TYPE tempMonsterData;
  BOOL SaveChangeFlag = IS_MODIFIED;
  CMonsterEditor dlg;

  tempMonsterData=monsterData;  // Save in case edit is canceled.
  dlg.m_pMonsterData=&monsterData;
  if (dlg.DoModal()!=IDOK)
  {
    if (!(tempMonsterData==monsterData))  // Was anything changed?
    {
      if (AskAreYouSure()) // Are you sure you want to lose your changes?
      {
        monsterData=tempMonsterData;  // Restore old values
        if (!SaveChangeFlag) CLEAR_MODIFIED;
      };
    };
  };
  flushOldImages();
}


//*****************************************************************************
// NAME:    CMainFrame::OnEditSpells
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnEditSpells() 
{ 
  SPELL_DATA_TYPE tempSpellData;
  BOOL  SaveChangeFlag = IS_MODIFIED;
  CSpellEditor dlg;

  tempSpellData=spellData;  // Save in case edit is canceled.
  dlg.m_pSpellData=&spellData;
  if (dlg.DoModal()!=IDOK)
  {
    if (!(tempSpellData==spellData))  // Was anything changed?
    {
      if (AskAreYouSure()) // Are you sure you want to lose your changes?
      {
        if (!SaveChangeFlag) CLEAR_MODIFIED;
        spellData=tempSpellData;  // Restore old values
      };
    };
  };
  flushOldImages();
}


#ifdef OLD_SPECIAL_ABILITIES
#else
//*****************************************************************************
// NAME:    CMainFrame::OnEditSpecialAbilities
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnEditSpecialAbilities() 
{ 
  A_SPECABILITY_DEF_L temp;
  temp.Copy(specialAbilitiesData);
  CChooseSpeclAbDlg dlg(temp,"Edit Special Abilities");
  if (dlg.DoModal() == IDOK)
  {
    if (dlg.GetData(specialAbilitiesData)) SET_MODIFIED;
  };
}

//*****************************************************************************
// NAME:    CMainFrame::OnTestSpecialAbilities
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnTestSpecialAbilities() 
{ 
  A_SPECABILITY_DEF_L temp;
  temp.Copy(specialAbilitiesData);
  TestAllSpecialAbilities(&temp);
}


#endif

//*****************************************************************************
// NAME:    CMainFrame::OnImportexport
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnImportexport() 
{
  CDbUtils dlg;
  dlg.DoModal();
  flushOldImages();
}

void CMainFrame::OnCheckSkills(void)
{
  CheckSkills();
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateViewEntrypoints
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateViewEntrypoints(CCmdUI* pCmdUI) 
{
    pCmdUI->Enable(TRUE);
}
//*****************************************************************************
// NAME:    CMainFrame::OnUpdateClearLeveldata
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateClearLeveldata(CCmdUI* pCmdUI) 
{
    pCmdUI->Enable(TRUE);
}
//*****************************************************************************
// NAME:    CMainFrame::OnClearLeveldata
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnClearLeveldata() 
{
   if (MsgBoxYesNo("Clear current level and reset to defaults?", "Level Warning") == IDYES)
   {
     PumpWinMsgs();
     CWaitCursor cursor;
     SET_MODIFIED;
     
     //flushOldImages();
     if (pWallSlotMgr!=NULL) pWallSlotMgr->Clear(); 
     if (pBgSlotMgr!=NULL) pBgSlotMgr->Clear();

     levelData.Clear();
     fillDefaultArtSlots(levelData,globalData.levelInfo.stats[globalData.currLevel].overland);
     levelData.SetSlots();
     if (loadWallSetSurfaces())
     {
       currBlockage = BlockedBlk;
       currWallSlot = FindFirstLoadedWall();
       currBkGnd = FindFirstLoadedBackground();
       if (currWallSlot < 0) currWallSlot=0;
       if (currBkGnd < 0) currBkGnd=0;
     }

     fillDefaultLevelData(levelData, globalData.currLevel, 
                          globalData.levelInfo.stats[globalData.currLevel].area_width, 
                          globalData.levelInfo.stats[globalData.currLevel].area_height, 
                          globalData.levelInfo.stats[globalData.currLevel].overland, 
                          TRUE);        

      levelData.GetSlots();

      CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
      if (pView != NULL)
        pView->ResetView();

      if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      {
        ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
        ((CUAFWinEdApp*)AfxGetApp())->SetTitle();
      }
   }
}
//*****************************************************************************
// NAME:    CMainFrame::OnClearDesigndata
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnClearDesigndata() 
{
   if (MsgBoxYesNo("Clear current design?\nThis action will reset defaults and clear all levels.", 
                    "Design Warning") == IDYES)
   {
      PumpWinMsgs();
      CWaitCursor cursor;
      SET_MODIFIED;
      LoadConfigFile(ConfigFile.GetFilename());      
      
      CUAFWinEdApp *pApp = reinterpret_cast<CUAFWinEdApp*>(AfxGetApp());
      pApp->LoadDefaultDBFiles(); 

      clearDesign(TRUE);     
      for (int i=0;i<MAX_LEVELS;i++)
      {
        if (!globalData.levelInfo.stats[i].used)
          deleteLevel(i);
      }
      
      //flushOldImages();
      if (pWallSlotMgr!=NULL) pWallSlotMgr->Clear(); 
      if (pBgSlotMgr!=NULL) pBgSlotMgr->Clear();

      CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
      if (pView != NULL)
        pView->ResetView();

      if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      {
        ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
        ((CUAFWinEdApp*)AfxGetApp())->SetTitle();
      }
      if (MsgBoxYesNo("Would you also like to delete all files in the design folder?", 
                       "Delete Design Files Warning") == IDYES)
      {
         CString path = GetDesignPath(NULL);
         DeleteAllFilesInFolder(path);	
      }
   }
}

//*****************************************************************************
// NAME:    CMainFrame::OnViewStepevents
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnViewStepevents() 
{
   CStepEventDlg dlg(levelData);

   if (dlg.DoModal() == IDOK)
   {
      dlg.GetData(levelData);	
      SET_MODIFIED;
   }
   flushOldImages();
}

//*****************************************************************************
// NAME:    CMainFrame::OnUpdateViewStepevents
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::OnUpdateViewStepevents(CCmdUI* pCmdUI) 
{
    pCmdUI->Enable(TRUE);
}

void CMainFrame::OnViewEvents() 
{
  CEventViewer dlg(currX,currY);
  dlg.DoModal();	
  flushOldImages();
}

void CMainFrame::OnUpdateViewEvents(CCmdUI* pCmdUI) 
{
    pCmdUI->Enable(TRUE);
}

void CMainFrame::OnDoublefillwallslot() 
{
  DoubleFillWallSlot = !DoubleFillWallSlot;	
}

void CMainFrame::OnUpdateDoublefillwallslot(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }
  else
    pCmdUI->Enable(TRUE);

  pCmdUI->SetCheck(DoubleFillWallSlot);	
}

extern CString UAInstallPath;

void CMainFrame::SaveUAFolder()
{
  if (UAInstallPath.IsEmpty()) return;

  HKEY key;
  if (::RegCreateKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\UAFEditor", 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &key, NULL) == ERROR_SUCCESS)
  {
    ::RegSetValueExA(key, "UAInstall", 0, REG_SZ,
                     reinterpret_cast<const BYTE*>(UAInstallPath.GetString()),
                     UAInstallPath.GetLength()+1);
    ::RegCloseKey(key);
  }
}

void CMainFrame::RestoreUAFolder()
{
  char temp[_MAX_PATH+1];
  DWORD len = sizeof(temp);
  DWORD rc = ::RegGetValueA(HKEY_CURRENT_USER, "SOFTWARE\\UAFEditor", "UAInstall",
                            RRF_RT_REG_SZ, NULL, temp, &len);

  if (rc != ERROR_SUCCESS) return;
  if (strlen(temp) == 0) return;
  UAInstallPath = temp;
}

// used to save and restore the positions of open windows
static const TCHAR RegFmtStr[] = "%d,%d,%d,%d,%d,%d,%d,%d,%d";

//*****************************************************************************
// NAME:    CMainFrame::SaveState
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************

void CMainFrame::SaveState()
{
  if (ScreenModeChanged) return;
  WINDOWPLACEMENT wp;
  wp.length = sizeof(WINDOWPLACEMENT);
  GetWindowPlacement(&wp);
  CString RegStr;
  RegStr.Format(RegFmtStr,
                wp.rcNormalPosition.top,
                wp.rcNormalPosition.left,
                wp.rcNormalPosition.bottom,
                wp.rcNormalPosition.right,
                wp.ptMinPosition.x,
                wp.ptMinPosition.y,
                wp.ptMaxPosition.x,
                wp.ptMaxPosition.y,
                wp.showCmd);

  /*  The following does not work with Visual Studio 2015.
   * I'm going to try using the Windows API to accomplish this.
   * Wish me luck!
   *
   * CRegKey key;
   * key.Create(HKEY_LOCAL_MACHINE,"SOFTWARE\\UAFEditor");
   * key.SetValue(RegStr, "WindowPositions");
   * key.Close();
   */
  LONG status;
  HKEY hkey;
  status = RegOpenKeyEx(HKEY_CURRENT_USER,
                        "SOFTWARE\\UAFEditor",
                        0,
                        KEY_ALL_ACCESS,
                        &hkey);
  if (status == ERROR_FILE_NOT_FOUND)
  {
    status = RegCreateKeyEx(HKEY_CURRENT_USER,
                            "SOFTWARE\\UAFEditor",
                            0,
                            0,
                            REG_OPTION_NON_VOLATILE,
                            KEY_ALL_ACCESS,
                            0,
                            &hkey,
                            0);
  };
  if ((status == ERROR_SUCCESS) && (hkey != NULL))
  {
    status = RegSetValueEx(hkey,
                           "WindowPositions",
                           0,
                           REG_SZ,
                           (const BYTE *)(LPCSTR)RegStr,
                           (DWORD)(RegStr.GetLength() + 1));
    RegCloseKey(hkey);
  }
  else
  {
    MessageBox("Failed to write registry \"WindowPosition\"", "Alert", MB_OK);
  };
}

//*****************************************************************************
// NAME:    CMainFrame::RestoreState
//
// PURPOSE: 
//
// RETURNS: None
//*****************************************************************************
void CMainFrame::RestoreState()
{
  char temp[512];
  DWORD len = sizeof(temp);
  DWORD rc = ::RegGetValueA(HKEY_CURRENT_USER, "SOFTWARE\\UAFEditor", "WindowPositions",
                            RRF_RT_REG_SZ, NULL, temp, &len);

  if (rc != ERROR_SUCCESS)
    return;

  if (strlen(temp) == 0)
    return;

  WINDOWPLACEMENT wp;
  wp.length = sizeof(WINDOWPLACEMENT);
  wp.flags = WPF_SETMINPOSITION;
  sscanf((LPCTSTR)temp,
         RegFmtStr,
         &wp.rcNormalPosition.top,
         &wp.rcNormalPosition.left,
         &wp.rcNormalPosition.bottom,
         &wp.rcNormalPosition.right,
         &wp.ptMinPosition.x,
         &wp.ptMinPosition.y,
         &wp.ptMaxPosition.x,
         &wp.ptMaxPosition.y,
         &wp.showCmd);
  SetWindowPlacement(&wp);
}

void CMainFrame::OnUndolast() 
{
  UndoDataType temp;
  if (UndoData.GetCount() > 0)
  {
    temp = UndoData.RemoveTail();
    UndoAction(temp);	
    if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
      ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
  }
}

void CMainFrame::OnUpdateUndolast(CCmdUI* pCmdUI) 
{
  pCmdUI->Enable(UndoData.GetCount() > 0);
}


LRESULT CMainFrame::WindowProc(UINT message, WPARAM wParam, LPARAM lParam) 
{
  switch (message)
  {
  case WM_POWERBROADCAST:
   if(wParam == PBT_APMQUERYSUSPEND)
      return BROADCAST_QUERY_DENY;
   return TRUE;


  case WM_CLOSE:
    if (!CanLeaveDraft()) return 0;
    DestroySearchDlg();

    SaveToolbarPlacement();

    SaveState();
    break;

  case WM_SHOWWINDOW:
  case WM_ACTIVATE:
    if ((bActive == FALSE) && ((wParam==WA_ACTIVE)||(wParam==WA_CLICKACTIVE)))
    {
      bActive = TRUE;      
      TRACE("Editor active: %s\n", (bActive?"Yes":"No"));
      if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
        ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
    }
    break;

  case WM_ACTIVATEAPP:
    if ((!bActive)&&(wParam))
    {
      ::SetForegroundWindow( AfxGetMainWnd()->m_hWnd );
      if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
        ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
    }
    bActive = wParam;
    TRACE("Editor active: %s\n", (bActive?"Yes":"No"));
    break;  
  }

  return CFrameWnd::WindowProc(message, wParam, lParam);
}


void CrossReferencePicPool(CR_LIST *pCRList)
{
  CR_REFERENCE crReference;
  POSITION pos;
  crReference.m_referenceName = "PIC Pool";
  crReference.m_referenceType = CR_TYPE_global;
  for (pos = global_SmallPicImport.GetHeadPosition(); pos!=NULL; global_SmallPicImport.GetNext(pos))
  {
    global_SmallPicImport.GetAt(pos)->CrossReference(pCRList, &crReference);
  };
}

void CrossReferenceIconPool(CR_LIST *pCRList)
{
  CR_REFERENCE crReference;
  POSITION pos;
  crReference.m_referenceName = "Icon Pool";
  crReference.m_referenceType = CR_TYPE_global;
  for (pos = global_IconPicImport.GetHeadPosition(); pos!=NULL; global_IconPicImport.GetNext(pos))
  {
    global_IconPicImport.GetAt(pos)->CrossReference(pCRList, &crReference);
  };
}


void CMainFrame::OnValidateGame() { ReviewAdventure(false); }
void CMainFrame::OnExportGame() { ReviewAdventure(true); }

void CMainFrame::ReviewAdventure(bool exporting)
{
  if (exporting && (IS_MODIFIED || globalData.designName.IsEmpty()))
  {
    if (MessageBox("Export uses the saved adventure. Save the current design before reviewing the package?",
                   "Save before export", MB_OKCANCEL | MB_ICONQUESTION) != IDOK) return;
    if (SaveCurrentDesign() != Saved) return;
  }
  int requestedLevel = -1;
  CString output;
  {
    // Keep validation and package construction on the same published generation.
    DesignReadGuard guard;
    CString error;
    if (!guard.OpenForInspection(rte.DesignDir(), error))
    {
      MsgBoxError(error, exporting ? "Export Game" : "Validate Game");
      return;
    }
    GameValidation::Findings findings;
    {
      CWaitCursor wait;
      GameValidation::Run(findings);
    }
    if (ReviewGame(*this, findings, exporting, requestedLevel) == IDOK && exporting)
    {
      GameExport::Options options;
      options.designDir = rte.DesignDir();
      options.playerPath = ede.TemplateDir() + "DungeonCraft.exe";
      options.gameName = globalData.designName;
      options.executableName = "DungeonCraft.exe";
      ChooseGamePackage(*this, options, output);
    }
  }
  if (!output.IsEmpty()) MsgBoxInfo("Exported game folder:\n" + output, "Export complete");
  if (requestedLevel >= 0) ShowLevelPicker(requestedLevel);
}

void CMainFrame::OnValidateDesign() 
{
  EditorStatusMsg("Validating event data...");
  BOOL result = TRUE;
  result = levelData.eventData.Validate();

  if (result)
  {
    EditorStatusMsg("Validation successful");
    MsgBoxInfo("Validation Successful", "Design Validation");
  }
  else
  {
    EditorStatusMsg("Validation failed");
#ifdef VERIFYFILE
    MsgBoxError("Some events/spells/monsters/items are incomplete or invalid.\nCheck the file Verify.txt for details.", "Design Validation");
#else
    MsgBoxError("Some events/spells/monsters/items are incomplete or invalid.\nUse Global/CrossReference for details.", "Design Validation");
#endif
  }
  {
    CR_LIST crList;
    CR_REFERENCE crReference;
    crReference.m_referenceName = "C++code";
    crReference.m_referenceType = CR_TYPE_code;
    crList.CR_AddPicReference(MAPART, &crReference);
    crList.CR_AddPicReference(OVERLANDART, &crReference);
    crList.CR_AddPicReference(AREAVIEWART, &crReference);
    crList.CR_AddPicReference(DEFAULT_TITLE_BG, &crReference);
    crList.CR_AddPicReference(DEFAULT_CREDITS_BG, &crReference);
    crList.CR_AddPicReference(DEFAULT_CC, &crReference);
    crList.CR_AddPicReference(DEFAULT_CDI, &crReference);
    crList.CR_AddPicReference(DEFAULT_CD, &crReference);
    crList.CR_AddPicReference(DEFAULT_CWD, &crReference);
    crList.CR_AddPicReference(DEFAULT_CWW, &crReference);
    crList.CR_AddPicReference(DEFAULT_FR, &crReference);
    crList.CR_AddPicReference(DEFAULT_HB, &crReference);
    crList.CR_AddPicReference(DEFAULT_VB, &crReference);
    crList.CR_AddPicReference(DEFAULT_IB, &crReference);
    crList.CR_AddPicReference(DEFAULT_CA, &crReference);
    crList.CR_AddPicReference(DEFAULT_TR, &crReference);
    crList.CR_AddPicReference(DEFAULT_MONSTER_ICON, &crReference);
    crList.CR_AddPicReference(DEFAULT_IIRT, &crReference);
    crList.CR_AddPicReference(DEFAULT_IIRS, &crReference);
    crList.CR_AddPicReference(DEFAULT_IIRA, &crReference);
    crList.CR_AddPicReference(DEFAULT_SIR, &crReference);
    crList.CR_AddPicReference(DEFAULT_STC, &crReference);
    crList.CR_AddPicReference(DEFAULT_STH, &crReference);
    crList.CR_AddPicReference(DEFAULT_STL, &crReference);
    crList.CR_AddPicReference(DEFAULT_NPC_ICON, &crReference);
    crList.CR_AddPicReference(DEFAULT_NPC_PIC, &crReference);
    crList.CR_AddPicReference(DEFAULT_CURSOR, &crReference);
    crList.CR_AddPicReference(DEFAULT_OVERLAND, &crReference);
    crList.CR_AddPicReference(DEFAULT_ZONEAVART, &crReference);
    crList.CR_AddPicReference(AREAVIEWART, &crReference);
    crList.CR_AddSoundReference(DEF_STEP_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_BUMP_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_INTRO_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_DEATH_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_HIT_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_MISS_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_LAUNCH_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_CAST_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_CHAR_DEATH_SOUND, &crReference);
    crList.CR_AddSoundReference(DEF_CHAR_MOVE_SOUND, &crReference);


    CrossReferencePicPool(&crList); //global_SmallPicImport.CrossReference();
    CrossReferenceIconPool(&crList);
    monsterData.CrossReference(&crList);
    spellData.CrossReference(&crList);
    itemData.CrossReference(&crList);
    globalData.CrossReference(&crList);
    CrossReferenceResources(&crList);
    CrossReferenceSavedCharacters(&crList);
    specialAbilitiesData.CrossReference(&crList);
    {
      CrossReference dlg(&crList);
      dlg.DoModal();
    }

  };
}



void CMainFrame::OnGameVersion() 
{
	VersionDlg dlg;
	dlg.m_VersionText.Format("Game Version = %4.7f",globalData.version);
	dlg.DoModal();
  flushOldImages();
}

void CMainFrame::OnImportfrua() 
{
  if (IS_MODIFIED)
  {    
  }

  CImportFRUAData dlg;
  dlg.DoModal();
  flushOldImages();
}

void CMainFrame::OnUpdateBLOCKType(CCmdUI* pCmdUI) 
{
	 pCmdUI->SetCheck(m_BLOCK_Type);		
}

void CMainFrame::OnBLOCKType() 
{
  // toggle current state
  m_BLOCK_Type = !m_BLOCK_Type;
  
  CUAFWinEdView* pView = (CUAFWinEdView*)((CFrameWnd*)(AfxGetApp()->m_pMainWnd))->GetActiveView();
  CDataExchange DX(pView, false);
  pView->UpdateBlockageBox(&DX);  // Erase the whole thing.
}

void CMainFrame::OnUpdateKwikKlik(CCmdUI* pCmdUI) 
{
	 pCmdUI->SetCheck(m_KwikKlik);		
}

void CMainFrame::OnKwikKlik() 
{
  // toggle current state
  m_KwikKlik = !m_KwikKlik;
}

void CMainFrame::OnUpdateValidateDesign(CCmdUI* pCmdUI) 
{
  pCmdUI->Enable(levelData.eventData.GetCount() > 0);	
}

void CMainFrame::OnTilemapdata() 
{
  m_TileMap = !m_TileMap;	
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

void CMainFrame::OnUpdateTilemapdata(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->SetCheck(FALSE);
    pCmdUI->Enable(FALSE);
    return;
  }
  else
    pCmdUI->Enable(TRUE);

  pCmdUI->SetCheck(m_TileMap);
}

//void CMainFrame::OnEditConfig() 
//{  
//  OpenTextFileForEdit(ConfigFile.GetFilename());
//}

//void CMainFrame::OnReloadConfig() 
//{
//  FileParse tempCONFIG;
//  tempCONFIG = ConfigFile;
//
//  if (!LoadConfigFile(tempCONFIG.GetFilename()))
//  {
//    CString msg;
//    msg.Format("Failed to load config file: %s\nRestoring original Config", tempCONFIG.GetFilename());
//    MsgBoxError("Config File Load Error");
//    ConfigFile = tempCONFIG;
//  }	
//
//  if (pWallSlotMgr!=NULL) pWallSlotMgr->Clear(); 
//  if (pBgSlotMgr!=NULL) pBgSlotMgr->Clear();
//
// if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
//   ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
//}

void CMainFrame::OnUpdateGlobalTestsaveddesign(CCmdUI* pCmdUI) 
{
	
}

void CMainFrame::OnUpdateGlobalTestsaveddesignfromstart(CCmdUI* pCmdUI) 
{
	
}

void CopyTestCharArt()
{
  CString src;
  CString dst;
  src = ede.TemplateIconArtDir() + DEFAULT_NPC_ICON;
  dst = rte.IconArtDir() + DEFAULT_NPC_ICON;
  CopyFile(src,dst,FALSE);
  src = ede.TemplateSmallPicDir() + DEFAULT_NPC_PIC;
  dst = rte.SmallPicDir() + DEFAULT_NPC_PIC;
  CopyFile(src,dst,FALSE);
}

void DeleteTestCharArt()
{
  CString dst;
  dst.Format("%s%s",GetDesignPath(), DEFAULT_NPC_ICON);
  DeleteFile(dst);
  
  dst.Format("%s%s",GetDesignPath(), DEFAULT_NPC_PIC);
  DeleteFile(dst);
}

void CMainFrame::OnGlobalTestsaveddesign() 
{
  HANDLE EngineEvent = CreatePlayerInstanceEvent();
  if (ERROR_ALREADY_EXISTS == GetLastError())
  {
    MsgBoxError("An instance of the engine is running already");
    CloseHandle(EngineEvent);
    return;
  }
  CloseHandle(EngineEvent);

  CString appName;
  char commandLine[_MAX_PATH+1];
  char workDir[_MAX_PATH+1];


  appName = rte.ExecutableDir() + "DungeonCraft.exe";
  GetDesignPath(workDir);
  if (workDir[strlen(workDir)-1] == '\\')
    workDir[strlen(workDir)-1] = '\0';



  if (PartyList.GetCount() > 0)
  {
    // format: -pc CharacterName1 -pc CharacterName2

    CString partyNames("");
    POSITION pos = PartyList.GetHeadPosition();
    while (pos != NULL)
    {
      CString tmp;
      CString name = PartyList.GetNext(pos);

      if (!name.IsEmpty())
      {
        tmp.Format(" \"-pc %s\"", name);
        partyNames += tmp;
      }
    }

    if (!partyNames.IsEmpty())
    {
      sprintf(commandLine, "\"%s\" \"-warp %i,%i,%i,%i\" %s",
              workDir, currX, currY, globalData.currLevel, currFacing, (LPCSTR)partyNames);
    }
    else
    {
      sprintf(commandLine, "\"%s\" \"-warp %i,%i,%i,%i\"",
              workDir, currX, currY, globalData.currLevel, currFacing);  
    }
  }
  else
  {
    sprintf(commandLine, "\"%s\" \"-warp %i,%i,%i,%i\"",
            workDir, currX, currY, globalData.currLevel, currFacing);
  }



  STARTUPINFO si;
  PROCESS_INFORMATION pi;
  memset(&pi, 0, sizeof(pi));
  memset(&si, 0, sizeof(si));

  si.cb = sizeof(STARTUPINFO);
  si.dwFlags = STARTF_FORCEONFEEDBACK;

  if (IS_MODIFIED)
  {
    CString temp;
    temp.Format("Do you want to run the game engine using\n\n"
                "  Design: %s\n"
                "  Engine: %s\n\nMake sure your design is saved!",
                workDir, appName);
              
    int result = MsgBoxYesNo(temp, "About to run external program");

    if (result != IDYES)
      return;
  }

  //WriteDebugString("Testing design, destroying SoundMgr(): %s\n", commandLine);
  //if (pSndMgr != NULL)
  //  delete pSndMgr;

  CopyTestCharArt();

  WriteDebugString("Testing Design, command line = \'%s\'\n", commandLine);

  BOOL success = CreateProcess((LPCTSTR)appName,
    commandLine,
                               NULL, NULL,
                               FALSE,
                               CREATE_NEW_PROCESS_GROUP,
                               NULL,
                               workDir,
                               &si,
                               &pi);
  if (!success)
  {
    DWORD error;
    error = GetLastError();
    WriteDebugString("Failed CreateProcess(a:%s, c:%s, w:%s)\n",
                     appName, commandLine, workDir);
    CString msg;
    msg.Format("Unable to start %s\nPlease check paths in config.txt and\nmake sure design is saved",
               appName);
    MsgBoxError(msg, "CreateProcess Failure");
  }
  //else
  //{
  //  WriteDebugString("Waiting for engine to exit from test run...\n");
  //  if (WaitForSingleObject(pi.hProcess, INFINITE) != WAIT_OBJECT_0)
  //    WriteDebugString("Error after WaitForSingleObject()\n");
  //}
  //WriteDebugString("Engine exit signaled after test run, creating SoundMgr()\n");
  //pSndMgr = new SoundMgr(AfxGetMainWnd()->m_hWnd);
}

void CMainFrame::OnGlobalTestsaveddesignfromstart() 
{
  HANDLE EngineEvent = CreatePlayerInstanceEvent();
  if (ERROR_ALREADY_EXISTS == GetLastError())
  {
    MsgBoxError("An instance of the engine is running already");
    CloseHandle(EngineEvent);
    return;
  }
  CloseHandle(EngineEvent);

  CString appName;
  char commandLine[_MAX_PATH+1];
  char workDir[_MAX_PATH+1];

  char designDir[_MAX_PATH+1];
  appName = rte.ExecutableDir() + "DungeonCraft.exe";
  strcpy(designDir, rte.DesignDir());
  if (designDir[strlen(designDir)-1] == '\\')
    designDir[strlen(designDir)-1] = '\0';
  sprintf(workDir, "%s", designDir);
  sprintf(commandLine, "\"%s\"", designDir);
  
  

  STARTUPINFO si;
  PROCESS_INFORMATION pi;
  memset(&pi, 0, sizeof(pi));
  memset(&si, 0, sizeof(si));

  si.cb = sizeof(STARTUPINFO);
  si.dwFlags = STARTF_FORCEONFEEDBACK;

  CString temp;
  temp.Format("Do you want to run the game engine using\n\n"
              "  Design:\n   %s\n\n"
              "  Engine:\n   %s\n\nMake sure your design is saved!",
              workDir, appName);
              
  int result = MsgBoxYesNo(temp, "About to run external program");

  if (result != IDYES)
    return;

  //WriteDebugString("Destroying SoundMgr()\n");
  //if (pSndMgr != NULL)
  //  delete pSndMgr;
  CopyTestCharArt();

  BOOL success = CreateProcess(appName,
    commandLine,
                               NULL, NULL,
                               FALSE,
                               CREATE_NEW_PROCESS_GROUP,
                               NULL,
                               workDir,
                               &si,
                               &pi);
  if (!success)
  {
    DWORD error;
    error = GetLastError();
    WriteDebugString("Failed CreateProcess(a:%s, c:%s, w:%s)\n",
                     appName, commandLine, workDir);
    CString msg;
    msg.Format("Unable to start %s\nPlease check paths in config.txt and\nmake sure design is saved",
               appName);
    MsgBoxError(msg, "CreateProcess Failure");
  }
  //else
  //{
  //  WriteDebugString("Waiting for engine to exit...\n");
  //  if (WaitForSingleObject(pi.hProcess, INFINITE) != WAIT_OBJECT_0)
  //    WriteDebugString("Error after WaitForSingleObject()\n");
  //}
  //WriteDebugString("Engine exit signaled, creating SoundMgr()\n");
  //pSndMgr = new SoundMgr(AfxGetMainWnd()->m_hWnd);
}

void CMainFrame::OnUpdateViewWallsets(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
    pCmdUI->Enable(FALSE);
  else
    pCmdUI->Enable(TRUE);	
}

void CMainFrame::OnUpdateViewBackdrops(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
    pCmdUI->Enable(FALSE);
  else
    pCmdUI->Enable(TRUE);		
}

void CMainFrame::OnHomepage() 
{
  ShellExecute(this->m_hWnd, 
    "open",
    "http://uaf.sourceforge.net", 
    NULL, NULL, SW_SHOW);	
}

void CMainFrame::OnDownloads() 
{
  ShellExecute(this->m_hWnd, 
    "open",
    "http://www.frua.dns2go.com",
    NULL, NULL, SW_SHOW);		
}

void CMainFrame::OnLogEventText() 
{
  levelData.eventData.LogEventText();	
  globalData.eventData.LogEventText();
}

void CMainFrame::OnUpdateLogEventText(CCmdUI* pCmdUI) 
{
  BOOL enable = ((levelData.eventData.GetCount()>0)||(globalData.eventData.GetCount()>0));
  pCmdUI->Enable(enable);		
}

void CMainFrame::OnQuadfillbgslot() 
{
  QuadFillBGSlot = !QuadFillBGSlot;	
}

void CMainFrame::OnUpdateQuadfillbgslot(CCmdUI* pCmdUI) 
{
  pCmdUI->SetCheck(QuadFillBGSlot);
  pCmdUI->Enable( m_mode == BG_MODE );
}

void CMainFrame::OnFillallmapdistantbgoff() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
    for (j=0;j<levelData.area_width;j++)
    {
      levelData.area[i][j].ShowDistantBG = FALSE;
      levelData.area[i][j].DistantBGInBands = FALSE;
    }
  }

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

void CMainFrame::OnFillallmapdistantbgon() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
    for (j=0;j<levelData.area_width;j++)
    {
      levelData.area[i][j].ShowDistantBG = TRUE;
      levelData.area[i][j].DistantBGInBands = TRUE;
    }
  }

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
}

void CMainFrame::OnFillallmapzone() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
    for (j=0;j<levelData.area_width;j++)
      levelData.area[i][j].zone = currZone;

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
    ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
}

void CMainFrame::OnUpdateFillallmapdistantbgon(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }
  pCmdUI->Enable( (m_mode == BG_MODE) || (m_mode == WALL_MODE) );
}

void CMainFrame::OnUpdateFillallmapdistantbgoff(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }
  pCmdUI->Enable( (m_mode == BG_MODE) || (m_mode == WALL_MODE) );
}

void CMainFrame::OnUpdateFillallmapzone(CCmdUI* pCmdUI) 
{
  pCmdUI->Enable( (m_mode == ZONE_MODE) );	
}

void CMainFrame::OnToggleTopmost() 
{
  IsTopMost = !IsTopMost;
  const CWnd *pWnd = IsTopMost?&wndTopMost:&wndNoTopMost;
  SetWindowPos(pWnd, 0,0,0,0, (SWP_NOSIZE|SWP_NOMOVE));	
}

void CMainFrame::OnUpdateToggleTopmost(CCmdUI* pCmdUI) 
{
  pCmdUI->SetCheck(IsTopMost);
}

void CMainFrame::OnLaunchdcconfig() 
{
  CGameResChange dlg;
  dlg.DoModal();

  /*
  CString appName;
  char cmdLine[_MAX_PATH+1];
  appName = m_installDir;
  appName += "\\UAFConfig\\DCConfig.exe";
  sprintf(cmdLine, "%s", (LPCSTR)appName);

  STARTUPINFO si;
  PROCESS_INFORMATION pi;
  memset(&pi, 0, sizeof(pi));
  memset(&si, 0, sizeof(si));

  si.cb = sizeof(STARTUPINFO);
  si.dwFlags = STARTF_FORCEONFEEDBACK;

  BOOL success = CreateProcess(appName,
                               cmdLine,
                               NULL, NULL,
                               FALSE,
                               CREATE_NEW_PROCESS_GROUP,
                               NULL,
                               NULL,
                               &si,
                               &pi);
  if (!success)
  {
    WriteDebugString("Failed CreateProcess(a:%s, c:%s)\n",
                     appName, cmdLine);
    CString msg;
    msg.Format("Unable to start %s\n", appName);
    MsgBoxError(msg, "CreateProcess Failure");
  }
  */
}

void CMainFrame::OnUpdateLaunchdcconfig(CCmdUI* pCmdUI) 
{
  pCmdUI->Enable(TRUE);
}

void CMainFrame::OnUpdateLaunchuaconfig(CCmdUI* pCmdUI) 
{
  pCmdUI->Enable(IsUAFConfigPresent);
}

void CMainFrame::OnLaunchuaconfig() 
{
  CString appName;
  char commandLine[_MAX_PATH+1];
  appName = ede.EditorExecutableDir();
  appName += "UAFConfig\\UAFConfig.exe";
  sprintf(commandLine, "%s", (LPCSTR)appName);

  STARTUPINFO si;
  PROCESS_INFORMATION pi;
  memset(&pi, 0, sizeof(pi));
  memset(&si, 0, sizeof(si));

  si.cb = sizeof(STARTUPINFO);
  si.dwFlags = STARTF_FORCEONFEEDBACK;

  BOOL success = CreateProcess(appName,
    commandLine,
                               NULL, NULL,
                               FALSE,
                               CREATE_NEW_PROCESS_GROUP,
                               NULL,
                               NULL,
                               &si,
                               &pi);
  if (!success)
  {
    WriteDebugString("Failed CreateProcess(a:%s, c:%s)\n",
                     appName, commandLine);
    CString msg;
    msg.Format("Unable to start %s\n", appName);
    MsgBoxError(msg, "CreateProcess Failure");
  }
}

void CMainFrame::OnFillallbackdropAlldir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
   for (j=0;j<levelData.area_width;j++)
      levelData.area[i][j].SetAllBG(currBkGnd);

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
}

void CMainFrame::OnFillallbackdropEastdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
   for (j=0;j<levelData.area_width;j++)
      levelData.area[i][j].eastBG = currBkGnd;

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);		
}

void CMainFrame::OnFillallbackdropNorthdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
   for (j=0;j<levelData.area_width;j++)
      levelData.area[i][j].northBG = currBkGnd;

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);		
}

void CMainFrame::OnFillallbackdropSouthdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
   for (j=0;j<levelData.area_width;j++)
      levelData.area[i][j].southBG = currBkGnd;

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);			
}

void CMainFrame::OnFillallbackdropWestdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
   for (j=0;j<levelData.area_width;j++)
      levelData.area[i][j].westBG = currBkGnd;

  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);		
}

void CMainFrame::OnUpdateFillallbackdropAlldir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );	
}

void CMainFrame::OnUpdateFillallbackdropWestdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );	
}

void CMainFrame::OnUpdateFillallbackdropSouthdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );	
}

void CMainFrame::OnUpdateFillallbackdropNorthdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );	
}

void CMainFrame::OnUpdateFillallbackdropEastdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );	
}

void CMainFrame::OnFillunusedbackdropAlldir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
   for (j=0;j<levelData.area_width;j++)
   {
      if (levelData.area[i][j].northBG == 0)
        levelData.area[i][j].northBG = (BYTE)currBkGnd;
      if (levelData.area[i][j].eastBG == 0)
        levelData.area[i][j].eastBG = (BYTE)currBkGnd;
      if (levelData.area[i][j].southBG == 0)
        levelData.area[i][j].southBG = (BYTE)currBkGnd;
      if (levelData.area[i][j].westBG == 0)
        levelData.area[i][j].westBG = (BYTE)currBkGnd;
   }
  }
  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);
}

void CMainFrame::OnUpdateFillunusedbackdropAlldir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );		
}

void CMainFrame::OnFillunusedbackdropEastdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
    for (j=0;j<levelData.area_width;j++)
    {
      if (levelData.area[i][j].eastBG == 0)
        levelData.area[i][j].eastBG = (BYTE)currBkGnd;
    }
  }
  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
}

void CMainFrame::OnUpdateFillunusedbackdropEastdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );		
}

void CMainFrame::OnFillunusedbackdropNorthdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
    for (j=0;j<levelData.area_width;j++)
    {
      if (levelData.area[i][j].northBG == 0)
        levelData.area[i][j].northBG = (BYTE)currBkGnd;
    }
  }
  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
}

void CMainFrame::OnUpdateFillunusedbackdropNorthdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );		
}

void CMainFrame::OnFillunusedbackdropSouthdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
    for (j=0;j<levelData.area_width;j++)
    {
      if (levelData.area[i][j].southBG == 0)
        levelData.area[i][j].southBG = (BYTE)currBkGnd;
    }
  }
  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);		
}

void CMainFrame::OnUpdateFillunusedbackdropSouthdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );		
}

void CMainFrame::OnFillunusedbackdropWestdir() 
{
  int i,j;
  for (i=0;i<levelData.area_height;i++)
  {
    for (j=0;j<levelData.area_width;j++)
    {
      if (levelData.area[i][j].westBG == 0)
        levelData.area[i][j].westBG = (BYTE)currBkGnd;
    }
  }
  SET_MODIFIED;
  if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
     ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
}

void CMainFrame::OnUpdateFillunusedbackdropWestdir(CCmdUI* pCmdUI) 
{
  if (m_mapType == OVERLAND_TYPE)
  {
    pCmdUI->Enable(FALSE);
    return;
  }

 	pCmdUI->Enable( (m_mode == BG_MODE) );		
}

void CMainFrame::OnAppHelpcontents() 
{

  CHelp::ShowContents(this);













}

void CMainFrame::OnGlobalViewartastransparent() 
{
  CScrollPicDlg dlg("", "", "", TransBufferDib);
  dlg.DoModal();
}

void CMainFrame::OnEditoroptions() 
{
  EditorOptionsData.m_LastPassWalls=PassThruWalls;
  EditorOptionsData.m_LastDoubleFillWall=DoubleFillWallSlot;
  EditorOptionsData.m_LastQuadFileBg=QuadFillBGSlot;
  EditorOptionsData.m_LastKwikKlik=m_KwikKlik;
  EditorOptionsData.m_LastBlockType=m_BLOCK_Type;
  EditorOptionsData.m_LastTileMap=m_TileMap;

  CEditorOptions dlg(EditorOptionsData);
  if (dlg.DoModal()==IDOK)
  {
    dlg.GetData(EditorOptionsData);

    PassThruWalls=EditorOptionsData.m_LastPassWalls;
    DoubleFillWallSlot=EditorOptionsData.m_LastDoubleFillWall;
    QuadFillBGSlot=EditorOptionsData.m_LastQuadFileBg;
    m_KwikKlik=EditorOptionsData.m_LastKwikKlik;
    m_BLOCK_Type=EditorOptionsData.m_LastBlockType;
    m_TileMap=EditorOptionsData.m_LastTileMap;

    if (((CUAFWinEdApp*)AfxGetApp())->m_pDoc != NULL)
       ((CUAFWinEdApp*)AfxGetApp())->m_pDoc->UpdateAllViews(NULL);	
  }
}


void CMainFrame::OnGameStats() 
{
  CDesignStatsDlg dlg;
  dlg.DoModal();	
}

void CMainFrame::OnViewjournal() 
{
  CJournalDataDlg dlg;
  dlg.DoModal();	
}

LRESULT CMainFrame::OnMsgCloseSearchDlg(WPARAM wp, LPARAM lp) 
{
  DestroySearchDlg();
  return 1;
}

LRESULT CMainFrame::OnDoScreenCap(WPARAM wp, LPARAM lp) 
{
  // user requested a screen capture

  CString path = rte.ScreenCapDir();



  path += "DCScreenCapture.bmp";
  DeleteFile(path);
  GraphicsMgr.DoScreenCapture(path);
  CString msg;
  msg.Format("Image saved as %s", path);
  MsgBoxInfo(msg, "Screen Capture"); 
  return 1;
}

void CMainFrame::OnAppScreencapture() 
{
  timerId = SetTimer(SCREEN_CAP_TIMER, 2000, NULL);  
}

void CMainFrame::OnTimer(UINT nIDEvent) 
{
	if (nIDEvent==SCREEN_CAP_TIMER)
  {
    KillTimer(timerId);
    PostMessage((UINT)ID_DOSCREENCAP, (WPARAM)0, (WPARAM)0);    
  }
  else
	  CFrameWnd::OnTimer(nIDEvent);
}

void CMainFrame::OnGlobalSettestparty() 
{
	CTestPartySelectDlg dlg;
  
  POSITION pos = PartyList.GetHeadPosition();
  while (pos != NULL)
    dlg.PartyList.AddTail(PartyList.GetNext(pos));

  if (dlg.DoModal() == IDOK)
  {
    PartyList.RemoveAll();
    pos = dlg.PartyList.GetHeadPosition();
    while (pos != NULL)
      PartyList.AddTail( dlg.PartyList.GetNext(pos) );
  }
}

void CMainFrame::OnGlobalTestsaveddesignViewerrorlog() 
{
  CString path;

  path = rte.LogDir() + "UafErr_Engine.txt";



  
  ShellExecute(this->m_hWnd, 
              "open",
              path, 
              NULL, NULL, SW_SHOW);			
}

void CMainFrame::OnGameErrorlog() 
{
  CString path;

  path = rte.LogDir() + "UafErr_Edit.txt";



  
  ShellExecute(this->m_hWnd, 
    "open",
    path, 
    NULL, NULL, SW_SHOW);	
}

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
