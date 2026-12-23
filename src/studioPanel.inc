 // Standalone only. Basic controls edit the same processor used by the detailed view.
#include "tonePanel.inc"
 void statusButton(Panel& a,int id,bool by){
  auto text=routeState==0?tr(L"Devices…",L"機器設定",L"장치 선택"):
     routeState==2?tr(L"Unmute",L"ミュート解除",L"음소거 해제"):by?label(1):tr(L"Active",L"動作中",L"처리 중");
  button(a,770,19,120,36,routeState==1&&!by,id==1,text);
 }
 static constexpr int basicHeight=658;
 static constexpr int headerX(int k){return 413+k*98;}
 int modeHit(int x,int y)const{return inside(x,y,182,19,219,36)?(x<274?0:3):-1;}
 void showBasic(bool enable){
  finish();hover=-1;keyboard=menu=picking=false;
  if(calibrating)leaveRoom();
  rack=false;hotRow=-1;eqPage=false;basic=enable;chassisScale=0;changePage(-1);
  if(basic){std::copy(knobs,knobs+6,rows);selected=Count;}
#ifndef MICFLOW_VST3
  if(hwnd)SendMessageW(GetParent(hwnd),WM_APP+22,0,0);
#endif
 }
 void modeTabs(Panel& a){
  a.fill(182,19,219,36,well,4);
  int x[]={182,274,401};
  const wchar_t* names[]={tr(L"Basic",L"基本",L"기본"),tr(L"Effects",L"エフェクト",L"효과 설정")};
  int mode=rack?1:0;
  for(int k=0;k<2;k++){
   int w=x[k+1]-x[k];
   if(k==mode)a.fill(x[k]+2,22,w-4,30,langSel,3);
   a.label(x[k],19,w,36,names[k],k==mode?mint:sub,14,600,1);
  }
 }
 static constexpr int switches[5]={9,177,184,191,7};
 static constexpr int knobs[6]={Count,178,186,193,203,2};
 static constexpr int options[3]={0,5,10};
 int basicHit(int x,int y)const{
  if(rack)return rackHit(x,y);
  if(eqPage)return toneHit(x,y);
  for(int j=0;j<6;j++)if(inside(x,y,center(j)-69,354,138,169))return rows[j];
  for(int j=0;j<5;j++)if(inside(x,y,center(j)-65,322,j==4?273:130,32))return switches[j];
  for(int j=0;j<3;j++)if(inside(x,y,headerX(j),19,92,36))return options[j];
  return inside(x,y,770,19,120,36)?1:-1;
 }
 const wchar_t* simpleName(int id){
  switch(id){
   case Count:return tr(L"Room noise",L"生活音",L"생활 소음");
   case 203:return tr(L"Fixed gain",L"固定ゲイン",L"고정 증폭");
   case 9:return tr(L"Denoise",L"ノイズ除去",L"소음 제거");
   default:return label(id);
  }
 }
 void meters(Panel& a,bool by){
  auto& m=plugin->meter;
  a.fill(24,532,rack?864:695,38,well,4);
  static const wchar_t* names[]={L"GATE",L"COMP",L"AUTO",L"LIMIT"};
  for(int j=0;j<4;j++){
   int x=27+(rack?216:173)*j+(rack?20:0);
   float g=j<3?m.reduction[j].load():-20.f*std::log10(std::max(.00001f,1.f-m.limit.load()));
   bool on=value(switches[j+1])>.5&&!by;
   if(j!=2)g=-g;
   if(std::abs(g)<.05f)g=0;
   wchar_t reading[32];
   swprintf(reading,32,L"%+.1f dB",double(g));
   if(j)a.fill(x-(rack?20:0),538,1,26,edge);
   a.label(x+11,533,61,25,names[j],on?ink:muted,13,600,0,4);
   auto amount=routeState==0?L"—":on?(j==2&&!m.gainReady.load()?tr(L"Learning",L"測定中",L"측정 중"):reading):L"OFF";
   a.label(x+72,533,89,25,amount,on?(j==2?mint:amber):muted,13,600,2,4);
   a.fill(x+11,559,150,3,surface);
   int span=int(std::min(1.f,std::abs(g)/24.f)*150);
   if(routeState&&on&&span)a.fill(x+11,559,span,3,g>0?mint:amber);
  }
  if(!rack)for(int j=0;j<2;j++)button(a,734+j*81,533,75,36,plugin->slot==j,false,j?L"B":L"A");
 }
 void basicPanel(Panel& a,int id){
  if(rack){drawRack(a,id);return;}
  if(eqPage){tonePanel(a,id);return;}
  bool by=value(1)>.5,clean=value(9)>.5,limit=value(7)>.5;
  for(int j=0;j<3;j++){
   int i=options[j];button(a,headerX(j),19,92,36,value(i)>.5,id==i,simpleName(i),!by&&(i==10?limit:clean));
  }
  languageButton(a);
  statusButton(a,id,by);
  analyzer(a);
  for(int j=0;j<5;j++){
   int i=switches[j];button(a,center(j)-65,322,j==4?273:130,32,value(i)>.5,id==i,simpleName(i),!by);
  }
  for(int j=0;j<6;j++){
   int i=rows[j],x=center(j);bool active=i==id;
   bool enabled=!by&&value(switches[std::min(4,j)])>.5;
   COLORREF c=enabled?print:RGB(99,96,86);
   a.label(x-69,356,138,24,simpleName(i),c,16,700,1);
   dial(a,x,435,i,active);
   if(active)a.fill(x-14,514,28,2,enabled?oxide:c);
   bool editing=selected==i&&!input.empty();
   if(editing){a.fill(x-66,484,132,29,oxide,3);a.fill(x-65,485,130,27,ivory,2);}
   auto desc=num(i,value(i));
   if(i==186){wchar_t ratio[32];swprintf(ratio,32,L"%.1f:1",ctrl[i].plain(value(i)));desc=ratio;}
   if(i==203&&value(i)>0)desc=L"+"+desc;
   a.label(x-69,484,138,30,editing?input+L"│":desc,active&&enabled?oxide:c,16,700,1,4);
  }
  meters(a,by);
  a.fill(0,586,W,1,rule);a.fill(0,587,W,1,ivory);
  a.label(25,594,132,51,simpleName(id),print,16,700);
  a.fill(157,600,1,40,rule);
  auto tip=id==Count?tr(L"Sets the reduction target for typing, impacts, fans and other room noise.",L"キー音や衝撃音、ファンなどの生活音をまとめて調整します。",L"타건·충격·선풍기 등 생활 소음 11종의 감쇠 기준을 함께 조절합니다."):
   id==203?tr(L"Adds a fixed gain before the limiter. Peak level stays capped.",L"リミッターの直前で音量を一定量上げます。ピーク上限は変わりません。",L"리미터 직전에서 소리 전체를 일정하게 키웁니다. 최대 피크는 그대로 유지됩니다."):
   id==9?tr(L"Reduces background noise while keeping speech and natural reactions.",L"声や笑い声を残しながら周囲のノイズを抑えます。",L"주변 소음을 줄이고 목소리와 웃음 같은 자연스러운 반응을 살립니다."):item(id,3);
  auto note=by?tr(L"Bypassed · Peak protection off",L"バイパス中・ピーク制限なし",L"바이패스 중 · 피크 제한 해제"):
   (id==Count||id==5||id==0||id==9)&&!clean?tr(L"Turn on Denoise to apply.",L"ノイズ除去をオンにしてください。",L"소음 제거를 켜면 적용됩니다."):
   id==178&&value(177)<.5?tr(L"Turn on Gate to apply.",L"ゲートをオンにしてください。",L"게이트를 켜면 적용됩니다."):
   id==186&&value(184)<.5?tr(L"Turn on Compressor to apply.",L"コンプをオンにしてください。",L"컴프레서를 켜면 적용됩니다."):
   id==193&&value(191)<.5?tr(L"Turn on Auto Gain to apply.",L"自動ゲインをオンにしてください。",L"자동 증폭을 켜면 적용됩니다."):
   (id==203||id==2||id==7||id==10)&&!limit?tr(L"Turn on Limiter for fixed gain and peak protection.",L"リミッターをオンにすると固定ゲインとピーク制限が有効になります。",L"리미터를 켜면 고정 증폭과 최대 피크가 적용됩니다."):
   id==Count?tr(L"−20 dB uses the preset. More negative values reduce more noise.",L"−20 dB が基準です。値が低いほど強く抑えます。",L"−20 dB가 프리셋 기준입니다. 값이 낮을수록 더 강하게 줄입니다."):
   (id==191||id==193)&&routeState&&value(191)>.5&&!plugin->meter.gainReady.load()?tr(L"Learning your usual speech level. Speak normally.",L"いつもの声量で話してください。基準を測定中です。",L"평소 말소리를 기준으로 잡는 중입니다. 이때는 음량을 바꾸지 않습니다."):
   id==203&&value(191)>.5?tr(L"Automatic gain is also active.",L"自動ゲインも有効です。",L"자동 증폭도 함께 적용 중입니다."):
   !limit?tr(L"Limiter off · Peaks are not limited.",L"リミッターがオフです。",L"리미터 꺼짐 · 출력 피크가 제한되지 않습니다."):
   tr(L"Edit each processor in Effects",L"エフェクトで個別に調整できます。",L"효과 설정에서 각 효과를 따로 조절할 수 있습니다.");
  a.label(174,595,554,24,tip,print,15,500);
  a.label(174,620,554,23,note,oxide,14,500);
  a.fill(743,604,132,34,rule,3);a.fill(744,605,130,32,ivory,2);
  a.label(743,604,132,34,std::wstring(tr(L"Reset  ",L"初期値  ",L"기본값  "))+num(id,ctrl[id].norm(ctrl[id].initial)),print,14,500,1);
  if(calibrating)drawRoom(a);
  if(menu)languageList(a);
 }

#include "rack.inc"
