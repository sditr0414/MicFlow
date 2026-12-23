// Regression fixture for the standalone shell only. No hardware input, no writes to user presets.
void capturePanel(const wchar_t* name,HWND dlg=nullptr){
 RECT r{};GetClientRect(dlg?dlg:editor->hwnd,&r);
 HDC d=GetDC(window),mem=CreateCompatibleDC(d);
 BITMAPINFO bi{};auto& h=bi.bmiHeader;h.biSize=sizeof h;h.biWidth=r.right;h.biHeight=-r.bottom;
 h.biPlanes=1;h.biBitCount=32;void* pixels=nullptr;
 auto bmp=CreateDIBSection(d,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
 auto old=SelectObject(mem,bmp);
 if(dlg){
  FillRect(mem,&r,GetSysColorBrush(COLOR_3DFACE));
  for(auto child=GetWindow(dlg,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
   RECT rect;GetWindowRect(child,&rect);MapWindowPoints(nullptr,dlg,(POINT*)&rect,2);
   int save=SaveDC(mem);SetViewportOrgEx(mem,rect.left,rect.top,nullptr);
   IntersectClipRect(mem,0,0,rect.right-rect.left,rect.bottom-rect.top);
   SendMessageW(child,WM_PRINT,(WPARAM)mem,PRF_NONCLIENT|PRF_CLIENT|PRF_ERASEBKGND);
   if(GetDlgCtrlID(child)==201||GetDlgCtrlID(child)==202)SendMessageW(child,WM_PRINTCLIENT,(WPARAM)mem,PRF_ERASEBKGND|PRF_CLIENT);
   RestoreDC(mem,save);
  }
 }else SendMessageW(editor->hwnd,WM_PRINTCLIENT,(WPARAM)mem,PRF_CLIENT);GdiFlush();
 auto f=_wfopen((folder+name).c_str(),L"wb");
 BITMAPFILEHEADER fh{};fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof h;
 fh.bfSize=fh.bfOffBits+r.right*r.bottom*4;
 fwrite(&fh,1,sizeof fh,f);fwrite(&h,1,sizeof h,f);fwrite(pixels,4,r.right*r.bottom,f);fclose(f);
 SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(window,d);
}
int routeTest(FILE* log){
 auto original=local;local=folder+L"testOnly";
 auto prior=muted.load();
 auto code=[&]()->int{
  inputs={{3,8,1,1,L"USB · 한글",L"Analogue 2"},{13,1,1,2,L"マイク",L"2 · R"}};
  outputs={{3,8,4,2,L"USB · 한글",L"Playback 5 + Playback 6"},{13,3,0,1,L"Virtual Cable",L"Mono"}};
  current={inputs[0],outputs[0]};muted=true;
  if(!storeRoute())return 110;
  if(GetFileAttributesW(routePath().c_str())==INVALID_FILE_ATTRIBUTES)return 130;
  Route found;
  if(!findRoute(storedKey(),found)||!savedMute||found.in.index!=1||found.out.index!=4)return 111;
  inputs[0].device=10;if(findRoute(storedKey(),found))return 112;
  outputs[0].device=10;if(!findRoute(storedKey(),found))return 113;
  inputs.push_back(inputs[0]);if(findRoute(storedKey(),found))return 114;inputs.pop_back();
  if(Route{inputs[0],outputs[1]}.valid())return 115;
  chosen={};
  auto dlg=CreateDialogParamW(self,MAKEINTRESOURCEW(200),window,deviceProc,0);
  if(!dlg||IsWindowEnabled(GetDlgItem(dlg,IDOK)))return 116;
  auto select=[&](int id,int row){
   SendDlgItemMessageW(dlg,id,CB_SETCURSEL,row,0);
   SendMessageW(dlg,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),(LPARAM)GetDlgItem(dlg,id));
  };
  select(201,1);
  if(SendDlgItemMessageW(dlg,202,CB_GETCOUNT,0,0)!=1)return 117;
  select(202,0);
  if(!IsWindowEnabled(GetDlgItem(dlg,IDOK)))return 118;
  if(SendDlgItemMessageW(dlg,202,CB_GETITEMDATA,0,0)!=1)return 119;
  wchar_t selected[256]{};
  if(GetDlgItemTextW(dlg,201,selected,256)==0||!wcsstr(selected,L"マイク"))return 128;
  if(GetDlgItemTextW(dlg,202,selected,256)==0||!wcsstr(selected,L"Virtual Cable"))return 129;
  capturePanel(L"routing.bmp",dlg);
  DestroyWindow(dlg);
  current={inputs[1],outputs[1]};muted=false;
  if(!storeRoute()||!findRoute(storedKey(),found)||savedMute||found.block()!=480)return 120;
  auto invalid=_wfopen(routePath().c_str(),L"wb");if(!invalid)return 131;
  fwrite("x",1,1,invalid);fclose(invalid);
  if(!storedKey().empty())return 132;
  float x[480]{},y[480]{},z[480]{},*in[]={x,y},*out[]={z};y[33]=.1f;
  writeCount=1;readChannel=1;
  unsigned ct=inputSeen;
  if(audio(in,out,480,nullptr,0,nullptr)!=0||inputSeen!=ct+1)return 121;
  muted=true;
  std::fill_n(z,480,1.f);
  if(audio(in,out,480,nullptr,0,nullptr)!=0||std::any_of(z,z+480,[](float v){return v!=0;}))return 122;
  return 0;
 }();
 muted=prior;readChannel=0;writeCount=2;local=original;current={};inputs.clear();outputs.clear();
 if(!code)fprintf(log,"ASIO, WASAPI, mixed hosts, missing/duplicate channels, UTF-16 routing, mute, mono and input R OK\n");
 return code;
}
int panelTest(){
 auto log=_wfopen((folder+L"uitest.txt").c_str(),L"w");
 auto click=[](int x,int y){
  auto pt=MAKELPARAM(int(x*editor->zoom),int(y*editor->zoom));
  SendMessageW(editor->hwnd,WM_LBUTTONDOWN,MK_LBUTTON,pt);SendMessageW(editor->hwnd,WM_LBUTTONUP,0,pt);
 };
 if(!editor->basic||!editor->rack||editor->selected!=Count||Count!=205)return 50;
 if(!SendMessageW(window,WM_GETICON,ICON_SMALL,0)||!SendMessageW(window,WM_GETICON,ICON_BIG,0))return 51;
 if(!readPreset(6)||engine->getTone()!=originalTone()||editor->value(191)!=1||editor->value(5)!=1||
    editor->value(204)!=1||std::abs(ctrl[203].plain(editor->value(203))-7)>.001)return 98;
 constexpr double gainSettings[]={-23,3,2,300,800,-60};
 for(int i=0;i<6;i++)if(std::abs(ctrl[192+i].plain(editor->value(192+i))-gainSettings[i])>.001)return 99;
 editor->scope.update(engine->monitor,editor->historyMode,true);
 editor->language=2;editor->routeState=1;
 for(int r=0;r<8;r++){
  const int x=editor->rowX(r),y=editor->rowY(r)+24;
  auto before=engine->getTone();auto p=editor->stages[r].power;
  double state=editor->value(p);
  click(x+70,y);
  if(!editor->rack||editor->effect!=r||editor->value(p)!=state||engine->getTone()!=before)return 151+r;
  capturePanel((L"fx"+std::to_wstring(r)+L".bmp").c_str());
  click(x+382,y);if(editor->value(p)==state)return 162+r;
  click(x+382,y);if(editor->value(p)!=state)return 171+r;
  for(int k=0;k<6&&editor->rows[k];k++){
   int id=editor->rows[k];double old=editor->value(id);
   click(ui52::center(k),496);if(editor->selected!=id)return 181+r;
   editor->key(old>.5?VK_LEFT:VK_RIGHT);if(editor->value(id)==old)return 190+r;
   editor->write(id,old);
  }
  for(int k=0;k<3&&editor->stages[r].aux[k];k++){
   int id=editor->stages[r].aux[k];double old=editor->value(id);
   click(146+290*k+(old>.5?0:73),550);
   if(editor->selected!=id||editor->value(id)==old)return 202+r;
   editor->write(id,old);
  }
 }
 click(330,34);editor->openStage(6);
 auto t=engine->getTone();auto w=editor->hwnd;
 SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(91,435));
 SendMessageW(w,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(112,422));
 SendMessageW(w,WM_LBUTTONUP,0,MAKELPARAM(112,422));
 if(engine->getTone()[9]<=t[9]||engine->getTone()[10]!=t[10])return 212;
 click(820,620);if(engine->getTone()[9]!=0||editor->value(ToneBase+8)!=0)return 213;
 click(838,217);if(editor->value(ToneBase+9)!=.5)return 224;
 click(838,217);if(editor->value(ToneBase+9)!=0)return 225;
 editor->write(ToneBase+9,.0004);
 if(editor->value(ToneBase+9)!=0||editor->value(ToneBase+8)!=0)return 226;
 editor->write(ToneBase+9,.5);
 editor->key(VK_NEXT);if(editor->effect!=7)return 214;
 editor->key(VK_PRIOR);if(editor->effect!=6)return 215;
 for(int lang:{0,1,2}){
  editor->language=lang;editor->setContentScaleFactor(lang==0?1.25f:lang==1?.8f:1.f);fitPanel();
  capturePanel(lang==0?L"fx-en.bmp":lang==1?L"fx-ja.bmp":L"fx-ko.bmp");
 }
 auto beforeMap=engine->getTone();
 click(614,35);if(!editor->showReference||beforeMap!=engine->getTone())return 217;
 capturePanel(L"mapping.bmp");
 click(492,35);if(editor->showReference)return 218;
 click(838,217);if(editor->value(ToneBase+8)>.5)return 219;
 capturePanel(L"dry.bmp");click(838,217);
 editor->openStage(1);click(784,432);if(!editor->calibrating)return 220;
 {
  auto& link=engine->meter.local;
  auto original=link.ui;
  capturePanel(L"noise-start.bmp");
  click(523,136);click(776,272);if(link.status()!=3)return 232;
  click(776,272);if(link.status()!=3||link.advance!=0)return 233;
  click(90,273);if(link.status()!=0)return 234;
  Learn15 mock;
  Enrollment24 enroll;
  for(auto stats:{&enroll.soft,&enroll.normal}){
   stats->mean.shape[0]=1;stats->mean.key[stats==&enroll.soft?1:0]=1;
   stats->keys=70;stats->count=300;
  }
  float bins[64];std::fill_n(bins,64,-8.f);float raw[480];
  auto feed=[&](int n,float level,float sample){
   std::fill_n(raw,480,sample);
   for(int k=0;k<n;k++){
    mock.step(link,bins,level,.96f,.85f,.76f,raw,&enroll);
    if(k%30==0)editor->take.drain(link);
   }
   editor->take.drain(link);
  };
  click(775,274);
  feed(200,11,.9f);feed(620,-4,.125f);
  for(int lang:{0,1,2}){
   editor->language=lang;editor->setContentScaleFactor(lang==0?1.25f:lang==1?.8f:1.f);fitPanel();
   capturePanel(lang==0?L"voice-en.bmp":lang==1?L"voice-ja.bmp":L"voice-ko.bmp");
  }
  click(776,272);if(link.advance!=0)return 235;
  feed(650,-4,.125f);if(link.status()!=3||!link.readyToFinish(3))return 236;
  capturePanel(L"voice-next.bmp");
  click(776,272);feed(1,11,.95f);feed(200,11,.95f);
  feed(1105,-1,-.375f);if(link.status()!=3||!link.readyToFinish(3))return 237;
  capturePanel(L"voice-end.bmp");
  click(776,272);feed(1,11,.9f);
  if(link.status()!=RoomLink::Done||link.answer.level[3]-link.answer.level[2]<2.9f)return 238;
  auto& take=editor->take;
  if(take.used!=(1270+1105)*480||take.failed)return 239;
  if(!take.writeWave(folder+L"qa-original.wav"))return 240;
  MicTake::Packet packet;size_t played=0;
  while(auto count=take.fill(packet)){
   for(size_t k=0;k<count;k++){
    short wanted=played<1270*480?4096:-12288;
    if(packet.stereo[2*k]!=wanted||packet.stereo[2*k+1]!=wanted)return 241;
    ++played;
   }
  }
  take.cursor=0;
  if(played!=take.used)return 242;
  capturePanel(L"review.bmp");
  if(memcmp(&link.ui,&original,sizeof original))return 243;
  click(773,274);if(!take.applied||!link.ui.enabled||!take.used||!(link.ui.slots&4))return 244;
  if(!link.ui.registered.valid())return 253;
  capturePanel(L"registered-voice.bmp");
  click(90,274);if(link.status()!=0||take.used)return 245;
  click(819,100);
  editor->write(11,1);editor->write(5,1);
  float in0[128]{},l0[128]{},r0[128]{},*inputs0[]={in0},*outputs0[]={l0,r0};
  auto advance=[&](){for(int j=0;j<15;j++)audio(inputs0,outputs0,128,nullptr,0,nullptr);};
  advance();
  if(engine->meter.speaker!=5)return 255;
  capturePanel(L"voice-locked.bmp");
  auto originalSettings=local;local=folder+L"voice-lock";
  if(!save())return 256;
  editor->write(11,0);advance();
  if(engine->meter.speaker==5||!readPreset(-1))return 257;
  advance();
  if(editor->value(11)!=1||engine->meter.speaker!=5)return 258;
  local=originalSettings;
  click(662,432);if(link.ui.enabled||editor->calibrating)return 246;
  Room15 test;if(!test.load()||test.enabled||!(test.slots&4))return 247;
  if(!test.registered.valid()||memcmp(&test.registered,&link.ui.registered,sizeof(VoicePair24)))return 254;
  capturePanel(L"profile-off.bmp");
  auto erased=test;erased.remove(2);
  if(erased.registered.available()||(erased.slots&4))return 259;
  if(!erased.save())return 260;
  Room15 reload;if(reload.load()&&reload.registered.available())return 261;
  if(!test.save())return 262;
  fprintf(log,"Windows encrypted voice registration, lock restore and voice removal OK\n");
  click(662,432);if(!link.ui.enabled)return 248;
  click(785,432);click(105,131);click(775,274);
  feed(200,11,.9f);feed(1660,-4,.125f);
  if(link.status()!=1)return 249;
  click(776,272);feed(1,11,.9f);
  if(link.status()!=RoomLink::Speech||!take.used)return 250;
  click(779,271);if(take.applied)return 251;
  click(90,274);if(link.status()||take.used)return 252;
  fprintf(log,"Manual stop, extended soft+normal, exact raw WAV, playback packets, profile toggle, invalid take OK\n");
 }
 editor->key(VK_ESCAPE);if(editor->calibrating)return 221;
 click(700,472);if(editor->picking||!editor->rack)return 222;
 editor->key(VK_ESCAPE);editor->key(VK_F2);
 if(!editor->rack)return 223;
 click(206,35);if(editor->rack||!editor->basic)return 216;
 fprintf(log,"8 stages, activation, dials, extra sliders, reverb drag, reset, navigation OK\n");fflush(log);
 capturePanel(L"matched.bmp");
 readPreset(0);engine->setTone(originalTone());
 // Exercise the waveform display with four seconds of synthetic audio only.
 {
  float x[128],left[128],right[128],*in[]={x},*out[]={left,right};
  unsigned seed=27;
  double phase=0;
  for(int frame=0;frame<1500;frame++){
   for(int i=0;i<128;i++){
    double t=(frame*128+i)/48000.;
    phase+=6.2831853*(133+18*sin(9*t)+11*sin(5*t))/48000.;
    double level=std::max(0.,.45+.41*sin(6*t)+.34*cos(10*t)-.35*sin(2*t));
    double syllable=level*std::pow(.5+.5*sin(t*26+sin(t*11)),1.7);
    seed=seed*1664525u+1013904223u;
    double noise=(int(seed>>16)-32768)/32768.;
    x[i]=float(.12*syllable*(sin(phase)+.5*sin(2*phase)+.32*sin(5*phase))+.009*noise);
   }
   audio(in,out,128,nullptr,0,nullptr);
  }
  editor->scope.update(engine->monitor,true,true);
 }
 capturePanel(L"simple.bmp");
 click(335,34);editor->openStage(6);
 click(91,495);editor->character(L'2');editor->character(L'5');editor->key(VK_RETURN);
 if(engine->getTone()[9]!=25||engine->getTone()[8]!=1)return 227;
 editor->character(L'0');editor->key(VK_RETURN);
 if(engine->getTone()[9]!=0||engine->getTone()[8]!=0)return 228;
 editor->write(ToneBase+9,.5);
 click(234,495);editor->key(VK_LEFT);if(engine->getTone()[10]!=49)return 139;
 click(820,620);if(engine->getTone()[10]!=50)return 140;
 auto originalPath=local;local=folder+L"legacy181";
 if(GetFileAttributesW((local+L".state").c_str())!=INVALID_FILE_ATTRIBUTES){
  if(!readPreset(-2)||engine->getTone()[10]!=50||engine->altTone[10]!=50)return 144;
  fprintf(log,"1.8.1 state imported, reverb = %.1f dB / %.1f %%\n",engine->getTone()[9],engine->getTone()[10]);
  readPreset(0);engine->setTone(originalTone());
 }
 local=originalPath+L".reverbTest";
 editor->write(ToneBase+9,.5);editor->write(ToneBase+10,.64);auto savedTone=engine->getTone();
 editor->compare(1);editor->write(ToneBase+9,.25);editor->write(ToneBase+10,.17);
 auto savedB=engine->getTone();if(!save())return 141;
 readPreset(0);if(!readPreset(-1)||engine->getTone()!=savedB||engine->altTone!=savedTone)return 142;
 editor->compare(0);if(engine->getTone()!=savedTone)return 143;
 local=originalPath;readPreset(0);engine->setTone(originalTone());
 fprintf(log,"Reverb range, two independent controls, keyboard/reset, A/B persistence OK\n");
 fprintf(log,"Cantabile preset, EQ stages, all six bands, switches, room level OK\n");
 click(372,37);if(!editor->rack||!editor->basic)return 52;
 click(211,37);if(!editor->basic||editor->rack||editor->picking)return 55;
 click(850,550);if(engine->slot!=1)return 81;click(766,550);if(engine->slot!=0)return 82;
 for(int j=0;j<5;j++){
  int i=editor->switches[j],x=ui52::center(j);auto prev=editor->value(i);
  click(x,338);if(editor->value(i)==prev)return 83+j;click(x,338);
 }
 for(int i:{0,5,10,1}){
  int x=i==0?451:i==5?549:i==10?647:821;
  auto prev=editor->value(i);click(x,37);if(editor->value(i)==prev)return 56;click(x,37);
 }
 auto drag=[](int x){
  auto send=[](UINT m,int x,int y){SendMessageW(editor->hwnd,m,MK_LBUTTON,MAKELPARAM(int(x*editor->zoom),int(y*editor->zoom)));};
  send(WM_LBUTTONDOWN,x,435);send(WM_MOUSEMOVE,x+12,423);send(WM_LBUTTONUP,x+12,423);
 };
 for(int j=0;j<6;j++){
  int id=editor->rows[j];double before=editor->value(id);drag(ui52::center(j));
  if(editor->value(id)<=before)return 57+j;
  click(813,620);if(fabs(editor->value(id)-before)>.0001)return 60+j;
 }
 Params p;for(int i=0;i<Count;i++)p.v[i]=ctrl[i].plain(editor->value(i));
 auto before=p;engine->applyMacro(p);if(memcmp(&before,&p,sizeof p))return 63;
 editor->write(Count,.75);engine->applyMacro(p);
 for(int i=0;i<Count;i++){
  int offset=i-idx(10);
  bool linked=offset>=0&&i<idx(21)&&(offset%7==1||offset%7==2);
  if(std::abs(p[i]-before[i]*(linked?1.5f:1.f))>.0001f)return 64;
 }
 editor->write(ToneBase+1,.25);
 auto original=local;local=folder+L"testOnly";if(!save())return 65;
 editor->compare(1);if(editor->value(Count)!=.5||!readPreset(-1)||editor->value(Count)!=.75)return 66;
 if(editor->value(ToneBase+1)!=.25)return 97;
 local=original;readPreset(0);
 fprintf(log,"icons, navigation, 6 knobs, 9 switches, reset, macro, A/B, state OK\n");fflush(log);
 for(double scale:{1.,1.25,0.8}){
  editor->setContentScaleFactor(float(scale));fitPanel();
  editor->language=scale==1?2:scale==1.25?0:1;
  capturePanel(scale==1?L"kr.bmp":scale==1.25?L"en.bmp":L"jp.bmp");
 }
 editor->setContentScaleFactor(1);fitPanel();editor->language=2;editor->routeState=0;
 capturePanel(L"disconnected.bmp");
 if(int code=routeTest(log))return code;
 for(int lang=0;lang<3;lang++){
  editor->language=lang;menus();
  if(GetMenuItemCount(GetSubMenu(GetMenu(window),0))!=7)return 127;
 }
 editor->routeState=2;capturePanel(L"muted.bmp");
 editor->routeState=1;editor->key(VK_NEXT);if(!editor->rack||editor->effect!=0)return 123;
 editor->key(VK_PRIOR);if(!editor->rack||editor->effect!=7)return 124;
 editor->key(VK_ESCAPE);if(!editor->basic||editor->rack||editor->eqPage)return 125;
 for(int pass=0;pass<2;pass++){
  SetWindowPos(window,nullptr,-12000,-12000,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
  ShowWindow(window,SW_SHOWNOACTIVATE);
  SendMessageW(window,WM_SYSCOMMAND,SC_MINIMIZE,0);
  if(!inTray||IsWindowVisible(window))return 67;
  NOTIFYICONIDENTIFIER key{sizeof key};key.hWnd=window;key.uID=1;RECT rect{};
  Sleep(180);HRESULT hr=Shell_NotifyIconGetRect(&key,&rect);
  fprintf(log,"tray cycle %d icon rectangle query 0x%lx\n",pass,(long)hr);fflush(log);
  float x[128]{},l[128]{},r[128]{},*in[]={x},*out[]={l,r};
  auto n=callbacks.load();for(int i=0;i<375;i++)audio(in,out,128,nullptr,0,nullptr);
  if(callbacks!=n+375||!engine->stream||engine->stream->errors)return 68;
  SendMessageW(window,WM_COMMAND,1,0);if(!muted)return 69;
  SendMessageW(window,WM_COMMAND,1,0);if(muted)return 70;
  SendMessageW(window,TrayEvent,0,MAKELPARAM(pass?NIN_KEYSELECT:NIN_SELECT,1));
  if(inTray||!IsWindowVisible(window)||IsIconic(window))return 71;
  if(SUCCEEDED(Shell_NotifyIconGetRect(&key,&rect)))return 72;
 }
 fprintf(log,"tray restore, mute, 750 audio callbacks while hidden OK\n");fclose(log);return 0;
}
