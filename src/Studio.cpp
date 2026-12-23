#define NOMINMAX
#define MICFLOW_STUDIO 1
#include "Main.cpp"
#include <tlhelp32.h>
#include <shellapi.h>
#include <string>
#include <cstdio>
#include <vector>

// PortAudio v19 ABI for the installed Windows x64 ASIO build.
namespace studio {
using U=unsigned long;
struct Device {int version;const char* name;int host,inputs,outputs;double inLow,outLow,inHigh,outHigh,rate;};
struct Host {int version,type;const char* name;int count,in,out;};
struct Selector {U bytes=sizeof(Selector);int type=3;U version=1,flags=1;int* channels;};
struct Port {int device,channels;U format;double latency;Selector* select;};
struct Timing {int version;double input,output,rate;};
struct Times {double adc,current,dac;};
static_assert(sizeof(Selector)==24&&sizeof(Port)==32);
int (*Pa_Initialize)()=nullptr;
int (*Pa_Terminate)()=nullptr;
int (*Pa_GetDeviceCount)()=nullptr;
const Device* (*Pa_GetDeviceInfo)(int)=nullptr;
const Host* (*Pa_GetHostApiInfo)(int)=nullptr;
int (*PaAsio_GetInputChannelName)(int,int,const char**)=nullptr;
int (*PaAsio_GetOutputChannelName)(int,int,const char**)=nullptr;
int (*Pa_OpenStream)(void**,const Port*,const Port*,double,U,U,int(*)(const void*,void*,U,const Times*,U,void*),void*)=nullptr;
int (*Pa_StartStream)(void*)=nullptr;
int (*Pa_StopStream)(void*)=nullptr;
int (*Pa_CloseStream)(void*)=nullptr;
int (*Pa_IsStreamActive)(void*)=nullptr;
const Timing* (*Pa_GetStreamInfo)(void*)=nullptr;
const char* (*Pa_GetErrorText)(int)=nullptr;
std::wstring folder,local,startupError;
HMODULE audioLibrary=nullptr;
int preflight(){
 auto fail=[](int code,const wchar_t* name){
  startupError=name;return code;
 };
 const struct {const wchar_t* name;DWORD bytes;} assets[]={
  {L"student.bin",2498224},
 };
 for(auto& a:assets){
  WIN32_FILE_ATTRIBUTE_DATA info{};
  if(!GetFileAttributesExW((folder+a.name).c_str(),GetFileExInfoStandard,&info)
    ||info.nFileSizeHigh||info.nFileSizeLow!=a.bytes)return fail(21,a.name);
 }
 constexpr DWORD flags=LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32;
 audioLibrary=LoadLibraryExW((folder+L"libportaudio64bit-asio.dll").c_str(),nullptr,flags);
 if(!audioLibrary)return fail(22,L"libportaudio64bit-asio.dll");
 #define LOAD_AUDIO(fn) if(!(fn=reinterpret_cast<decltype(fn)>(GetProcAddress(audioLibrary,#fn))))return fail(22,L"PortAudio API")
 LOAD_AUDIO(Pa_Initialize);
 LOAD_AUDIO(Pa_Terminate);
 LOAD_AUDIO(Pa_GetDeviceCount);
 LOAD_AUDIO(Pa_GetDeviceInfo);
 LOAD_AUDIO(Pa_GetHostApiInfo);
 LOAD_AUDIO(PaAsio_GetInputChannelName);
 LOAD_AUDIO(PaAsio_GetOutputChannelName);
 LOAD_AUDIO(Pa_OpenStream);
 LOAD_AUDIO(Pa_StartStream);
 LOAD_AUDIO(Pa_StopStream);
 LOAD_AUDIO(Pa_CloseStream);
 LOAD_AUDIO(Pa_IsStreamActive);
 LOAD_AUDIO(Pa_GetStreamInfo);
 LOAD_AUDIO(Pa_GetErrorText);
 #undef LOAD_AUDIO
 return 0;
}
const wchar_t* presets[]={L"01 Broadcast",L"02 Natural",L"03 Level",L"04 Focus",L"05 External Limiter",L"06 AI Only",L"07 Cantabile"};
struct Settings {
 uint32_t magic=0x4d424336,version=2;
 double a[Count]{},b[Count]{};uint32_t slot=0,reserved=0;
};
static_assert(sizeof(Settings)==3296);
struct LegacyTone {
 uint32_t magic,version;
 double a[10],b[10];
};
static_assert(sizeof(LegacyTone)==168);
// Keep the existing version-2 dB file layout readable by earlier builds.
// Bit 20 is outside the two 10-bit noise scales. It distinguishes an
// intentional 50% return from an unconverted legacy 0 dB default.
constexpr uint32_t amountUI=1u<<20;
struct ToneState {
 uint32_t magic=0x3145514d,version=2;
 ToneValues a=originalTone(),b=originalTone();
 bool valid()const{
  if(magic!=0x3145514d||version!=2)return false;
  for(int j=0;j<ToneCount;j++){
   if(j==9){
    for(double db:{a[j],b[j]})if(!std::isfinite(db)||db< -24.||db>24.)return false;
    continue;
   }
   auto& c=ctrl[ToneBase+j];for(double val:{a[j],b[j]})
    if(!std::isfinite(val)||val<c.lo||val>c.hi||(c.steps&&val!=std::round(val)))return false;
  }
  return true;
 }
};
Plugin* engine;
ui52::Editor* editor;
HWND window;
bool offline=false,initialized=false,resumeAudio=false,connecting=false;
bool readPreset(int id){
 auto file=id<0?local+(id==-3?L"2.state":L".state"):folder+L"Presets\\"+presets[id]+L".vstpreset";
 FILE* f=_wfopen(file.c_str(),L"rb");if(!f)return false;
 Settings s;ToneState t;
 bool ok=fseek(f,id<0?0:48,SEEK_SET)==0&&fread(&s,sizeof s,1,f)==1;
 if(ok&&id<0){
  auto bytes=fread(&t,1,sizeof t,f);
  if(!bytes&&!ferror(f)){
   // Upgrading old projects keeps the comparison slot dry.
   t.b[6]=t.b[7]=t.b[8]=0;
  }else if(bytes==sizeof(LegacyTone)){
   LegacyTone old{};memcpy(&old,&t,sizeof old);
   t=ToneState{};
   auto import=[](const double* prev,ToneValues& now){
    if(!(prev[9]>=0&&prev[9]<=2&&std::round(prev[9])==prev[9]))return false;
    std::copy(prev,prev+9,now.begin());
    now[9]=(prev[9]-1.)*6.;
    now[10]=50.;
    return true;
   };
   ok=old.magic==0x3145514d&&old.version==1&&import(old.a,t.a)&&import(old.b,t.b)&&t.valid()&&!ferror(f);
  }else ok=bytes==sizeof t&&t.valid()&&fgetc(f)==EOF&&!ferror(f);
 }else if(id>=0&&id!=6){
  // The original six factory presets predate tone processing.
  for(int j=6;j<=8;j++)t.a[j]=t.b[j]=0;
 }
 fclose(f);
 if(!ok||s.magic!=0x4d424336||s.version!=2||s.slot>1)return false;
 for(int i=0;i<Count;i++)if(!(s.a[i]>=0&&s.a[i]<=1&&s.b[i]>=0&&s.b[i]<=1))return false;
 bool converted=id<0&&(s.reserved>>24)==0x4d&&(s.reserved&amountUI);
 for(auto* p:{&t.a,&t.b}){
  auto& tone=*p;
  if((!converted&&tone[9]==0.)||(converted&&tone[8]==0.&&tone[9]==-24.)){
   tone[8]=0.;tone[9]=0.;
  }else tone[9]=roomPercent(tone[9]);
 }
 engine->slot=s.slot;
 engine->setTone(t.a);engine->altTone=t.b;
 // Legacy records and factory presets have zero reserved bits. Keep their exact levels.
 bool stored=id<0&&(s.reserved>>24)==0x4d;
 engine->noiseScale=stored?std::min(400u,s.reserved&1023u)/400.:.5;
 engine->otherScale=stored?std::min(400u,(s.reserved>>10)&1023u)/400.:.5;
 for(int i=0;i<Count;i++){engine->other[i]=s.b[i];engine->setParamNormalized(i,s.a[i]);}
 if(editor)editor->invalidate();
 return true;
}
bool save(){
 Settings s;s.slot=engine->slot;
 s.reserved=0x4d000000u|amountUI|uint32_t(std::lround(engine->noiseScale.load()*400))|(uint32_t(std::lround(engine->otherScale*400))<<10);
 for(int i=0;i<Count;i++){s.a[i]=engine->getParamNormalized(i);s.b[i]=engine->other[i];}
 auto name=local+L".state",tmp=name+L".tmp";
 FILE* f=_wfopen(tmp.c_str(),L"wb");if(!f)return false;
 ToneState t;t.a=engine->getTone();t.b=engine->altTone;
 for(auto* p:{&t.a,&t.b}){
  auto& tone=*p;
  if(!(tone[9]>=0&&tone[9]<=100)){fclose(f);return false;}
  if(tone[9]==0.)tone[8]=0.;
  tone[9]=roomDb(tone[9]);
 }
 bool ok=t.valid()&&fwrite(&s,sizeof s,1,f)==1&&fwrite(&t,sizeof t,1,f)==1;
 return fclose(f)==0&&ok&&MoveFileExW(tmp.c_str(),name.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
bool busy(){
 auto h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(h==INVALID_HANDLE_VALUE)return true;
 PROCESSENTRY32W p{sizeof p};bool found=false;
 if(Process32FirstW(h,&p))do{if(!_wcsicmp(p.szExeFile,L"Cantabile.exe")){found=true;break;}}while(Process32NextW(h,&p));
 CloseHandle(h);return found;
}
void* stream=nullptr;
int sources[]={0},targets[]={0,1};
Selector source{},target{};
std::atomic<bool> muted{false};
std::atomic<unsigned> callbacks{0},xruns{0},bad{0},inputSeen{0},outputSeen{0},frames{0};
double inMs=0,outMs=0;
#include "route.inc"
int audio(const void* input,void* output,U n,const Times*,U flags,void*){
 auto out=static_cast<float**>(output);
 if(!out)return 2;
 if(!out[0]||(writeCount==2&&!out[1]))return 2;
 if(!input||!static_cast<float* const*>(input)[readChannel]||n>8192){for(int j=0;j<writeCount;j++)memset(out[j],0,n*sizeof(float));bad++;return 0;}
 float* in[]={static_cast<float* const*>(input)[readChannel]};
 // Avoid subnormal slowdowns when the diffusion network decays into silence.
 unsigned csr=_mm_getcsr();_mm_setcsr(csr|0x8040u);
 engine->render<float>(in,out,1,writeCount,int(n),nullptr,0);
 _mm_setcsr(csr);
 bool quiet=muted.load();float a=0,b=0;
 for(U i=0;i<n;i++){
  a=std::max(a,std::abs(in[0][i]));
  if(!std::isfinite(out[0][i])||(writeCount==2&&out[0][i]!=out[1][i])){bad++;for(int j=0;j<writeCount;j++)out[j][i]=0;}
  if(quiet)for(int j=0;j<writeCount;j++)out[j][i]=0;
  b=std::max(b,std::abs(out[0][i]));
 }
 if(a>1e-6f)inputSeen++;
 if(b>1e-6f)outputSeen++;
 if(flags&15)xruns++;
 frames=n;callbacks++;return 0;
}
void stop(){
 if(stream){
  if(Pa_IsStreamActive(stream)>0)Pa_StopStream(stream);
  Pa_CloseStream(stream);stream=nullptr;
 }
 if(initialized){Pa_Terminate();initialized=false;}
 engine->setProcessing(0);engine->setActive(0);
}
std::wstring state;
#include "studioShell.inc"
void menus(){
 auto bar=GetMenu(window);if(!bar)return;
 ModifyMenuW(bar,0,MF_BYPOSITION|MF_POPUP,(UINT_PTR)GetSubMenu(bar,0),tr(L"&Presets",L"プリセット(&P)",L"프리셋(&P)"));
 ModifyMenuW(bar,5,MF_BYCOMMAND|MF_STRING,5,tr(L"Audio &devices…",L"オーディオ機器(&D)…",L"오디오 장치(&D)…"));
 ModifyMenuW(bar,1,MF_BYCOMMAND|MF_STRING|(muted?MF_CHECKED:MF_UNCHECKED)|(stream?0:MF_GRAYED),1,tr(L"&Mute output",L"出力ミュート(&M)",L"출력 음소거(&M)"));
 ModifyMenuW(bar,2,MF_BYCOMMAND|MF_STRING,2,tr(L"&Reconnect",L"再接続(&R)",L"다시 연결(&R)"));
 DrawMenuBar(window);
}
void title(){
 if(inTray){auto n=trayData();Shell_NotifyIconW(NIM_MODIFY,&n);}
 if(editor){
  if(!stream&&editor->calibrating)editor->leaveRoom();
  if(!stream&&engine){
   for(auto& reading:engine->meter.reduction)reading=0;
   engine->meter.pre=0;engine->meter.peak=0;engine->meter.limit=0;
   engine->meter.speaker=0;engine->meter.gainReady=false;
  }
  editor->routeState=!stream?0:muted?2:1;editor->invalidate();
 }
 menus();
 Text t=L"MicFlow Lite 2.4.1    |    ";
 if(stream){
  t+=muted?tr(L"Output muted",L"出力ミュート",L"출력 음소거"):tr(L"Live",L"動作中",L"실행 중");
  t+=L"    |    48 kHz   ·   "+std::to_wstring(current.block())+L"    |    ";
 }
 t+=state;
 SetWindowTextW(window,t.c_str());
}
void report(){
 auto path=local+(offline?L".check":L".status");
 auto file=_wfopen(path.c_str(),L"w");if(!file)return;
 auto s=engine->stream;
 fprintf(file,"pid=%lu active=%d muted=%d frames=%u callbacks=%u inputBlocks=%u outputBlocks=%u xruns=%u invalid=%u\n",GetCurrentProcessId(),stream?Pa_IsStreamActive(stream):0,int(muted.load()),frames.load(),callbacks.load(),inputSeen.load(),outputSeen.load(),xruns.load(),bad.load());
 if(s)fprintf(file,"engine=%d samples io=%.3f/%.3f ms late=%d recovered=%u full=%u errors=%u\n",engine->latency,inMs,outMs,s->misses.load(),s->samplesRecovered.load(),s->ringFull.load(),s->errors.load());
 char why[512]{};WideCharToMultiByte(CP_UTF8,0,state.c_str(),-1,why,sizeof why,nullptr,nullptr);
 fprintf(file,"%s\n",why);
 auto tone=engine->getTone();
 fprintf(file,"EQin=%.0f EQout=%.0f room=%.0f protect=%.0f\n",tone[6],tone[7],tone[8],engine->getParamNormalized(204));
 fprintf(file,"reverbAmount=%.1f%% softness=%.1f%%\n",tone[8]>.5?tone[9]:0.,tone[10]);
 fprintf(file,"version=2.4.1 focus=%d cpu=%s\n",int(engine->getParamNormalized(5)>.5),StudioDot::fast?"AVX2+FMA":"SSE2");
 fprintf(file,"profileEnabled=%d slots=%u\n",int(engine->meter.local.ui.enabled),engine->meter.local.ui.slots);
 fprintf(file,"voiceRegistered=%d lockEnabled=%d registeredActive=%d\n",int(engine->meter.local.ui.registered.available()),int(engine->getParamNormalized(11)>.5),int(engine->meter.speaker.load()==5));
 fprintf(file,"conversationGain=%d calibrated=%d\n",int(engine->getParamNormalized(191)>.5),int(engine->meter.gainReady.load()));fclose(file);
}
void connect(bool pick=false){
 if(connecting||offline)return;
 connecting=true;
 struct Guard {~Guard(){connecting=false;}} guard;
 KillTimer(window,2);resumeAudio=false;
 auto failed=[](const wchar_t* what,int error=0){
  stop();state=what;
  if(error<0)state+=L"  ·  "+wide(Pa_GetErrorText(error))+L" ("+std::to_wstring(error)+L")";
  title();report();
  if(!inTray)MessageBoxW(window,state.c_str(),L"MicFlow Lite",MB_OK|MB_ICONWARNING);
 };
 if(busy()){
  if(stream)MessageBoxW(window,L"Cantabile",L"MicFlow",MB_OK|MB_ICONWARNING);
  else failed(tr(L"Close Cantabile before connecting.",L"Cantabile を終了してから再接続してください。",L"Cantabile을 종료한 뒤 다시 연결하세요."));
  return;
 }
 bool running=stream!=nullptr;
 if(!initialized){
  state=tr(L"Finding devices…",L"機器を検索中…",L"장치 검색 중…");title();
  int rc=Pa_Initialize();
  if(rc<0)return failed(tr(L"Audio driver unavailable",L"ドライバーエラー",L"오디오 드라이버 초기화 실패"),rc);
  initialized=true;
 }
 enumerate();
 if(inputs.empty()||outputs.empty())return failed(tr(L"No usable input and output. Check your devices and microphone permissions.",L"入力・出力機器とマイクのアクセス許可を確認してください。",L"입출력 장치와 Windows 마이크 접근 권한을 확인하세요."));
 Route r{};
 bool known=findRoute(storedKey(),r);
 if(pick||!known){
  chosen=known?r:Route{};
  INT_PTR result=DialogBoxParamW(self,MAKEINTRESOURCEW(200),window,deviceProc,0);
  if(result!=IDOK){
   if(!stream){stop();state=tr(L"Choose audio devices",L"機器を選択",L"오디오 장치 선택 필요");title();report();}
   return;
  }
  r=chosen;
 }
 if(!r.valid()||!initialized)return;
 if(!Pa_GetDeviceInfo(r.in.device)||!Pa_GetDeviceInfo(r.out.device))return failed(tr(L"Device removed",L"機器が外れました",L"장치 연결이 끊겼습니다."));
 if(editor->calibrating)editor->leaveRoom();
 bool same=running&&current.key()==r.key()&&current.in.device==r.in.device&&current.out.device==r.out.device;
 bool quiet=same?muted.load():pick||!known||savedMute;
 if(stream){
  if(Pa_IsStreamActive(stream)>0)Pa_StopStream(stream);
  Pa_CloseStream(stream);stream=nullptr;
  engine->setActive(0);
 }
 muted=quiet;
 editor->scope.opened(engine->monitor);
 state=tr(L"Connecting…",L"接続中…",L"연결 중…");title();
 bool asio=r.in.api==3;
 // WASAPI callbacks align to one hop. Keep the same processing deadline.
 engine->latency=Delay;
 if(engine->setActive(1)!=kResultOk)return failed(tr(L"Check the student.bin file.",L"student.bin を確認してください。",L"student.bin 모델 파일을 확인하세요."));
 engine->setProcessing(1);
 sources[0]=r.in.index;targets[0]=r.out.index;targets[1]=r.out.index+1;
 source.channels=sources;target.channels=targets;
 readChannel=asio?0:r.in.index;writeCount=r.out.count;
 Port input{r.in.device,r.in.count,0x80000001UL,asio?128./48000.:Pa_GetDeviceInfo(r.in.device)->inLow,asio?&source:nullptr};
 Port output{r.out.device,r.out.count,0x80000001UL,asio?128./48000.:Pa_GetDeviceInfo(r.out.device)->outLow,asio?&target:nullptr};
 void* opened=nullptr;
 int rc=Pa_OpenStream(&opened,&input,&output,48000.,r.block(),3,audio,nullptr);
 if(rc<0)return failed(tr(L"Check 48 kHz, the selected channels and other audio apps.",L"48 kHz 設定、チャンネル、他のアプリを確認してください。",L"장치의 48 kHz 설정과 선택한 채널, 다른 앱의 장치 점유를 확인하세요."),rc);
 stream=opened;
 auto timing=Pa_GetStreamInfo(stream);
 if(!timing||timing->rate!=48000.)return failed(L"48 kHz");
 inMs=1000*timing->input;outMs=1000*timing->output;
 callbacks=0;xruns=0;bad=0;inputSeen=0;outputSeen=0;frames=0;
 rc=Pa_StartStream(stream);if(rc<0)return failed(tr(L"Could not start audio",L"オーディオ開始失敗",L"오디오 시작 실패"),rc);
 current=r;
 state=(asio?L"ASIO   ·   ":L"WASAPI   ·   ")+r.in.name+L"  /  "+r.in.label+L"  →  "+(asio?L"":r.out.name+L"  /  ")+r.out.label;
 Route unique;
 if(!findRoute(r.key(),unique)||!storeRoute()){
  // Ambiguous names must be selected again, never restored by index.
  auto file=routePath();
  if(auto f=_wfopen(file.c_str(),L"wb"))fclose(f);
  MessageBoxW(window,tr(L"Select the audio devices again next time. Check duplicate device names or folder access.",L"次回は機器を再選択してください。機器名の重複と保存先を確認してください。",L"다음 실행 때 장치를 다시 선택하세요. 장치명 중복 또는 설정 폴더 권한을 확인하세요."),L"MicFlow",MB_OK|MB_ICONWARNING);
 }
 title();report();
}
LRESULT CALLBACK mainProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 if(taskbarCreated&&m==taskbarCreated&&inTray){
  inTray=false;if(!addTray())restoreWindow();return 0;
 }
 switch(m){
 case WM_SIZE:
  if(wp==SIZE_MINIMIZED){
   if(!inTray&&addTray())ShowWindow(w,SW_HIDE);
  }else if(wp==SIZE_RESTORED)removeTray();
  break;
 case WM_APP+23:title();return 0;
 case WM_QUERYENDSESSION:if(!offline)save();return TRUE;
 case WM_POWERBROADCAST:
  if(wp==PBT_APMSUSPEND&&stream){resumeAudio=true;stop();state=tr(L"Suspended",L"停止中",L"절전 중");title();report();}
  if(wp==PBT_APMRESUMEAUTOMATIC&&resumeAudio&&current.valid()&&!stream)SetTimer(w,2,2500,nullptr);
  return TRUE;
 case 0x02E0: // WM_DPICHANGED
 case WM_DISPLAYCHANGE:{
  if(!window||!editor||!editor->hwnd||IsIconic(w))break;
  RECT box{};GetWindowRect(w,&box);
  if(m==0x02E0){windowDpi=HIWORD(wp);box=*reinterpret_cast<RECT*>(lp);}
  MONITORINFO monitor{sizeof monitor};
  GetMonitorInfoW(MonitorFromRect(&box,MONITOR_DEFAULTTONEAREST),&monitor);
  RECT frame{};borderFor(frame,DWORD(GetWindowLongPtrW(w,GWL_STYLE)));
  editor->setContentScaleFactor(panelScale(monitor.rcWork,frame));
  SetWindowPos(w,nullptr,box.left,box.top,0,0,SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSIZE);
  fitPanel();return 0;
 }
 case LayoutEvent:fitPanel();return 0;
 case TrayEvent:
  switch(LOWORD(lp)){
   case NIN_SELECT:case NIN_KEYSELECT:case WM_LBUTTONUP:restoreWindow();break;
   case WM_CONTEXTMENU:trayMenu();break;
  }
  return 0;
 case WM_COMMAND:{
  int id=LOWORD(wp);
  if(id==5){connect(true);}
  else if(id>=100&&id<107){
   if(!readPreset(id-100))MessageBoxW(w,tr(L"Check the preset file.",L"プリセットを確認してください。",L"프리셋 파일을 확인하세요."),L"MicFlow",MB_OK|MB_ICONWARNING);
  }else if(id==1&&(stream||offline)){
   muted=!muted.load();
   Route unique;
   if(!offline&&findRoute(current.key(),unique)&&!storeRoute()){
    if(muted){auto file=routePath();if(auto f=_wfopen(file.c_str(),L"wb"))fclose(f);}
    MessageBoxW(w,tr(L"Cannot save mute state.",L"ミュート状態を保存できません。",L"음소거 상태를 저장하지 못했습니다."),L"MicFlow",MB_OK|MB_ICONWARNING);
   }
   title();report();
  }else if(id==2)connect();
  else if(id==3)restoreWindow();
  else if(id==4)PostMessageW(w,WM_CLOSE,0,0);
  return 0;
 }
 case WM_TIMER:{
  if(wp==2){KillTimer(w,2);if(resumeAudio&&!stream&&current.valid()&&!storedKey().empty())connect();return 0;}
  static unsigned last=0;static int still=0;
  if(stream){
   unsigned now=callbacks.load();
   still=now==last?still+1:0;last=now;
   if(Pa_IsStreamActive(stream)!=1||still>=3){stop();state=tr(L"Disconnected · Reconnect",L"切断 · 再接続してください",L"연결 끊김 · 다시 연결하세요");title();still=0;}
   report();
  }
  return 0;
 }
 case WM_CLOSE:
  removeTray();KillTimer(w,1);KillTimer(w,2);
  stop();
  if(editor){editor->removed();editor->release();editor=nullptr;}
  if(!offline){state=tr(L"Closed",L"終了",L"종료");report();if(!save())MessageBoxW(w,tr(L"Could not save settings.",L"設定を保存できません。",L"설정을 저장하지 못했습니다."),L"MicFlow",MB_OK);}
  DestroyWindow(w);return 0;
 case WM_DESTROY:removeTray();PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,wp,lp);
}
#ifdef MICFLOW_STUDIO_TEST
#include "studioCheck.inc"
#endif
int check(){
 for(int j=0;j<=6;j++)if(!readPreset(j))return 41;
 if(engine->setActive(1)!=kResultOk)return 42;
 engine->setProcessing(1);
 auto f=_wfopen((folder+L"check.f32").c_str(),L"rb");
 float x[128]{},l[128]{},r[128]{},*in[]={x},*out[]={l,r};
 if(f){
  while(fread(x,sizeof x,1,f)==1)audio(in,out,128,nullptr,0,nullptr);
  fclose(f);
 }else{
  // Portable offline check. No microphone access, recordings or user state.
  engine->setParamNormalized(9,0);
  for(int i=0;i<375;i++){
   for(int k=0;k<128;k++)x[k]=.1f*std::sin(.036f*(i*128+k));
   audio(in,out,128,nullptr,0,nullptr);
  }
  engine->setParamNormalized(9,1);
 }
 if(outputSeen==0||bad||engine->stream->errors)return 44;
 auto before=outputSeen.load();
 muted=true;audio(in,out,128,nullptr,0,nullptr);muted=false;
 if(outputSeen!=before)return 45;
 RECT rc;GetClientRect(editor->hwnd,&rc);
 HDC dc=GetDC(window),mem=CreateCompatibleDC(dc);
 auto bmp=CreateCompatibleBitmap(dc,rc.right,rc.bottom);auto old=SelectObject(mem,bmp);
 SendMessageW(editor->hwnd,WM_PRINTCLIENT,(WPARAM)mem,PRF_CLIENT);
 int lit=0;
 for(int y=5;y<rc.bottom;y+=20)for(int x=5;x<rc.right;x+=20)if(GetRValue(GetPixel(mem,x,y))>90)lit++;
 SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(window,dc);
 state=L"offline · presets=7 · rendered="+std::to_wstring(lit);
 report();
#ifdef MICFLOW_STUDIO_TEST
 if(int rc=panelTest())return rc;
#endif
 return lit>10?0:46;
}
int run(PWSTR args){
 offline=wcsstr(args,L"--check")!=nullptr;
 wchar_t path[2048]{};GetModuleFileNameW(self,path,2048);folder=path;folder.resize(folder.rfind(L'\\')+1);
 if(int result=preflight())return result;
 auto dir=prefsDir();if(dir.empty())return 10;CreateDirectoryW(dir.c_str(),nullptr);local=dir+L"\\Lite24";
 if(!offline){
  for(auto ext:{L".ini",L".room"}){
   auto to=local+ext;
   if(GetFileAttributesW(to.c_str())==INVALID_FILE_ATTRIBUTES&&(wcscmp(ext,L".room")||GetFileAttributesW((local+L".state").c_str())==INVALID_FILE_ATTRIBUTES))
    CopyFileW((dir+L"\\Studio18"+ext).c_str(),to.c_str(),TRUE);
  }
 }
 engine=new Plugin;engine->initialize(nullptr);
 ProcessSetup config{offline?kOffline:kRealtime,kSample32,128,48000.};
 if(engine->setupProcessing(config)!=kResultOk)return 11;
 if(offline||!readPreset(-1)){
  bool imported=false;
  if(!offline&&GetFileAttributesW((local+L".state").c_str())!=INVALID_FILE_ATTRIBUTES){
   if(!CopyFileW((local+L".state").c_str(),(local+L".damaged-"+std::to_wstring(GetTickCount64())).c_str(),TRUE))return 24;
   MessageBoxW(nullptr,tr(L"Invalid settings were backed up. Using the factory preset.",L"設定を退避し、初期設定を読み込みます。",L"손상된 설정을 백업하고 기본값으로 시작합니다."),L"MicFlow",MB_OK|MB_ICONWARNING);
  }
  if(!offline&&GetFileAttributesW((local+L".state").c_str())==INVALID_FILE_ATTRIBUTES){
   auto own=local;local=dir+L"\\Studio18";
   imported=readPreset(-3)||readPreset(-2);local=own;
   if(!imported){auto path18=local;local=dir+L"\\Studio16";imported=readPreset(-2);local=path18;}
  }
  if(!imported&&!readPreset(0))return 12;
 }
 editor=static_cast<ui52::Editor*>(engine->createView("editor"));if(!editor)return 13;

 editor->openStage(1);
 taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
 smallIcon=(HICON)LoadImageW(self,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
 bigIcon=(HICON)LoadImageW(self,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED);
 if(!bigIcon||!smallIcon)return 16;
 WNDCLASSW wc{};wc.lpfnWndProc=mainProc;wc.lpszClassName=L"MicFlowStudio16";wc.hInstance=self;
 wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=bigIcon;
 if(!RegisterClassW(&wc))return 14;
 HMENU menu=CreateMenu(),list=CreatePopupMenu();
 for(int i=0;i<7;i++)AppendMenuW(list,MF_STRING,100+i,presets[i]);
 AppendMenuW(menu,MF_POPUP,(UINT_PTR)list,L"프리셋");
 AppendMenuW(menu,MF_STRING,5,L"Audio devices…");
 AppendMenuW(menu,MF_STRING,1,L"Mute output");
 AppendMenuW(menu,MF_STRING,2,L"다시 연결");
 RECT desk{};SystemParametersInfoW(SPI_GETWORKAREA,0,&desk,0);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
 HDC screen=GetDC(nullptr);windowDpi=GetDeviceCaps(screen,LOGPIXELSX);ReleaseDC(nullptr,screen);
 RECT border{};borderFor(border,style);
 float scale=panelScale(desk,border);
 editor->setContentScaleFactor(std::max(.5f,scale));ViewRect sz;editor->getSize(&sz);
 int width=sz.right+border.right-border.left,height=sz.bottom+border.bottom-border.top;
 window=CreateWindowExW(0,wc.lpszClassName,L"MicFlow Lite 2.4.1",style,(desk.right+desk.left-width)/2,(desk.bottom+desk.top-height)/2,width,height,nullptr,menu,self,nullptr);
 if(!window||editor->attached(window,"HWND")!=kResultOk)return 15;
 SendMessageW(window,WM_SETICON,ICON_SMALL,(LPARAM)smallIcon);
 SendMessageW(window,WM_SETICON,ICON_BIG,(LPARAM)bigIcon);
 int code=0;
 if(offline){code=check();SendMessageW(window,WM_CLOSE,0,0);}
 else{
  state=tr(L"Choose audio devices",L"機器を選択",L"오디오 장치 선택 필요");title();
  ShowWindow(window,SW_SHOW);UpdateWindow(window);
  if(!storedKey().empty())connect();else report();SetTimer(window,1,1500,nullptr);
  // Show the voice tab on request. Recording always requires a separate click.
  if(stream&&wcsstr(args,L"--setup-voice")){
   editor->chosenRoom=2;editor->calibrating=true;editor->invalidate();
  }
  MSG msg;
  while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
 }
 engine->terminate();engine->release();return code;
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR args,int){
 self=h;
 HANDLE single=CreateMutexW(nullptr,FALSE,wcsstr(args,L"--check")?L"Local\\MicFlowStudioCheck":L"Local\\MicFlowStudio16");
 if(!single||GetLastError()==ERROR_ALREADY_EXISTS){
  if(wcsstr(args,L"--check"))return 5;
  if(auto w=FindWindowW(L"MicFlowStudio16",nullptr)){
   wchar_t t[100]{};GetWindowTextW(w,t,100);
   if(!wcsncmp(t,L"MicFlow Lite 2.4",16))PostMessageW(w,WM_COMMAND,3,0);
   else MessageBoxW(nullptr,studio::tr(L"Exit the running version of MicFlow Studio from the tray first.",L"実行中の MicFlow Studio を終了してください。",L"트레이에서 기존 MicFlow Studio를 먼저 종료하세요."),L"MicFlow Lite 2.4.1",MB_OK|MB_ICONINFORMATION);
  }
  return 5;
 }
 using DpiFn=BOOL(WINAPI*)(HANDLE);
 auto dpi=(DpiFn)GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext");
 if(!dpi||!dpi((HANDLE)-4))SetProcessDPIAware();
 HRESULT hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 int code=0;
 try{code=studio::run(args);}catch(...){code=20;}
 if(studio::audioLibrary)FreeLibrary(studio::audioLibrary);
 if(code&&!studio::offline){
  auto msg=std::wstring(L"MicFlow Lite 2.4.1 · ")+std::to_wstring(code)+L"\n"+
   (code==12?L"Check Presets\\01 Broadcast.vstpreset":code==10?L"Check LOCALAPPDATA":L"Check model files, runtime and display settings.");
  if(!studio::startupError.empty()){
   int lang=readLanguage();
   msg=std::wstring(lang==2?L"필수 파일 또는 런타임을 확인하세요.":lang==1?L"必須ファイルとランタイムを確認してください。":L"Check the required file or runtime.")+L"\n\n"+studio::startupError;
  }
  MessageBoxW(nullptr,msg.c_str(),L"MicFlow",MB_OK|MB_ICONERROR);
 }
 if(SUCCEEDED(hr))CoUninitialize();
 CloseHandle(single);return code;
}
