#include "language.h"
#include "micTake.h"
#include <memory>
#include <objidl.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <gdiplus.h>
#include <windowsx.h>
#include <string>
#include <algorithm>
namespace ui52 {
constexpr int W=912,Ht=700;
constexpr COLORREF ivory=RGB(244,241,227),print=RGB(35,36,33),oxide=RGB(154,53,21),rule=RGB(135,133,124);
constexpr COLORREF bg=RGB(26,28,25),surface=RGB(37,39,36),base=RGB(46,49,44),
 edge=RGB(77,79,71),ink=RGB(250,245,225),sub=RGB(214,215,197),muted=RGB(180,184,165),
 mint=RGB(202,231,163),amber=RGB(255,183,105),langSel=RGB(63,67,56);
constexpr COLORREF cutColor=RGB(216,114,55),well=RGB(19,23,21),shadow=RGB(7,9,8),grid=RGB(51,57,49);
// Resolve the installed typefaces once, outside the audio callback.
struct Typeface {
 const wchar_t* family[7]{};
 static int CALLBACK match(const LOGFONTW*,const TEXTMETRICW*,DWORD,LPARAM){return 0;}
 static const wchar_t* choose(HDC dc,const wchar_t* primary,const wchar_t* fallback){
  LOGFONTW lf{};lf.lfCharSet=DEFAULT_CHARSET;lstrcpynW(lf.lfFaceName,primary,LF_FACESIZE);
  return dc && EnumFontFamiliesExW(dc,&lf,match,0,0)==0?primary:fallback;
 }
 Typeface(){
  HDC dc=GetDC(nullptr);
  family[0]=choose(dc,L"Bahnschrift",L"Segoe UI");
  family[1]=choose(dc,L"Source Han Sans JP",L"Yu Gothic UI");
  family[2]=choose(dc,L"Noto Sans KR",L"Malgun Gothic");
  family[3]=family[0];family[4]=L"Consolas";
  family[5]=choose(dc,L"Source Han Sans JP Normal",family[1]);
  family[6]=choose(dc,L"Noto Sans KR Medium",family[2]);
  if(dc)ReleaseDC(nullptr,dc);
 }
};
#include "text52.inc"
struct Panel {
 HDC dc; float z; int language;const Typeface& fonts; TextSurface& text;
 int px(float a)const{return int(std::lround(z*a));}
 RECT box(int x,int y,int w,int h){return {px(x),px(y),px(x+w),px(y+h)};}
 void fill(int x,int y,int w,int h,COLORREF c,int r=0){
  if(w<=0||h<=0)return;
  auto rc=box(x,y,w,h);
  // Keep straight rules snapped to device pixels. Rounded shapes need coverage
  // at the corners, including the concentric layers of the status lamps.
  if(r<=0){
   auto brush=CreateSolidBrush(c);
   FillRect(dc,&rc,brush);DeleteObject(brush);return;
  }
  using namespace Gdiplus;
  Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
  g.SetPixelOffsetMode(PixelOffsetModeHalf);
  SolidBrush brush(Color(255,GetRValue(c),GetGValue(c),GetBValue(c)));
  float l=float(rc.left),t=float(rc.top),right=float(rc.right),bottom=float(rc.bottom);
  float diam=std::min(2*r*z,std::min(right-l,bottom-t));
  if(diam<=0)return;
  if(2*r>=w&&w==h){
   g.FillEllipse(&brush,l,t,right-l,bottom-t);return;
  }
  GraphicsPath path;
  path.AddArc(l,t,diam,diam,180.f,90.f);
  path.AddArc(right-diam,t,diam,diam,270.f,90.f);
  path.AddArc(right-diam,bottom-diam,diam,diam,0.f,90.f);
  path.AddArc(l,bottom-diam,diam,diam,90.f,90.f);
  path.CloseFigure();
  g.FillPath(&brush,&path);
 }
 void label(int x,int y,int w,int h,const std::wstring& msg,COLORREF c,int size=14,int bold=400,int align=0,int script=-1){
  int face=script<0?language:script;
  RECT rc=box(x,y,w,h);
  int height=std::max(1,px(size));
  if(text.draw(rc,msg,c,face,fonts.family[face],z*size,bold,align))return;
  // Keep the UI usable if Windows cannot allocate a DirectWrite surface.
  if(face==1&&bold<=500)face=5;
  if(face==2&&bold==500)face=6;
  HFONT f=nullptr;HGDIOBJ old=nullptr;
  for(;;){
   f=CreateFontW(-height,0,0,0,bold,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                 CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,fonts.family[face]);
   old=SelectObject(dc,f);
   SIZE extent{};GetTextExtentPoint32W(dc,msg.c_str(),int(msg.size()),&extent);
   if(extent.cx<=rc.right-rc.left-1||height<=px(11))break;
   SelectObject(dc,old);DeleteObject(f);--height;
  }
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);
  UINT flags=DT_NOPREFIX|DT_SINGLELINE|DT_VCENTER|(align==1?DT_CENTER:align==2?DT_RIGHT:DT_LEFT);
  DrawTextW(dc,msg.c_str(),-1,&rc,flags);
  SelectObject(dc,old);DeleteObject(f);
 }
};
static std::wstring number(int id,double n){
 wchar_t text[128];format52(id,n,text,128);
 if(ctrl[id].flag())return n>=.5?L"켜짐":L"꺼짐";
 std::wstring val(text);if(val.front()=='-')val.front()=0x2212;
 if((id==3||id==6)&&ctrl[id].plain(n)>0)val=L"+"+val;
 return val+L" "+ctrl[id].unit();
}
static int center(int r){return 91+143*r+(r>=4?10:0);}
static bool inside(int x,int y,int l,int t,int w,int h){return x>=l&&x<l+w&&y>=t&&y<t+h;}
struct Editor final:IPlugView,IPlugViewContentScaleSupport {
 std::atomic<uint32> refs{1};
 Typeface fonts;
 TextSurface textSurface;
 Plugin* plugin;IPlugFrame* frame=nullptr;
 HWND hwnd=nullptr;WNDPROC original=nullptr;
 float zoom=1;int selected=2,hover=-1,drag=-1;bool keyboard=false;
 std::array<double,Count> last{};
 std::wstring input;
 explicit Editor(Plugin* p):plugin(p){
  Gdiplus::GdiplusStartupInput args;
  if(Gdiplus::GdiplusStartup(&token,&args,nullptr)!=Gdiplus::Ok)throw 1;
  p->addRef();scope.opened(p->monitor);p->monitor.users.fetch_add(1);
 }
 ~Editor(){removed();if(chassis)DeleteObject(chassis);setFrame(nullptr);plugin->monitor.users.fetch_sub(1);plugin->release();if(token)Gdiplus::GdiplusShutdown(token);}
 uint32 addRef() override{return ++refs;}
 uint32 release() override{auto r=--refs;if(!r)delete this;return r;}
 tresult queryInterface(const TUID id,void** dest)override{
  if(!dest)return kInvalidArgument;*dest=nullptr;
  if(!memcmp(id,IPlugView_iid,16)||!memcmp(id,FUnknown_iid,16))*dest=static_cast<IPlugView*>(this);
  else if(!memcmp(id,IPlugViewContentScaleSupport_iid,16))*dest=static_cast<IPlugViewContentScaleSupport*>(this);
  if(!*dest)return kNoInterface;addRef();return kResultOk;
 }
#ifdef MICFLOW_STUDIO
 int routeState=1;
 bool basic=true;
#else
 static constexpr bool basic=false;
#endif
 double value(int id){
#ifdef MICFLOW_STUDIO
  if(id==Count)return plugin->noiseScale.load();
  if(id==ToneBase+9&&plugin->toneValues[8].load()<.5)return 0.;
  if(id>=ToneBase)return ctrl[id].norm(plugin->toneValues[id-ToneBase].load());
#endif
  return plugin->getParamNormalized(id);
 }
 int page=-1;bool picking=false;int pointed=0;
 int rows[6]={2,3,4,8,6,13};
 static int dynSwitch(int i){return 177+7*i;}
 int navHit(int x,int y)const{
  if(basic||y<580||y>=619||x<25||x>=890)return -1;
  return (x-25)/173;
 }
 void changePage(int i){
  page=i;picking=false;hover=-1;finish();
  constexpr int main[]={2,3,4,8,6,13};
  for(int j=0;j<6;j++)rows[j]=page==-1?main[j]:page<=-2?(page==-5?198:178+7*(-page-2))+j:idx(page)+j+1;
  selected=rows[0];invalidate();
 }
 int menuHit(int x,int y){return inside(x,y,32,82,848,222)?(x-32)/212+4*((y-82)/37):-1;}
 int hit(int x,int y){
#ifdef MICFLOW_STUDIO
  if(basic)return basicHit(x,y);
#endif
  if(picking)return -1;
  for(int r=0;r<6;r++)if(inside(x,y,center(r)-68,352,136,170))return rows[r];
  int opts[]={0,5,9};
  for(int r=0;r<3;r++)if(inside(x,y,headerX(r),19,92,36))return opts[r];
  if(inside(x,y,770,19,120,36))return 1;
  if(page< -1){
   if(inside(x,y,632,531,127,34))return 204;
   if(inside(x,y,323,319,125,32))return 177;
   if(inside(x,y,453,319,125,32))return 184;
   if(inside(x,y,583,319,125,32))return 191;
   return -1;
  }
  if(inside(x,y,323,319,124,32))return page<0?7:idx(page);
  if(page<0&&inside(x,y,452,319,128,32))return 10;
  if(page<0&&inside(x,y,583,319,127,32))return 14;
  if(inside(x,y,25,531,121,34))return 11;
  if(inside(x,y,151,531,112,34))return 12;
  if(inside(x,y,458,531,163,34))return 15;
  return -1;
 }
 void flip(int id){
  if(id==15){int chan=page<0?1:page+2;write(15,ctrl[15].norm(ctrl[15].plain(value(15))==chan?0:chan));return;}
  if(id==11&&value(11)<.5){
   write(5,1);write(idx(21),1);
  }
  if(id==12){
   if(plugin->meter.local.ui.registered.available()){
    auto prompt=tr(L"Delete both saved voice references? Noise, voice levels and reaction settings will remain.",
                   L"登録した小声と普通の声の特徴を削除しますか？ 音量や環境音、反応音の補正は残ります。",
                   L"저장된 작은 목소리와 평소 목소리의 특징을 지울까요? 음량·소음·반응음 보정은 유지됩니다.");
    if(MessageBoxW(hwnd,prompt,label(12),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
    auto next=plugin->meter.local.ui;
    next.registered={};
    if(!commitProfile(next)){calibrating=true;return;}
   }
   write(11,0);write(12,1-value(12));return;
  }
  if(id==7&&value(7)<.5)write(14,0);
  if(id==14&&value(14)<.5)write(7,0);
  if(id>=16&&id<177&&(id-16)%7==0&&value(id)<.5&&value(id+1)==0&&value(id+2)==0){
   write(id+1,ctrl[id+1].norm(-12));write(id+2,ctrl[id+2].norm(-6));
  }
  write(id,1-value(id));
 }
 void compare(int target){
  if(plugin->slot==target)return;
  finish();
  auto old=plugin->other;for(int i=0;i<Count;i++)old[i]=value(i);
  for(int i=0;i<Count;i++)if(i!=1&&i!=12&&i!=15){
   double next=plugin->other[i];plugin->other[i]=old[i];
   if(next!=value(i))write(i,next);
  }
#ifdef MICFLOW_STUDIO
  plugin->otherScale=plugin->noiseScale.exchange(plugin->otherScale);
  auto activeTone=plugin->getTone();plugin->setTone(plugin->altTone);plugin->altTone=activeTone;
#endif
#ifndef MICFLOW_VST3
  plugin->slot=target;invalidate();
#else
  plugin->slot=target;if(plugin->handler)plugin->handler->restartComponent(kParamValuesChanged);invalidate();
#endif
 }
 int shown(){return hover>=0&&drag<0&&!keyboard&&input.empty()?hover:selected;}
 void invalidate(){if(hwnd)InvalidateRect(hwnd,nullptr,FALSE);}
 void begin(int i){if(plugin->handler)plugin->handler->beginEdit(i);}
 void end(int i){if(plugin->handler)plugin->handler->endEdit(i);}
 void write(int id,double n,bool gesture=true){
  n=std::clamp(n,0.,1.);
#ifndef MICFLOW_VST3
#ifdef MICFLOW_STUDIO
  if(id==Count){plugin->noiseScale=n;invalidate();return;}
  if(id==ToneBase+9){
   // Match the displayed precision. A reading of 0.0% must always be dry.
   double amount=std::round(1000.*n)/10.;
   plugin->toneValues[9]=amount;
   plugin->toneValues[8]=amount>0.?1.:0.;
   invalidate();return;
  }
  if(id==ToneBase+8&&n>=.5&&plugin->toneValues[9].load()<=0.)
   plugin->toneValues[9]=50.;
  if(id>=ToneBase){plugin->toneValues[id-ToneBase]=ctrl[id].plain(n);invalidate();return;}
#endif
#else

#endif
  if(gesture)begin(id);
  plugin->setParamNormalized(id,n);
#ifndef MICFLOW_VST3
  if(plugin->handler)plugin->handler->performEdit(id,n);
#else
  if(plugin->handler)plugin->handler->performEdit(id,plugin->getParamNormalized(id));
#endif
  if(gesture)end(id);
  invalidate();
 }
 void reset(int id){write(id,ctrl[id].norm(ctrl[id].initial));}
 void finish(){
  input.clear();
  if(drag>=0){int id=drag;drag=-1;end(id);if(GetCapture()==hwnd)ReleaseCapture();}
  invalidate();
 }
 void nudge(int id,int step){
  const auto& c=ctrl[id];double v=c.plain(value(id));
  if(id==4&&step<0&&v<=30){write(id,0);return;}
  write(id,c.norm(v+(c.reverse()?-1:1)*step*(c.flag()||!(GetKeyState(VK_SHIFT)&0x8000)?1.:.1)));
 }
 double angle=0;int circleX=0;bool rotating=false;
 void grab(int id,int x,int y){
  for(int j=0;j<6;j++)if(rows[j]==id)circleX=center(j);
  fromValue=value(id);fromX=x;fromY=y;
  rotating=std::hypot(x-circleX,y-435)>=10.;
  angle=std::atan2(double(y-435),double(x-circleX));
 }
 void turn(int id,int x,int y){
  double fine=GetKeyState(VK_SHIFT)&0x8000?.1:1.;
#ifdef MICFLOW_STUDIO
  if(rack&&extraSlot(id)>=0)fromValue+=fine*(x-fromX)/73.;
  else if(!rack&&(id==ToneBase+9||id==ToneBase+10))fromValue+=fine*(x-fromX)/146.;
  else
#endif
  if(rotating){
   if(std::hypot(x-circleX,y-435)<8.)return;
   double a=std::atan2(double(y-435),double(x-circleX));
   double diff=std::remainder(a-angle,6.283185307179586);
   fromValue+=fine*diff/4.71238898038469;angle=a;
  }else fromValue+=fine*(x-fromX+fromY-y)/150.;
  fromX=x;fromY=y;fromValue=std::clamp(fromValue,0.,1.);
  auto& c=ctrl[id];write(id,c.norm(std::round(c.plain(fromValue)*10)/10),false);
 }
#include "desk.inc"
