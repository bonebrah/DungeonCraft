// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cstdlib>
#include <vector>

struct CListSort { enum EDataType { dtNULL,dtINT,dtSTRING,dtDATETIME,dtDEC }; };
class CSortableListCtrl : public CListCtrl {
  struct Column { CListSort::EDataType type; bool sortable; };
  struct Row { CString text; DWORD_PTR item; int original; };
  std::vector<Column> columns_;
  int column_=0;
  bool ascending_=true,fullRow_;
  static int CALLBACK compare(LPARAM left,LPARAM right,LPARAM parameter){
    const auto& a=*reinterpret_cast<Row*>(left);const auto& b=*reinterpret_cast<Row*>(right);
    const auto& list=*reinterpret_cast<CSortableListCtrl*>(parameter);
    int order;
    auto kind=list.columns_[list.column_].type;
    if(kind==CListSort::dtINT || kind==CListSort::dtDEC){
      double x=std::strtod(a.text.GetString(),nullptr),y=std::strtod(b.text.GetString(),nullptr);
      order=x<y?-1:x>y?1:0;
    }else order=lstrcmpiA(a.text,b.text);
    if(!order)return a.original-b.original;
    return list.ascending_?order:-order;
  }
public:
  enum ESortDirection{sdASCENDING=true,sdDESCENDING=false};
  explicit CSortableListCtrl(bool fullRow=true):fullRow_(fullRow){}
  void PreSubclassWindow() override {if(fullRow_)SetExtendedStyle(GetExtendedStyle()|LVS_EX_FULLROWSELECT);}
  int InsertColumn(int n,const LVCOLUMN* info,CListSort::EDataType type=CListSort::dtSTRING,bool sortable=true,bool=true){
    int index=CListCtrl::InsertColumn(n,info);
    if(index>=0)columns_.insert(columns_.begin()+index,{type,sortable});
    return index;
  }
  int InsertColumn(int n,const char* s,int fmt=LVCFMT_LEFT,int width=-1,int sub=-1,CListSort::EDataType type=CListSort::dtSTRING,bool sortable=true,bool=true){
    int index=CListCtrl::InsertColumn(n,s,fmt,width,sub);
    if(index>=0)columns_.insert(columns_.begin()+index,{type,sortable});
    return index;
  }
  bool SetDefaultSortAttributes(int n,ESortDirection order){
    if(n<0 || size_t(n)>=columns_.size() || !columns_[n].sortable)return false;
    column_=n;ascending_=order==sdASCENDING;return true;
  }
  LRESULT Sort(WPARAM=0,LPARAM=0){
    if(column_<0 || size_t(column_)>=columns_.size() || !columns_[column_].sortable)return 0;
    std::vector<Row> rows;
    int count=GetItemCount();rows.reserve(count);
    for(int i=0;i<count;++i)rows.push_back({GetItemText(i,column_),GetItemData(i),i});
    for(int i=0;i<count;++i)SetItemData(i,reinterpret_cast<DWORD_PTR>(&rows[i]));
    BOOL sorted=ListView_SortItems(m_hWnd,compare,reinterpret_cast<LPARAM>(this));
    for(int i=0;i<count;++i)SetItemData(i,reinterpret_cast<Row*>(GetItemData(i))->item);
    HWND header=ListView_GetHeader(m_hWnd);
    for(int i=0;i<Header_GetItemCount(header);++i){
      HDITEMA h{};h.mask=HDI_FORMAT;
      if(Header_GetItem(header,i,&h)){
        h.fmt&=~(HDF_SORTUP|HDF_SORTDOWN);
        if(i==column_)h.fmt|=ascending_?HDF_SORTUP:HDF_SORTDOWN;
        Header_SetItem(header,i,&h);
      }
    }
    return sorted;
  }
  bool ReflectNotify(NMHDR* header,LRESULT& result) override{
    if(header->code!=LVN_COLUMNCLICK)return false;
    int column=reinterpret_cast<NMLISTVIEW*>(header)->iSubItem;
    if(SetDefaultSortAttributes(column,column==column_ && ascending_?sdDESCENDING:sdASCENDING))Sort();
    result=0;return true;
  }
};
