// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <commctrl.h>
#include <commdlg.h>
#include <charconv>
#include <cmath>
#include <limits>
#include <string>
#include <vector>
#include <type_traits>

class CCmdUI {
  HMENU menu_ = nullptr;
  HWND toolbar_ = nullptr;
public:
  UINT m_nID;
  CCmdUI(HMENU menu, UINT id) : menu_(menu), m_nID(id) {}
  CCmdUI(HWND toolbar, UINT id) : toolbar_(toolbar), m_nID(id) {}
  void Enable(BOOL enable=TRUE) {
    if (toolbar_) {
      if (!!::SendMessage(toolbar_,TB_ISBUTTONENABLED,m_nID,0)!=!!enable)
        ::SendMessage(toolbar_,TB_ENABLEBUTTON,m_nID,MAKELONG(!!enable,0));
    } else ::EnableMenuItem(menu_,m_nID,MF_BYCOMMAND|(enable?MF_ENABLED:MF_GRAYED));
  }
  void SetCheck(int check) {
    if (toolbar_) {
      if (!!::SendMessage(toolbar_,TB_ISBUTTONCHECKED,m_nID,0)!=!!check)
        ::SendMessage(toolbar_,TB_CHECKBUTTON,m_nID,MAKELONG(!!check,0));
    } else ::CheckMenuItem(menu_,m_nID,MF_BYCOMMAND|(check?MF_CHECKED:MF_UNCHECKED));
  }
  void SetRadio(BOOL selected) {
    if (toolbar_) { SetCheck(selected); return; }
    MENUITEMINFOA item{sizeof(item)};
    item.fMask=MIIM_FTYPE|MIIM_STATE;
    if (::GetMenuItemInfoA(menu_,m_nID,FALSE,&item)) {
      item.fType |= MFT_RADIOCHECK;
      if(selected) item.fState|=MFS_CHECKED; else item.fState&=~MFS_CHECKED;
      ::SetMenuItemInfoA(menu_,m_nID,FALSE,&item);
    }
  }
  void SetText(const char* text) {
    if(toolbar_) {
      TBBUTTONINFOA item{sizeof(item)};
      item.dwMask=TBIF_TEXT;item.pszText=const_cast<char*>(text);
      ::SendMessageA(toolbar_,TB_SETBUTTONINFOA,m_nID,reinterpret_cast<LPARAM>(&item));
    } else {
      MENUITEMINFOA item{sizeof(item)};
      item.fMask=MIIM_STRING;item.dwTypeData=const_cast<char*>(text);
      ::SetMenuItemInfoA(menu_,m_nID,FALSE,&item);
    }
  }
};
class CButton: public CWnd { public:
  int GetCheck() const {return int(SendMessage(BM_GETCHECK));}
  void SetCheck(int n){SendMessage(BM_SETCHECK,n);}
  HICON SetIcon(HICON h){return reinterpret_cast<HICON>(SendMessage(BM_SETIMAGE,IMAGE_ICON,reinterpret_cast<LPARAM>(h)));}
};
class CStatic : public CWnd {};
class CEdit:public CWnd { public:
  void SetLimitText(UINT n){SendMessage(EM_SETLIMITTEXT,n);}
  void SetSel(int a,int b,BOOL scroll=FALSE){SendMessage(EM_SETSEL,a,b);if(scroll)SendMessage(EM_SCROLLCARET);}
  void Copy(){SendMessage(WM_COPY);} void Paste(){SendMessage(WM_PASTE);}
};
class CComboBox:public CWnd {public:
  int AddString(const char* s){return int(SendMessage(CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s)));}
  int FindStringExact(int start,const char* s){return int(SendMessage(CB_FINDSTRINGEXACT,start,reinterpret_cast<LPARAM>(s)));}
  int GetCount() const {return int(SendMessage(CB_GETCOUNT));}
  int GetCurSel() const {return int(SendMessage(CB_GETCURSEL));}
  int SetCurSel(int n){return int(SendMessage(CB_SETCURSEL,n));}
  DWORD_PTR GetItemData(int n) const {return SendMessage(CB_GETITEMDATA,n);}
  int SetItemData(int n,DWORD_PTR v){return int(SendMessage(CB_SETITEMDATA,n,v));}
  int GetLBText(int n,char* text) const {return int(SendMessage(CB_GETLBTEXT,n,reinterpret_cast<LPARAM>(text)));}
  void GetLBText(int n,CString& text) const;
  void ResetContent(){SendMessage(CB_RESETCONTENT);}
  void ShowDropDown(BOOL b=TRUE){SendMessage(CB_SHOWDROPDOWN,b);}
};
class CListBox:public CWnd {public:
  int AddString(const char* s){return int(SendMessage(LB_ADDSTRING,0,reinterpret_cast<LPARAM>(s)));}
  int InsertString(int n,const char* s){return int(SendMessage(LB_INSERTSTRING,n,reinterpret_cast<LPARAM>(s)));}
  int DeleteString(int n){return int(SendMessage(LB_DELETESTRING,n));}
  int GetCount() const {return int(SendMessage(LB_GETCOUNT));}
  int GetCurSel() const {return int(SendMessage(LB_GETCURSEL));}
  int SetCurSel(int n){return int(SendMessage(LB_SETCURSEL,n));}
  int GetText(int n,char* s) const{return int(SendMessage(LB_GETTEXT,n,reinterpret_cast<LPARAM>(s)));}
  void GetText(int n,CString& s) const;
  DWORD_PTR GetItemData(int n) const {return SendMessage(LB_GETITEMDATA,n);}
  int SetItemData(int n,DWORD_PTR v){return int(SendMessage(LB_SETITEMDATA,n,v));}
  void SetHorizontalExtent(int n){SendMessage(LB_SETHORIZONTALEXTENT,n);}
  void ResetContent(){SendMessage(LB_RESETCONTENT);}
};
class CSpinButtonCtrl : public CWnd {public:
  int GetPos() const {return int(SendMessage(UDM_GETPOS32));}
  int SetPos(int n){return int(SendMessage(UDM_SETPOS32,0,n));}
  void SetRange(int a,int b){SendMessage(UDM_SETRANGE32,a,b);}
  BOOL SetAccel(int count,UDACCEL* p){return BOOL(SendMessage(UDM_SETACCEL,count,reinterpret_cast<LPARAM>(p)));}
};
class CScrollBar:public CWnd {public:
  void SetScrollInfo(SCROLLINFO* si,BOOL redraw=TRUE){::SetScrollInfo(m_hWnd,SB_CTL,si,redraw);}
  int SetScrollPos(int n,BOOL redraw=TRUE){return ::SetScrollPos(m_hWnd,SB_CTL,n,redraw);}
  int GetScrollPos() const {return ::GetScrollPos(m_hWnd,SB_CTL);}
  void ShowScrollBar(BOOL b=TRUE){::ShowScrollBar(m_hWnd,SB_CTL,b);}
};
class CTabCtrl:public CWnd {public:
  void DeleteAllItems(){TabCtrl_DeleteAllItems(m_hWnd);}
  int GetCurFocus() const{return TabCtrl_GetCurFocus(m_hWnd);}
  void SetCurFocus(int i){TabCtrl_SetCurFocus(m_hWnd,i);}
  int InsertItem(int n,const char* text){TCITEMA item{};item.mask=TCIF_TEXT;item.pszText=const_cast<char*>(text);return TabCtrl_InsertItem(m_hWnd,n,&item);}
  int InsertItem(int n,const TCITEM* item){return TabCtrl_InsertItem(m_hWnd,n,item);}
};
class CImageList {public:
  HIMAGELIST m_hImageList=nullptr; ~CImageList(){if(m_hImageList)::ImageList_Destroy(m_hImageList);}
  BOOL Create(int x,int y,UINT flags,int n,int grow){m_hImageList=::ImageList_Create(x,y,flags,n,grow);return m_hImageList!=nullptr;}
  int Add(CBitmap* bitmap,COLORREF mask){return ::ImageList_AddMasked(m_hImageList,bitmap->m_hObject,mask);}
  int Add(HICON icon){return ImageList_AddIcon(m_hImageList,icon);}
  operator HIMAGELIST() const {return m_hImageList;}
};
class CHeaderCtrl:public CWnd {public: int GetItemCount() const{return Header_GetItemCount(m_hWnd);}};
class CListCtrl:public CWnd {
  CHeaderCtrl header_;
public:
  int GetItemCount() const{return ListView_GetItemCount(m_hWnd);}
  int GetSelectedCount() const{return ListView_GetSelectedCount(m_hWnd);}
  int GetNextItem(int i,int mask) const{return ListView_GetNextItem(m_hWnd,i,mask);}
  POSITION GetFirstSelectedItemPosition() const{return reinterpret_cast<POSITION>(INT_PTR(GetNextItem(-1,LVNI_SELECTED)+1));}
  int GetNextSelectedItem(POSITION& pos) const{int i=int(reinterpret_cast<INT_PTR>(pos))-1;pos=reinterpret_cast<POSITION>(INT_PTR(GetNextItem(i,LVNI_SELECTED)+1));return i;}
  DWORD GetExtendedStyle() const{return ListView_GetExtendedListViewStyle(m_hWnd);}
  DWORD SetExtendedStyle(DWORD x){return DWORD(SendMessage(LVM_SETEXTENDEDLISTVIEWSTYLE,0,x));}
  void SetStyle(DWORD s){::SetWindowLongPtrA(m_hWnd,GWL_STYLE,s);}
  BOOL SetColumnWidth(int n,int x){return ListView_SetColumnWidth(m_hWnd,n,x);}
  int GetColumnWidth(int n) const{return ListView_GetColumnWidth(m_hWnd,n);}
  CHeaderCtrl* GetHeaderCtrl(){header_.m_hWnd=ListView_GetHeader(m_hWnd);return &header_;}
  int InsertColumn(int n,const LVCOLUMN* c){return ListView_InsertColumn(m_hWnd,n,c);}
  int InsertColumn(int n,const char* text,int format=LVCFMT_LEFT,int width=-1,int sub=-1);
  BOOL DeleteColumn(int n){return ListView_DeleteColumn(m_hWnd,n);}
  int InsertItem(const LVITEM* item){return ListView_InsertItem(m_hWnd,item);}
  int InsertItem(int n,const char* text,int image=-1);
  int InsertItem(UINT mask,int n,const char* text,UINT state,UINT stateMask,int img,LPARAM data);
  BOOL DeleteItem(int n){return ListView_DeleteItem(m_hWnd,n);}
  BOOL DeleteAllItems(){return ListView_DeleteAllItems(m_hWnd);}
  BOOL SetItemState(int n,UINT s,UINT mask){LVITEM item{};item.state=s;item.stateMask=mask;return BOOL(SendMessage(LVM_SETITEMSTATE,n,reinterpret_cast<LPARAM>(&item)));}
  BOOL SetItemData(int n,DWORD_PTR v){LVITEM item{};item.mask=LVIF_PARAM;item.iItem=n;item.lParam=v;return ListView_SetItem(m_hWnd,&item);}
  DWORD_PTR GetItemData(int n) const {LVITEM item{};item.mask=LVIF_PARAM;item.iItem=n;return ListView_GetItem(m_hWnd,&item)?item.lParam:0;}
  BOOL SetItemText(int n,int sub,const char* text){LVITEM item{};item.iSubItem=sub;item.pszText=const_cast<char*>(text);return BOOL(SendMessage(LVM_SETITEMTEXT,n,reinterpret_cast<LPARAM>(&item)));}
  CString GetItemText(int n,int sub) const;
  int GetItemText(int n,int sub,char* buffer,int capacity) const{
    LVITEMA item{};item.iSubItem=sub;item.pszText=buffer;item.cchTextMax=capacity;
    return int(SendMessage(LVM_GETITEMTEXTA,n,reinterpret_cast<LPARAM>(&item)));
  }
  BOOL SetCheck(int n,BOOL b=TRUE){return SetItemState(n,INDEXTOSTATEIMAGEMASK(b?2:1),LVIS_STATEIMAGEMASK);}
  BOOL GetCheck(int n) const {return ListView_GetCheckState(m_hWnd,n)==1;}
  BOOL EnsureVisible(int n,BOOL partial=FALSE){return ListView_EnsureVisible(m_hWnd,n,partial);}
  void SelectItem(int index, bool center=false);
};
class CTreeCtrl : public CWnd {
public:
  BOOL DeleteAllItems(){return TreeView_DeleteAllItems(m_hWnd);}
  BOOL EnsureVisible(HTREEITEM i){return TreeView_EnsureVisible(m_hWnd,i);}
  BOOL Expand(HTREEITEM i,UINT how){return TreeView_Expand(m_hWnd,i,how);}
  HTREEITEM GetNextItem(HTREEITEM i,UINT how) const{return TreeView_GetNextItem(m_hWnd,i,how);}
  HTREEITEM GetChildItem(HTREEITEM i) const{return TreeView_GetChild(m_hWnd,i);}
  HTREEITEM GetNextSiblingItem(HTREEITEM i) const{return TreeView_GetNextSibling(m_hWnd,i);}
  HTREEITEM GetParentItem(HTREEITEM i) const{return TreeView_GetParent(m_hWnd,i);}
  HTREEITEM GetRootItem() const{return TreeView_GetRoot(m_hWnd);}
  HTREEITEM GetSelectedItem() const{return TreeView_GetSelection(m_hWnd);}
  HTREEITEM InsertItem(const TVINSERTSTRUCT* t){return TreeView_InsertItem(m_hWnd,t);}
  BOOL Select(HTREEITEM i,UINT how){return TreeView_Select(m_hWnd,i,how);}
  DWORD_PTR GetItemData(HTREEITEM i) const {TVITEM v{};v.hItem=i;v.mask=TVIF_PARAM;return TreeView_GetItem(m_hWnd,&v)?v.lParam:0;}
  BOOL SetItemData(HTREEITEM i,DWORD_PTR data){TVITEM v{};v.hItem=i;v.mask=TVIF_PARAM;v.lParam=data;return TreeView_SetItem(m_hWnd,&v);}
  CString GetItemText(HTREEITEM i) const;
  BOOL SetItemText(HTREEITEM i,const char* s){TVITEM v{};v.hItem=i;v.mask=TVIF_TEXT;v.pszText=const_cast<char*>(s);return TreeView_SetItem(m_hWnd,&v);}
  BOOL ItemHasChildren(HTREEITEM i) const{return GetChildItem(i)!=nullptr;}
};

