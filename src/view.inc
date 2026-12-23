 bool key(UINT k){
  if(k>=0x41&&k<=0x5a)return false;
  if(calibrating){if(k==VK_ESCAPE){closeRoom();invalidate();}return true;}
  keyboard=true;hover=-1;
  if(!menu&&k==VK_F2){openStage(effect);return true;}
  if(!menu&&rack&&k==VK_F3){showReference=!showReference;invalidate();return true;}
  if(!menu&&rack&&k==VK_ESCAPE&&input.empty()){showBasic(true);return true;}
  if(menu){
   if(k==VK_RETURN||k==VK_SPACE)changeLanguage(menuRow);
   else if(k==VK_ESCAPE)toggleMenu();
   else if(k==VK_UP||k==VK_DOWN||k==VK_TAB){menuRow=(menuRow+(k==VK_UP?2:1))%3;invalidate();}
   return true;
  }
#ifdef MICFLOW_STUDIO
  if(k==VK_PRIOR||k==VK_NEXT){
   if(rack)openStage((effect+(k==VK_NEXT?1:7))%8);
   else openStage(k==VK_NEXT?0:7);
   return true;
  }
#endif
  if(k==VK_ESCAPE){picking=false;finish();return true;}
  if(k==VK_TAB){
   finish();int step=GetKeyState(VK_SHIFT)&0x8000?-1:1;
#ifdef MICFLOW_STUDIO
   if(rack){rackTab(step);return true;}
   if(eqPage){
    int i=selected>=ToneBase?selected-ToneBase:ToneCount;
    int next=(i+ToneCount+1+step)%(ToneCount+1);selected=next==ToneCount?1:ToneBase+next;invalidate();return true;
   }
   if(basic){
    int ids[]={Count,178,186,193,203,2,9,177,184,191,7,0,5,10,1};
    for(int i=0;i<15;i++)if(ids[i]==selected){selected=ids[(i+15+step)%15];break;}
    invalidate();return true;
   }
#endif
   int order[]={rows[0],rows[1],rows[2],rows[3],rows[4],rows[5],0,5,9,1,11,12,15,page<0?7:idx(page),10,14};
   int len=page<0?16:14;
   if(page< -1){order[10]=177;order[11]=184;order[12]=191;order[13]=204;len=14;}
   for(int i=0;i<len;i++)if(order[i]==selected){selected=order[(i+step+len)%len];break;}
   invalidate();return true;
  }
  if(k==VK_LEFT||k==VK_RIGHT||k==VK_UP||k==VK_DOWN){
   finish();nudge(selected,k==VK_LEFT||k==VK_DOWN?-1:1);return true;
  }
  if(k==VK_BACK&&!input.empty()){input.pop_back();if(input==L"-")input.clear();invalidate();return true;}
  if(k==VK_RETURN||k==VK_SPACE){
   #ifdef MICFLOW_STUDIO
#ifndef MICFLOW_VST3
   if(selected==1&&routeState!=1){PostMessageW(GetParent(hwnd),WM_COMMAND,routeState==0?5:1,0);return true;}
#endif
#endif
   if(ctrl[selected].flag()||selected==15)flip(selected);
   else if(!input.empty()){
    wchar_t* end=nullptr;double v=wcstod(input.c_str(),&end);
    if(end!=input.c_str()&&!*end&&std::isfinite(v))write(selected,ctrl[selected].norm(v));
    input.clear();invalidate();
   }
   return true;
  }
  return false;
 }
 bool character(wchar_t ch){
  if(calibrating||menu||ctrl[selected].flag())return false;
  if(((ch>='0'&&ch<='9')||(ch=='-'&&input.empty())||(ch=='.'&&input.find('.')==std::wstring::npos))&&input.size()<8){
   // Knobs with an entirely negative range accept unsigned magnitudes.
   if(input.empty()&&ch!='-'&&ctrl[selected].reverse())input+=L'-';
   if(ch=='.'&&(input.empty()||input==L"-"))input+=L'0';
   input+=ch;keyboard=true;invalidate();return true;
  }
  return false;
 }
 void draw(HDC dest){
  RECT r{};GetClientRect(hwnd,&r);if(r.right<=0||r.bottom<=0)return;
  if(auto dc=textSurface.begin(dest,r.right,r.bottom)){
   paint(dc);
   BitBlt(dest,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
   return;
  }
  HDC tmp=CreateCompatibleDC(dest);HBITMAP pic=CreateCompatibleBitmap(dest,r.right,r.bottom);
  auto old=SelectObject(tmp,pic);paint(tmp);
  BitBlt(dest,0,0,r.right,r.bottom,tmp,0,0,SRCCOPY);
  SelectObject(tmp,old);DeleteObject(pic);DeleteDC(tmp);
 }
 static LRESULT CALLBACK windowProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
  auto* p=reinterpret_cast<Editor*>(GetWindowLongPtrW(w,GWLP_USERDATA));
  if(!p)return DefWindowProcW(w,m,wp,lp);
  return p->message(w,m,wp,lp);
 }
 LRESULT message(HWND w,UINT m,WPARAM wp,LPARAM lp){
  int x=int(GET_X_LPARAM(lp)/zoom),y=int(GET_Y_LPARAM(lp)/zoom);
  switch(m){
  case WM_GETDLGCODE:return DLGC_WANTALLKEYS;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);draw(dc);EndPaint(w,&ps);return 0;}
  case WM_PRINTCLIENT:draw((HDC)wp);return 0;
  case WM_TIMER:
   if(calibrating){take.drain(plugin->meter.local);take.pump();}
   if(!IsWindowVisible(w)||IsIconic(GetParent(w)))return 0;
   if(calibrating)invalidate();
   if(scope.update(plugin->monitor,historyMode))invalidate();
   for(int i=0;i<Count;i++)if(last[i]!=value(i)){invalidate();break;}return 0;
  case WM_MOUSEMOVE:{
   if(calibrating&&!menu){SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return 0;}
   if(drag>=0){turn(drag,x,y);return 0;}
   if(menu){int row=langHit(x,y);if(row>=0&&row!=menuRow){menuRow=row;invalidate();}return 0;}
   if(rack){
    int r=rackRow(x,y);
    if(r!=hotRow){hotRow=r;invalidate();}
   }
   int h=hit(x,y);
   if(h!=hover||(keyboard&&h>=0)){
    if(h>=0&&input.empty()){hover=h;keyboard=false;}
    else if(h<0&&y<577)hover=-1;
    invalidate();
   }
   TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
#ifdef MICFLOW_STUDIO
   if(modeHit(x,y)>=0||(rack&&(rackRow(x,y)>=0||rackHeader(x,y)>=0||rackLink(x,y)>=0||inside(x,y,742,319,147,32)))){SetCursor(LoadCursorW(nullptr,IDC_HAND));return 0;}
#endif
   SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW((h>=0||navHit(x,y)>=0||inside(x,y,291,85,140,28)||inside(x,y,784,85,88,28)||inside(x,y,37,85,181,28)||inside(x,y,711,18,45,38)||inside(x,y,743,basic?604:646,132,34))?32649:32512)));
   return 0;
  }
  case WM_MOUSELEAVE:hotRow=hover=-1;invalidate();return 0;
  case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
   int prev=shown();SetFocus(w);finish();keyboard=false;
   if(inside(x,y,711,18,45,38)){picking=false;toggleMenu();return 0;}
   if(menu){int row=langHit(x,y);if(row>=0)changeLanguage(row);else toggleMenu();return 0;}
   if(calibrating){if(m==WM_LBUTTONDBLCLK)return 0;if(!inside(x,y,26,77,860,231))closeRoom();else roomAction(x,y);invalidate();return 0;}
   #ifdef MICFLOW_STUDIO
   if(rack){
    int r=rackRow(x,y);
    int tab=rackHeader(x,y),link=rackLink(x,y);
    if(tab>=0){showReference=tab==1;hover=-1;invalidate();return 0;}
    if(link==2){toggleProfile();invalidate();return 0;}
    if(link==0){
#ifndef MICFLOW_VST3
     if(!routeState)PostMessageW(GetParent(w),WM_COMMAND,5,0);
     else{calibrating=true;invalidate();}
#else
     calibrating=true;invalidate();
#endif
     return 0;
    }
    if(r>=0){
     if(x<rowX(r)+357)openStage(r);
     else if(m==WM_LBUTTONDOWN){int p=stages[r].power;flip(p);hover=p;invalidate();}
     return 0;
    }
    if(inside(x,y,742,319,147,32)){compare(x>=816);return 0;}
    int h=rackHit(x,y);int slot=extraSlot(h);
    if(slot>=0){
     selected=hover=h;
     int left=146+slot*290;
     if(m==WM_LBUTTONDBLCLK)reset(h);
     else if(x>=left-5&&x<=left+78){
      if(!(GetKeyState(VK_SHIFT)&0x8000)&&std::abs(x-left-value(h)*73)>5)
       write(h,ctrl[h].norm(std::round(ctrl[h].plain((x-left)/73.)*10.)/10.));
      drag=h;grab(h,x,y);begin(h);SetCapture(w);
     }else keyboard=true;
     invalidate();return 0;
    }
   }
   if(!picking&&((!rack&&!routeState&&inside(x,y,26,77,860,231))||(routeState!=1&&inside(x,y,770,19,120,36)))){
#ifndef MICFLOW_VST3
    PostMessageW(GetParent(hwnd),WM_COMMAND,routeState==0?5:1,0);return 0;
#endif
   }
