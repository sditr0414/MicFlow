constexpr UINT TrayEvent=WM_APP+21,LayoutEvent=WM_APP+22;
UINT taskbarCreated=0;
HICON smallIcon=nullptr,bigIcon=nullptr;
bool inTray=false;
NOTIFYICONDATAW trayData(){
 NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.hWnd=window;n.uID=1;
 n.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;n.uCallbackMessage=TrayEvent;n.hIcon=smallIcon;
 auto tip=std::wstring(L"MicFlow Lite 2.4.1 · ")+(!stream?tr(L"Disconnected",L"未接続",L"연결 안 됨"):muted?tr(L"Muted",L"ミュート",L"출력 음소거"):tr(L"Live",L"動作中",L"실행 중"));
 if(engine&&editor&&editor->calibrating){
  int step=engine->meter.local.status();
  if(step>0&&step<=8)tip+=tr(L" · Recording",L" · 録音中",L" · 보정 녹음 중");
 }
 lstrcpynW(n.szTip,tip.c_str(),ARRAYSIZE(n.szTip));return n;
}
bool addTray(){
 auto n=trayData();
 if(!Shell_NotifyIconW(NIM_ADD,&n))return false;
 n.uVersion=NOTIFYICON_VERSION_4;
 if(!Shell_NotifyIconW(NIM_SETVERSION,&n)){Shell_NotifyIconW(NIM_DELETE,&n);return false;}
 inTray=true;return true;
}
void removeTray(){
 if(!inTray)return;
 auto n=trayData();Shell_NotifyIconW(NIM_DELETE,&n);inTray=false;
}
void restoreWindow(){
 ShowWindow(window,SW_RESTORE);removeTray();SetForegroundWindow(window);
 if(editor){SetFocus(editor->hwnd);editor->invalidate();}
}
void trayMenu(){
 auto menu=CreatePopupMenu();
 AppendMenuW(menu,MF_STRING,3,tr(L"Open MicFlow Studio",L"MicFlow Studio を開く",L"MicFlow Studio 열기"));
 AppendMenuW(menu,MF_STRING|(stream||offline?0:MF_GRAYED),1,muted?tr(L"Unmute",L"ミュート解除",L"출력 음소거 해제"):tr(L"Mute",L"ミュート",L"출력 음소거"));
 AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
 AppendMenuW(menu,MF_STRING,4,tr(L"Exit",L"終了",L"종료"));
 SetMenuDefaultItem(menu,3,FALSE);
 POINT pt{};GetCursorPos(&pt);
 SetForegroundWindow(window);
 auto cmd=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,window,nullptr);
 DestroyMenu(menu);PostMessageW(window,WM_NULL,0,0);
 if(cmd)PostMessageW(window,WM_COMMAND,cmd,0);
}
UINT windowDpi=96;
void borderFor(RECT& r,DWORD style){
 using Fn=BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT);
 auto f=(Fn)GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi");
 if(!f||!f(&r,style,TRUE,0,windowDpi))AdjustWindowRectEx(&r,style,TRUE,0);
}
float panelScale(const RECT& area,const RECT& edge){
 return std::clamp(std::min({windowDpi/96.f,(area.right-area.left-edge.right+edge.left-10)/912.f,
     (area.bottom-area.top-edge.bottom+edge.top-10)/700.f}),.5f,5.f);
}
void fitPanel(){
 ViewRect size;editor->getSize(&size);
 RECT rc{0,0,size.right,size.bottom},current{};
 GetWindowRect(window,&current);
 borderFor(rc,DWORD(GetWindowLongPtrW(window,GWL_STYLE)));
 MONITORINFO mi{sizeof mi};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&mi);
 int height=rc.bottom-rc.top;
 int y=std::max(mi.rcWork.top,std::min(current.top,mi.rcWork.bottom-height));
 int x=std::max(mi.rcWork.left,std::min(current.left,mi.rcWork.right-(rc.right-rc.left)));
 SetWindowPos(window,nullptr,x,y,rc.right-rc.left,height,SWP_NOZORDER|SWP_NOACTIVATE);
 SetWindowPos(editor->hwnd,nullptr,0,0,size.right,size.bottom,SWP_NOZORDER|SWP_NOACTIVATE);
 editor->invalidate();
}