inline void DDX_Control(CDataExchange* d,int id,CWnd& wnd){
  HWND item=::GetDlgItem(d->window,id);
  if(!item || (wnd.m_hWnd!=item && !wnd.SubclassWindow(item)))d->Fail();
}
void DDX_Radio(CDataExchange*,int,int&);
void DDV_MaxChars(CDataExchange*,const CString&,int);
void EditorValidationError(CDataExchange*,const char*);
template<class T,std::enable_if_t<std::is_arithmetic_v<T>,int> = 0>
void DDX_Text(CDataExchange* d,int id,T& val){
  HWND item=d->PrepareEditCtrl(id);
  if(!d->m_bSaveAndValidate){
    CString text;
    if constexpr(std::is_floating_point_v<T>)text.Format("%.*g",std::numeric_limits<T>::digits10,double(val));
    else if constexpr(std::is_signed_v<T>)text.Format("%lld",static_cast<long long>(val));
    else text.Format("%llu",static_cast<unsigned long long>(val));
    ::SetWindowTextA(item,text);return;
  }
  CString str;DDX_Text(d,id,str);str.TrimLeft();str.TrimRight();
  std::string_view bytes(str.GetString(),str.GetLength());
  if(!bytes.empty() && bytes.front()=='+')bytes.remove_prefix(1);
  T out{}; auto parsed=std::from_chars(bytes.data(),bytes.data()+bytes.size(),out);
  if(bytes.empty() || parsed.ec!=std::errc{} || parsed.ptr!=bytes.data()+bytes.size())
    EditorValidationError(d,std::is_integral_v<T>?"Enter a whole number.":"Enter a number.");
  val=out;
}
template<class T,class A,class B> void DDV_MinMaxInt(CDataExchange* d,T v,A lo,B hi){
  if(d->m_bSaveAndValidate && (v<lo || v>hi)){
    CString msg;msg.Format("Enter a value between %lld and %lld.",(long long)lo,(long long)hi);EditorValidationError(d,msg);
  }
}
template<class T,class A,class B> void DDV_MinMaxUInt(CDataExchange* d,T v,A lo,B hi){DDV_MinMaxInt(d,v,lo,hi);}

