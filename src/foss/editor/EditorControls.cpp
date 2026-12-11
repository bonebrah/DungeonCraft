// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "../compat/OpenPlatform.h"
#include <dlgs.h>
#include <algorithm>
#include <memory>
#include <unordered_map>
#include <vector>

namespace {
struct ValidationFailed {};
thread_local CDialog* activeModal=nullptr;

// DialogBox has its own message loop. Give the active authoring dialog the same
// chance to consume a key that the frame gives the modeless map workspace.
LRESULT CALLBACK modalKeyFilter(int code, WPARAM wp, LPARAM lp) {
  if (code == MSGF_DIALOGBOX && activeModal && activeModal->m_hWnd) {
    auto* message = reinterpret_cast<MSG*>(lp);
    if (message->message >= WM_KEYFIRST && message->message <= WM_KEYLAST &&
        (message->hwnd == activeModal->m_hWnd || ::IsChild(activeModal->m_hWnd, message->hwnd)) &&
        activeModal->PreTranslateMessage(message)) return 1;
  }
  return ::CallNextHookEx(nullptr, code, wp, lp);
}
// The project's DLGINIT records use the old resource message numbers for
// listbox and combobox strings. Records are packed and can start on odd bytes.
bool loadInitialChoices(HWND window,UINT id){
  HMODULE module=AfxGetResourceHandle();
  auto resource=::FindResourceA(module,MAKEINTRESOURCEA(id),MAKEINTRESOURCEA(240));
  if(!resource)return true;
  const auto* p=static_cast<const unsigned char*>(::LockResource(::LoadResource(module,resource)));
  size_t left=::SizeofResource(module,resource);
  while(p && left>=2){
    WORD child;memcpy(&child,p,2);
    if(child==0)return true;
    if(left<8)return false;
    WORD message;DWORD length;memcpy(&message,p+2,2);memcpy(&length,p+4,4);
    p+=8;left-=8;
    if(length==0 || length>left || p[length-1]!=0)return false;
    UINT add=message==0x403?CB_ADDSTRING:message==0x401?LB_ADDSTRING:0;
    if(!add || ::SendDlgItemMessageA(window,child,add,0,reinterpret_cast<LPARAM>(p))<0)return false;
    p+=length;left-=length;
  }
  return false;
}
constexpr char objectProperty[]="DungeonCraft.NativeControl";
thread_local std::unordered_map<HWND,std::unique_ptr<CWnd>> borrowed;
thread_local std::unordered_map<CDialog*,CMFCDynamicLayout> layouts;
std::unique_ptr<CWnd> nativeControl(HWND handle){
  char type[128]{};
  ::GetClassNameA(handle,type,sizeof(type));
  if(!lstrcmpiA(type,"Button"))return std::make_unique<CButton>();
  if(!lstrcmpiA(type,"ComboBox"))return std::make_unique<CComboBox>();
  if(!lstrcmpiA(type,"ListBox"))return std::make_unique<CListBox>();
  if(!lstrcmpiA(type,"Edit"))return std::make_unique<CEdit>();
  if(!lstrcmpiA(type,"Static"))return std::make_unique<CStatic>();
  if(!lstrcmpiA(type,"ScrollBar"))return std::make_unique<CScrollBar>();
  if(!lstrcmpiA(type,WC_LISTVIEWA))return std::make_unique<CListCtrl>();
  if(!lstrcmpiA(type,WC_TREEVIEWA))return std::make_unique<CTreeCtrl>();
  if(!lstrcmpiA(type,WC_TABCONTROLA))return std::make_unique<CTabCtrl>();
  if(!lstrcmpiA(type,UPDOWN_CLASSA))return std::make_unique<CSpinButtonCtrl>();
  return std::make_unique<CWnd>();
}
CString windowText(HWND window){
  const int length=::GetWindowTextLengthA(window);
  std::vector<char> buffer(length+1);
  const int count=::GetWindowTextA(window,buffer.data(),int(buffer.size()));
  return CString(buffer.data(),count);
}
LRESULT CALLBACK borrowedProcedure(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
  if(msg==WM_NCDESTROY){
    ::RemoveWindowSubclass(window,borrowedProcedure,id);
    borrowed.erase(window);
  }
  return ::DefSubclassProc(window,msg,wp,lp);
}
LRESULT CALLBACK controlProcedure(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
  CWnd* control=reinterpret_cast<CWnd*>(data);
  if(msg==WM_NCDESTROY){
    ::RemoveWindowSubclass(window,controlProcedure,id);::RemovePropA(window,objectProperty);
    control->m_hWnd=nullptr;
    return ::DefSubclassProc(window,msg,wp,lp);
  }
  return control->WindowProc(msg,wp,lp);
}
template<class Read>
CString itemText(Read read){
  std::vector<char> text(128);
  for(;;){
    const int n=read(text.data(),int(text.size()));
    if(n<0)return CString();
    if(size_t(n)+1<text.size())return CString(text.data(),n);
    if(text.size()>size_t(INT_MAX)/2)throw std::length_error("Control text exceeds native limit");
    text.resize(text.size()*2);
  }
}
}
CWnd CWnd::wndTop,CWnd::wndBottom,CWnd::wndTopMost,CWnd::wndNoTopMost;
CWnd::~CWnd(){
  if(m_hWnd && FromHandlePermanent(m_hWnd)==this){
    ::RemoveWindowSubclass(m_hWnd,controlProcedure,reinterpret_cast<UINT_PTR>(this));
    ::RemovePropA(m_hWnd,objectProperty);
  }
}
CWnd* CWnd::FromHandlePermanent(HWND window){return static_cast<CWnd*>(::GetPropA(window,objectProperty));}
CWnd* CWnd::FromHandle(HWND window){
  if(!window)return nullptr;
  if(auto* control=FromHandlePermanent(window))return control;
  auto& entry=borrowed[window];
  if(!entry){
    entry=nativeControl(window);entry->m_hWnd=window;
    ::SetWindowSubclass(window,borrowedProcedure,1,0);
  }
  return entry.get();
}
BOOL CWnd::SubclassWindow(HWND window){
  if(!window)return FALSE;
  if(FromHandlePermanent(window)==this)return TRUE;
  if(FromHandlePermanent(window))return FALSE;
  if(!::SetWindowSubclass(window,controlProcedure,reinterpret_cast<UINT_PTR>(this),reinterpret_cast<DWORD_PTR>(this)))return FALSE;
  ::SetPropA(window,objectProperty,this);m_hWnd=window;
  PreSubclassWindow();return TRUE;
}
BOOL CWnd::OnCommand(WPARAM wp,LPARAM lp){LRESULT result=0;return RouteMessage(WM_COMMAND,wp,lp,result);}
LRESULT CWnd::WindowProc(UINT msg,WPARAM wp,LPARAM lp){
  LRESULT result=0;
  if(msg==WM_COMMAND ? OnCommand(wp,lp) : RouteMessage(msg,wp,lp,result))return result;
  return ::DefSubclassProc(m_hWnd,msg,wp,lp);
}
HBRUSH CWnd::OnCtlColor(CDC*,CWnd*,UINT){return nullptr;}
BOOL CWnd::OnEraseBkgnd(CDC* dc){return BOOL(::DefSubclassProc(m_hWnd,WM_ERASEBKGND,reinterpret_cast<WPARAM>(dc->m_hDC),0));}
void CWnd::GetWindowText(CString& s) const{s=windowText(m_hWnd);}
void CWnd::GetDlgItemText(int id,CString& s) const{s=windowText(::GetDlgItem(m_hWnd,id));}
BOOL CWnd::ModifyStyle(DWORD remove,DWORD add,UINT flags){
  ::SetWindowLongPtrA(m_hWnd,GWL_STYLE,(GetStyle()&~remove)|add);
  return !flags || ::SetWindowPos(m_hWnd,nullptr,0,0,0,0,flags|SWP_NOZORDER|SWP_NOMOVE|SWP_NOSIZE);
}
BOOL CWnd::SetWindowPos(const CWnd* after,int x,int y,int w,int h,UINT flags){
  HWND z=after==&wndTopMost?HWND_TOPMOST:after==&wndNoTopMost?HWND_NOTOPMOST:after==&wndBottom?HWND_BOTTOM:after==&wndTop?HWND_TOP:after?after->m_hWnd:nullptr;
  return ::SetWindowPos(m_hWnd,z,x,y,w,h,flags);
}
void CWnd::CenterWindow(CWnd* parent){
  RECT area{},box{};
  HWND owner=parent?parent->m_hWnd: ::GetParent(m_hWnd);
  if(!owner || !::GetWindowRect(owner,&area))::SystemParametersInfoA(SPI_GETWORKAREA,0,&area,0);
  ::GetWindowRect(m_hWnd,&box);
  ::SetWindowPos(m_hWnd,nullptr,(area.left+area.right-box.right+box.left)/2,(area.top+area.bottom-box.bottom+box.top)/2,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
}
void CWnd::SetFont(CFont* font,BOOL redraw){SendMessage(WM_SETFONT,reinterpret_cast<WPARAM>(font?font->m_hObject:nullptr),redraw);}
CFont* CWnd::GetFont(){static thread_local CFont font; font.Borrow(reinterpret_cast<HFONT>(SendMessage(WM_GETFONT)));return &font;}
CDC* CWnd::GetDC(){HDC dc=::GetDC(m_hWnd);return dc?new CDC(dc):nullptr;}
int CWnd::ReleaseDC(CDC* dc){if(!dc)return 0;int result=::ReleaseDC(m_hWnd,dc->Detach());delete dc;return result;}

HWND EditorDialogOwner(CWnd* preferred){
  if(preferred && preferred->m_hWnd)return preferred->m_hWnd;
  if(activeModal && activeModal->m_hWnd)return activeModal->m_hWnd;
  HWND main=AfxGetMainWnd()->m_hWnd;
  HWND current=::GetActiveWindow();
  return current && ::IsWindowEnabled(current) ? current : main;
}
INT_PTR CDialog::DoModal(){
  HWND owner=EditorDialogOwner(parent_);
  struct Scope {
    CDialog* previous;
    HHOOK hook=nullptr;
    explicit Scope(CDialog* now):previous(activeModal){
      if (!previous) hook=::SetWindowsHookExA(WH_MSGFILTER,modalKeyFilter,nullptr,::GetCurrentThreadId());
      activeModal=now;
    }
    ~Scope(){
      activeModal=previous;
      if (hook) ::UnhookWindowsHookEx(hook);
    }
  } scope(this);
  modeless_=false;
  return ::DialogBoxParamA(AfxGetResourceHandle(),MAKEINTRESOURCEA(resource_),owner,DialogEntry,reinterpret_cast<LPARAM>(this));
}
BOOL CDialog::Create(UINT id,CWnd* owner){
  modeless_=true;resource_=id;
  return ::CreateDialogParamA(AfxGetResourceHandle(),MAKEINTRESOURCEA(id),owner?owner->m_hWnd:parent_?parent_->m_hWnd:AfxGetMainWnd()->m_hWnd,DialogEntry,reinterpret_cast<LPARAM>(this))!=nullptr;
}
void CDialog::EndDialog(int status){if(modeless_)DestroyWindow();else ::EndDialog(m_hWnd,status);}
void CDialog::OnOK(){if(UpdateData(TRUE))EndDialog(IDOK);}
void CDialog::OnCancel(){EndDialog(IDCANCEL);}
BOOL CDialog::UpdateData(BOOL save){CDataExchange data{m_hWnd,save};try{DoDataExchange(&data);return TRUE;}catch(const ValidationFailed&){return FALSE;}}
void CDialog::EnableDynamicLayout(BOOL enable){if(enable)layouts.try_emplace(this);else layouts.erase(this);}
CMFCDynamicLayout* CDialog::GetDynamicLayout(){return &layouts[this];}
INT_PTR CALLBACK CDialog::DialogEntry(HWND window,UINT msg,WPARAM wp,LPARAM lp){
  auto* self=reinterpret_cast<CDialog*>(::GetWindowLongPtrA(window,DWLP_USER));
  if(msg==WM_INITDIALOG){
    self=reinterpret_cast<CDialog*>(lp); self->m_hWnd=window;
    ::SetWindowLongPtrA(window,DWLP_USER,reinterpret_cast<LONG_PTR>(self));
    ::SetPropA(window,objectProperty,self);
    if(!loadInitialChoices(window,self->resource_)){
      ::MessageBoxA(window,"The editor could not load the initial choices for this dialog.","Dungeon Craft",MB_ICONERROR);
      self->EndDialog(IDCANCEL);return FALSE;
    }
    return self->OnInitDialog();
  }
  if(!self)return FALSE;
  if(msg==WM_NCDESTROY){
    ::SetWindowLongPtrA(window,DWLP_USER,0);::RemovePropA(window,objectProperty);
    layouts.erase(self);self->m_hWnd=nullptr;self->PostNcDestroy();return FALSE;
  }
  return self->WindowProc(msg,wp,lp);
}
LRESULT CDialog::WindowProc(UINT msg,WPARAM wp,LPARAM lp){
  LRESULT result=0;
  if(msg==WM_SIZE){auto it=layouts.find(this);if(it!=layouts.end())it->second.Apply();}
  if(msg==WM_NOTIFY && lp){
    auto* header=reinterpret_cast<NMHDR*>(lp);
    if(auto* child=FromHandlePermanent(header->hwndFrom);child && child->ReflectNotify(header,result)){
      ::SetWindowLongPtrA(m_hWnd,DWLP_MSGRESULT,result);return TRUE;
    }
  }
  if(msg==WM_CLOSE){OnCancel();return TRUE;}
  if(msg==WM_COMMAND){
    if(OnCommand(wp,lp))return TRUE;
    if(LOWORD(wp)==IDOK){OnOK();return TRUE;}
    if(LOWORD(wp)==IDCANCEL){OnCancel();return TRUE;}
    return FALSE;
  }
  if(!RouteMessage(msg,wp,lp,result))return FALSE;
  if(msg>=WM_CTLCOLORMSGBOX && msg<=WM_CTLCOLORSTATIC)return result;
  if(m_hWnd)::SetWindowLongPtrA(m_hWnd,DWLP_MSGRESULT,result);
  return TRUE;
}

void CDataExchange::Fail(){if(lastControl){::SetFocus(lastControl);::SendMessageA(lastControl,EM_SETSEL,0,-1);}throw ValidationFailed{};}
void EditorValidationError(CDataExchange* d,const char* message){::MessageBoxA(d->window,message,"Dungeon Craft",MB_OK|MB_ICONEXCLAMATION);d->Fail();}
void DDV_MaxChars(CDataExchange* d,const CString& s,int max){
  if(d->m_bSaveAndValidate && s.GetLength()>max)EditorValidationError(d,"The text is too long.");
  if(!d->m_bSaveAndValidate && d->lastControl)::SendMessageA(d->lastControl,EM_SETLIMITTEXT,max,0);
}
void DDX_Radio(CDataExchange* d,int id,int& value){
  HWND item=::GetDlgItem(d->window,id);if(!item)d->Fail();
  if(d->m_bSaveAndValidate)value=-1;
  int index=0;
  do {
    int type=int(::GetWindowLongPtrA(item,GWL_STYLE))&BS_TYPEMASK;
    if(type==BS_RADIOBUTTON || type==BS_AUTORADIOBUTTON){
      if(d->m_bSaveAndValidate){if(::SendMessageA(item,BM_GETCHECK,0,0)==BST_CHECKED)value=index;}
      else ::SendMessageA(item,BM_SETCHECK,value==index?BST_CHECKED:BST_UNCHECKED,0);
      ++index;
    }
    item=::GetWindow(item,GW_HWNDNEXT);
  }while(item && !(::GetWindowLongPtrA(item,GWL_STYLE)&WS_GROUP));
}
void CComboBox::GetLBText(int i,CString& out)const{
  int n=int(SendMessage(CB_GETLBTEXTLEN,i)); if(n<0){out.Empty();return;}GetLBText(i,out.GetBuffer(n));out.ReleaseBuffer();
}
void CListBox::GetText(int i,CString& out)const{
  int n=int(SendMessage(LB_GETTEXTLEN,i)); if(n<0){out.Empty();return;}GetText(i,out.GetBuffer(n));out.ReleaseBuffer();
}
void CListCtrl::SelectItem(int index, bool center) {
  const int count=GetItemCount();
  if(index<0 || index>=count)return;
  if(center){
    RECT bounds{};
    const int page=ListView_GetCountPerPage(m_hWnd);
    if(page>0 && ListView_GetItemRect(m_hWnd,index,&bounds,LVIR_BOUNDS)){
      const int top=std::clamp(index-page/2,0,(std::max)(0,count-page));
      const int pixels=(top-ListView_GetTopIndex(m_hWnd))*(bounds.bottom-bounds.top);
      ListView_Scroll(m_hWnd,0,pixels);
    }
  }
  SetItemState(index,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  ListView_SetSelectionMark(m_hWnd,index);
  EnsureVisible(index);
}
int CListCtrl::InsertColumn(int n,const char* text,int align,int width,int sub){
  LVCOLUMNA c{};c.mask=LVCF_TEXT|LVCF_FMT;c.fmt=align;c.pszText=const_cast<char*>(text);
  if(width>=0){c.mask|=LVCF_WIDTH;c.cx=width;}if(sub>=0){c.mask|=LVCF_SUBITEM;c.iSubItem=sub;}return InsertColumn(n,&c);
}
int CListCtrl::InsertItem(int n,const char* text,int img){return InsertItem(LVIF_TEXT|(img<0?0:LVIF_IMAGE),n,text,0,0,img,0);}
int CListCtrl::InsertItem(UINT mask,int n,const char* text,UINT state,UINT stateMask,int img,LPARAM data){
  LVITEMA v{};v.mask=mask;v.iItem=n;v.pszText=const_cast<char*>(text);v.state=state;v.stateMask=stateMask;v.iImage=img;v.lParam=data;return InsertItem(&v);
}
CString CListCtrl::GetItemText(int n,int sub)const{return itemText([&](char* s,int cap){LVITEMA v{};v.iSubItem=sub;v.pszText=s;v.cchTextMax=cap;return int(SendMessage(LVM_GETITEMTEXTA,n,reinterpret_cast<LPARAM>(&v)));});}
CString CTreeCtrl::GetItemText(HTREEITEM i)const{return itemText([&](char* s,int cap){TVITEMA v{};v.mask=TVIF_TEXT;v.hItem=i;v.pszText=s;v.cchTextMax=cap;return TreeView_GetItem(m_hWnd,&v)?int(strlen(s)):-1;});}
void CMFCDynamicLayout::Create(CWnd* parent){parent_=parent->m_hWnd;RECT r{};::GetClientRect(parent_,&r);base_={r.right,r.bottom};entries_.clear();}
void CMFCDynamicLayout::AddItem(HWND child,Ratio move,Ratio size){RECT r{};::GetWindowRect(child,&r);::MapWindowPoints(nullptr,parent_,reinterpret_cast<POINT*>(&r),2);entries_.push_back({child,r,move,size});}
void CMFCDynamicLayout::Apply(){
  RECT r{};::GetClientRect(parent_,&r);int dx=(std::max)(r.right,minimum_.cx)-base_.cx,dy=(std::max)(r.bottom,minimum_.cy)-base_.cy;
  for(auto& e:entries_)::SetWindowPos(e.item,nullptr,e.rect.left+MulDiv(dx,e.move.x,100),e.rect.top+MulDiv(dy,e.move.y,100),
    e.rect.right-e.rect.left+MulDiv(dx,e.size.x,100),e.rect.bottom-e.rect.top+MulDiv(dy,e.size.y,100),SWP_NOACTIVATE|SWP_NOZORDER);
}

CFileDialog::CFileDialog(BOOL open,const char* ext,const char* filename,DWORD flags,const char* filter,CWnd* parent)
 :CDialog(0,parent),file_(32768),open_(open){
  m_ofn.lStructSize=sizeof(m_ofn);m_ofn.hwndOwner=EditorDialogOwner(parent);
  m_ofn.hInstance=AfxGetResourceHandle();m_ofn.Flags=flags|OFN_EXPLORER|OFN_ENABLEHOOK;
  m_ofn.lpfnHook=FileHook;m_ofn.lCustData=reinterpret_cast<LPARAM>(this);
  m_ofn.lpstrFile=file_.data();m_ofn.nMaxFile=DWORD(file_.size());m_ofn.lpstrDefExt=ext;
  if(filename)lstrcpynA(file_.data(),filename,int(file_.size()));
  if(filter){for(const char* p=filter;*p;++p)filter_.push_back(*p=='|'?'\0':*p); filter_.push_back(0);filter_.push_back(0);m_ofn.lpstrFilter=filter_.data();}
}
INT_PTR CFileDialog::DoModal(){BOOL ok=open_?::GetOpenFileNameA(&m_ofn) : ::GetSaveFileNameA(&m_ofn);m_hWnd=nullptr;return ok?IDOK:IDCANCEL;}
UINT_PTR CALLBACK CFileDialog::FileHook(HWND h,UINT msg,WPARAM wp,LPARAM lp){
  auto* dlg=reinterpret_cast<CFileDialog*>(::GetWindowLongPtrA(h,DWLP_USER));
  if(msg==WM_INITDIALOG){auto* ofn=reinterpret_cast<OPENFILENAMEA*>(lp);dlg=reinterpret_cast<CFileDialog*>(ofn->lCustData);dlg->m_hWnd=h;::SetWindowLongPtrA(h,DWLP_USER,reinterpret_cast<LONG_PTR>(dlg));return dlg->OnInitDialog();}
  if(!dlg)return 0;
  if(msg==WM_NOTIFY && reinterpret_cast<OFNOTIFYA*>(lp)->hdr.code==CDN_SELCHANGE){dlg->OnFileNameChange();return 0;}
  if(msg==WM_COMMAND)return dlg->OnCommand(wp,lp);
  if(msg==WM_NCDESTROY){dlg->m_hWnd=nullptr;::SetWindowLongPtrA(h,DWLP_USER,0);}
  return 0;
}
CString CFileDialog::GetPathName()const{
  if(m_hWnd){std::vector<char> path(32768);if(::SendMessageA(::GetParent(m_hWnd),CDM_GETFILEPATH,path.size(),reinterpret_cast<LPARAM>(path.data()))>0)return path.data();}
  return file_.data();
}
CString CFileDialog::GetFileName()const{auto s=GetPathName();return ::PathFindFileNameA(s.GetString());}
CString CFileDialog::GetFileExt()const{auto s=GetPathName();auto* ext=::PathFindExtensionA(s.GetString());return *ext?ext+1:ext;}
INT_PTR CFontDialog::DoModal(){LOGFONTA local=*target_;m_cf.lpLogFont=&local;BOOL ok=::ChooseFontA(&m_cf);m_cf.lpLogFont=target_;if(ok)*target_=local;return ok?IDOK:IDCANCEL;}

BOOL CFont::CreatePointFont(int tenths,const char* face,CDC* context){
  HDC dc=context ? context->m_hDC : ::GetDC(nullptr);
  if(!dc)return FALSE;
  LOGFONTA font{};font.lfHeight=-MulDiv(tenths,::GetDeviceCaps(dc,LOGPIXELSY),720);
  font.lfCharSet=DEFAULT_CHARSET;lstrcpynA(font.lfFaceName,face,LF_FACESIZE);
  if(!context)::ReleaseDC(nullptr,dc);
  return CreateFontIndirect(&font);
}