#endif
   if(!rack&&!picking&&!scope.paused&&inside(x,y,291,85,140,28)){
    calibrating=true;invalidate();return 0;
   }
#ifdef MICFLOW_STUDIO
   if(basic&&!rack&&inside(x,y,734,533,156,36)){compare(x>=812);return 0;}
   if(modeHit(x,y)>=0){if(modeHit(x,y)==3)openStage(effect);else showBasic(true);return 0;}
   if(eqPage&&!picking){
    int h=toneHit(x,y);
    if(h==ToneBase+9||h==ToneBase+10){
     selected=hover=h;invalidate();
     int left=130+351*(h-ToneBase-9);
     if(m==WM_LBUTTONDBLCLK){reset(h);return 0;}
     if(x>=left-7&&x<=left+153){
      if(!(GetKeyState(VK_SHIFT)&0x8000)&&std::abs(x-left-value(h)*146.)>7.)
       write(h,ctrl[h].norm(std::round(ctrl[h].plain((x-left)/146.)*10.)/10.));
      drag=h;grab(h,x,y);SetCapture(w);
     }else keyboard=true;
     return 0;
    }
   }
#endif
   if(picking){int p=menuHit(x,y);changePage(p<0?page:p==23?-1:p);return 0;}
   if(navHit(x,y)>=0){changePage(-navHit(x,y)-1);return 0;}
   if(!basic&&inside(x,y,124,319,192,32)){picking=true;invalidate();return 0;}
   if(!basic&&inside(x,y,22,319,96,32)){changePage(-1);return 0;}
   if(!basic&&inside(x,y,742,319,148,32)){compare(x>=816);return 0;}
   if(inside(x,y,37,85,181,28)){historyMode=x<127;scope.update(plugin->monitor,historyMode);invalidate();return 0;}
   if(inside(x,y,784,85,88,28)){if(scope.paused){scope.paused=false;scope.update(plugin->monitor,historyMode);}
    else{scope.update(plugin->monitor,historyMode,true);scope.paused=true;}invalidate();return 0;}
   if(inside(x,y,743,basic?604:646,132,34)){hover=-1;selected=prev;reset(selected);return 0;}
   int h=hit(x,y);if(h<0)return 0;selected=hover=h;invalidate();
   if(m==WM_LBUTTONDBLCLK){reset(h);return 0;}
   if(ctrl[h].flag()||h==15){flip(h);return 0;}
   if(y<482){drag=h;grab(h,x,y);begin(h);SetCapture(w);}
   else{keyboard=true;invalidate();}
   return 0;
  }
  case WM_MOUSEWHEEL:{
   POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&pt);
   int h=hit(int(pt.x/zoom),int(pt.y/zoom));
   if(!calibrating&&!menu&&h>=0&&!ctrl[h].flag()){
    static int residue=0,previous=-1;
    if(h!=previous){residue=0;previous=h;}
    residue+=GET_WHEEL_DELTA_WPARAM(wp);
    while(std::abs(residue)>=WHEEL_DELTA){int step=residue>0?1:-1;residue-=step*WHEEL_DELTA;selected=h;nudge(h,step);}
   }
   return 0;
  }
  case WM_LBUTTONUP:case WM_CAPTURECHANGED:case WM_CANCELMODE:finish();return 0;
  case WM_KILLFOCUS:picking=false;menu=false;keyboard=false;finish();return 0;
  case WM_KEYDOWN:if(key((UINT)wp))return 0;break;
  case WM_CHAR:character((wchar_t)wp);return 0;
  case WM_NCDESTROY:{
   leaveRoom();
   auto proc=original;KillTimer(w,1);SetWindowLongPtrW(w,GWLP_USERDATA,0);hwnd=nullptr;
   return CallWindowProcW(proc,w,m,wp,lp);
  }
  }
  return CallWindowProcW(original,w,m,wp,lp);
 }
 tresult isPlatformTypeSupported(FIDString t)override{return t&&!strcmp(t,kPlatformTypeHWND)?kResultOk:kResultFalse;}
 tresult attached(void* parent,FIDString type)override{
  if(hwnd||!IsWindow((HWND)parent)||isPlatformTypeSupported(type)!=kResultOk)return kResultFalse;
  ViewRect rc;getSize(&rc);
  hwnd=CreateWindowExW(0,L"STATIC",L"MicFlow Lite 2.4.1",WS_CHILD|WS_TABSTOP|SS_NOTIFY|WS_CLIPSIBLINGS,
    0,0,rc.right,rc.bottom,(HWND)parent,nullptr,self,nullptr);
  if(!hwnd)return kResultFalse;
  SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)this);
  original=(WNDPROC)SetWindowLongPtrW(hwnd,GWLP_WNDPROC,(LONG_PTR)&windowProc);
  if(!original){DestroyWindow(hwnd);hwnd=nullptr;return kResultFalse;}
  SetTimer(hwnd,1,55,nullptr);ShowWindow(hwnd,SW_SHOWNA);return kResultOk;
 }
 tresult removed()override{finish();if(hwnd){DestroyWindow(hwnd);hwnd=nullptr;}return kResultOk;}
 tresult onWheel(float d)override{
  if(!hwnd||d==0||ctrl[shown()].flag())return kResultFalse;
  int h=shown();selected=h;nudge(h,d>0?1:-1);return kResultOk;
 }
 tresult onKeyDown(char16 ch,int16 v,int16)override{
  UINT k=v==KEY_TAB?VK_TAB:v==KEY_UP?VK_UP:v==KEY_DOWN?VK_DOWN:v==KEY_LEFT?VK_LEFT:v==KEY_RIGHT?VK_RIGHT:
     v==KEY_RETURN?VK_RETURN:v==KEY_ESCAPE?VK_ESCAPE:v==KEY_BACK?VK_BACK:ch==32?VK_SPACE:0;
  return (k?key(k):(character(ch)))?kResultOk:kResultFalse;
 }
 tresult onKeyUp(char16,int16,int16)override{return kResultFalse;}
 tresult getSize(ViewRect* r)override{if(!r)return kInvalidArgument;*r=ViewRect(0,0,int(std::lround(W*zoom)),int(std::lround((basic?658:Ht)*zoom)));return kResultOk;}
 tresult onSize(ViewRect* r)override{
  if(!r||r->getWidth()<=0||r->getHeight()<=0)return kInvalidArgument;
  zoom=std::min(r->getWidth()/float(W),r->getHeight()/float(basic?658:Ht));
  if(hwnd)SetWindowPos(hwnd,nullptr,0,0,r->getWidth(),r->getHeight(),SWP_NOZORDER|SWP_NOACTIVATE);
  invalidate();return kResultOk;
 }
 tresult onFocus(TBool state)override{if(state&&hwnd)SetFocus(hwnd);return kResultOk;}
 tresult setFrame(IPlugFrame* f)override{
  if(f)f->addRef();if(frame)frame->release();frame=f;return kResultOk;
 }
 tresult canResize()override{return kResultFalse;}
 tresult checkSizeConstraint(ViewRect* r)override{return getSize(r);}
 tresult setContentScaleFactor(ScaleFactor scale)override{
  if(!std::isfinite(scale)||scale<.5||scale>5)return kInvalidArgument;
  zoom=scale;ViewRect r;getSize(&r);
  if(hwnd&&frame)frame->resizeView(this,&r);
  else if(hwnd)onSize(&r);
  return kResultOk;
 }
};
}
IPlugView* Plugin::createView(FIDString t){
 if(!t||strcmp(t,"editor"))return nullptr;
#ifndef MICFLOW_VST3
 try{return static_cast<IPlugView*>(new ui52::Editor(this));}catch(...){return nullptr;}
#else
 try{auto p=new ui52::Editor(this);p->openStage(1);return static_cast<IPlugView*>(p);}catch(...){return nullptr;}
#endif
}