class CMFCDynamicLayout {
public:
  struct Ratio { int x,y; };
  static Ratio MoveHorizontalAndVertical(int x,int y){return {x,y};}
  static Ratio SizeHorizontalAndVertical(int x,int y){return {x,y};}
  void Create(CWnd* parent);
  void SetMinSize(SIZE size){minimum_=size;}
  void AddItem(HWND child,Ratio move,Ratio size);
  void Apply();
private:
  HWND parent_=nullptr; SIZE base_{},minimum_{};
  struct Entry{HWND item;RECT rect;Ratio move,size;};std::vector<Entry> entries_;
};
HWND EditorDialogOwner(CWnd* preferred);
class CFileDialog:public CDialog {
  std::vector<char> file_,filter_;
  static UINT_PTR CALLBACK FileHook(HWND,UINT,WPARAM,LPARAM);
  BOOL open_;
public:
  OPENFILENAMEA m_ofn{};
  CFileDialog(BOOL open,const char* ext=nullptr,const char* filename=nullptr,DWORD flags=OFN_HIDEREADONLY|OFN_OVERWRITEPROMPT,const char* filter=nullptr,CWnd* parent=nullptr);
  INT_PTR DoModal() override;
  CString GetPathName() const;
  CString GetFileName() const;
  CString GetFileExt() const;
  virtual void OnFileNameChange(){}
};
class CFontDialog:public CDialog {
  LOGFONTA* target_;
public:
  CHOOSEFONTA m_cf{};
  CFontDialog(LOGFONTA* f,DWORD flags,CWnd* parent=nullptr):target_(f){m_cf.lStructSize=sizeof(m_cf);m_cf.hwndOwner=EditorDialogOwner(parent);m_cf.Flags=flags|CF_INITTOLOGFONTSTRUCT;m_cf.lpLogFont=f;}
  void GetCurrentFont(LOGFONTA* output) const {*output=*target_;}
  INT_PTR DoModal() override;
};
