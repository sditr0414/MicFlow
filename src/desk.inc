 int language=readLanguage(); bool unsaved=false;
 int fromX=0,fromY=0;
 double fromValue=0;
 Spectrum52 scope;
 ULONG_PTR token=0;
 const wchar_t* tr(const wchar_t* en,const wchar_t* ja,const wchar_t* ko)const{
  return language==1?ja:language==2?ko:en;
 }
 std::wstring num(int i,double v){
  if(ctrl[i].flag())return v>=.5?tr(L"On",L"オン",L"켜짐"):tr(L"Off",L"オフ",L"꺼짐");
  if(i==4&&v==0)return tr(L"Auto",L"自動",L"자동");
  if(i==2&&value(10)>.5){auto t=number(i,v);return t.substr(0,t.size()-4)+L"dBTP";}
  if(i>=16&&i<177&&(i-16)%7==6)return v<.25?tr(L"Low",L"低",L"낮음"):v>.75?tr(L"High",L"高",L"높음"):tr(L"Normal",L"標準",L"보통");
  return number(i,v);
 }
 int langHit(int x,int y)const{return menu&&inside(x,y,590,65,159,123)?(y-65)/41:-1;}
 void changeLanguage(int next){
  menu=false;language=next;unsaved=!saveLanguage(next);hover=-1;finish();invalidate();
#ifdef MICFLOW_STUDIO
#ifndef MICFLOW_VST3
  if(hwnd)SendMessageW(GetParent(hwnd),WM_APP+23,0,0);
#endif
#endif
 }
#include "metal.inc"
#include "analyzer.inc"
#include "tips.inc"
#include "fitpanel.inc"
#ifdef MICFLOW_STUDIO
#include "studioPanel.inc"
#endif
 void paint(HDC dc){
  Panel a{dc,zoom,language,fonts,textSurface};int id=shown();auto& info=ctrl[id];
  for(int i=0;i<Count;i++)last[i]=value(i);
  auto name=[&](int i){return label(i);};
  backdrop(a);
  a.label(62,14,117,46,L"MicFlow",print,28,700,0,3);
#ifdef MICFLOW_STUDIO
  modeTabs(a);
  if(basic){basicPanel(a,id);return;}
#else
  a.fill(173,25,1,23,rule);
  a.label(188,19,138,36,L"BROADCAST 1.6",print,15,600,0,3);
#endif
  int opts[]={0,5,9};bool by=value(1)>.5,advanced=!by&&value(9)>.5,tracking=advanced&&value(5)>.5;
  COLORREF dormant=RGB(98,95,85);languageButton(a);
  for(int j=0;j<3;j++){int i=opts[j];button(a,headerX(j),19,92,36,value(i)>.5,i==id,name(i),i==9?!by:advanced);}

#ifdef MICFLOW_STUDIO
  statusButton(a,id,by);
#else
  button(a,770,19,120,36,!by,id==1,by?name(1):tr(L"Active",L"動作中",L"처리 중"));
#endif
  analyzer(a);
  auto output=tr(L"Output",L"出力",L"출력");
  auto cat=page<0?tr(L"Events · Lab",L"音の種類 · 試験",L"소리별 설정 · 실험"):cats[language][page];
  button(a,22,319,96,32,page==-1,false,output);a.fill(124,319,192,32,base,4);
  a.label(137,319,154,32,cat,ivory,15,500);a.label(290,319,22,32,L"▾",amber,16,500,1);
  auto& m=plugin->meter;
  if(page< -1){
   for(int j=0;j<3;j++){
    int k=dynSwitch(j);
    button(a,323+j*130,319,125,32,value(k)>.5,id==k,name(k),!by);
   }
  }else if(page==-1){
   button(a,323,319,124,32,value(7)>.5,id==7,name(7),!by);
   button(a,452,319,128,32,value(10)>.5,id==10,name(10),value(7)>.5&&!by);
   button(a,583,319,127,32,value(14)>.5,id==14,name(14),!by);
  }else{
   bool active=advanced&&(page!=21||value(5)>.5);
   button(a,323,319,124,32,value(idx(page))>.5,id==idx(page),name(idx(page)),active);
   double envelopeDb=20*log10(std::max(.001f,1-m.cut[page].load()));
   wchar_t t[90];swprintf(t,90,L"LAB    %ls  %.0f%%     %ls  %.1f dB",tr(L"Score",L"検出",L"감지"),m.confidence[page].load()*100,tr(L"Env",L"抑制",L"감쇠 추정"),envelopeDb>-.05?0.:envelopeDb);
   a.label(456,319,277,32,t,print,14,500,1);
  }
  for(int j=0;j<2;j++)button(a,742+j*75,319,72,32,plugin->slot==j,false,j?L"B":L"A");
  for(int r=0;r<6;r++){
   int i=rows[r],x=center(r);bool active=i==id;
   bool effective=page<0?(i==3?!by:i==2||i==4?value(7)>.5&&!by:advanced):advanced&&value(idx(page))>.5&&(page!=21||value(5)>.5);
   if(page< -1){
    int control=page==-5?(i==198?177:i==199||i==200?184:i==203?7:-1):dynSwitch(-page-2);
    effective=!by&&(control<0||value(control)>.5);
   }
   auto textInk=effective?print:dormant;
   a.label(x-70,354,140,24,name(i),textInk,16,700,1);
   dial(a,x,435,i,active);
   if(active)a.fill(x-12,515,24,2,effective?oxide:dormant);
   if(selected==i&&keyboard&&!input.empty()){
    a.fill(x-65,484,130,29,oxide,3);a.fill(x-64,485,128,27,ivory,2);
   }
   a.label(x-69,484,138,30,(selected==i&&!input.empty())?input+L"│":num(i,value(i)),active&&effective?oxide:textInk,16,700,1,4);
  }

  if(page< -1){
   for(int j=0;j<3;j++){
    int x=25+202*j;float q=m.reduction[j].load();
    wchar_t text[56];swprintf(text,56,L"%ls  %+.1f dB",j==0?L"GATE":j==1?L"COMP":L"AUTO",fabsf(q)<.05f?0.f:j==2?q:-q);
    a.fill(x,531,193,34,well,3);
    a.label(x+9,532,173,23,text,value(dynSwitch(j))>.5&&!by?ivory:muted,13,600,1,4);
    a.fill(x+9,556,174,3,surface);
    int span=int(std::clamp(fabsf(q)/24.f,0.f,1.f)*174);
    a.fill(x+9,556,span,3,j==2?mint:amber);
   }
  }else{

  button(a,25,531,121,34,value(11)>.5,id==11,name(11),tracking);
  button(a,151,531,112,34,false,id==12,name(12),tracking);
  int st=m.speaker;
  a.label(266,531,184,34,!tracking?tr(L"All voices",L"全話者",L"모든 화자"):st==5?tr(L"Registered",L"登録済み",L"등록 음성 고정"):st==3?tr(L"Locked",L"固定中",L"고정됨"):st==2?tr(L"Tracking",L"追跡中",L"추적 중"):st==4?tr(L"Holding",L"待機中",L"기억 유지"):tr(L"Learning",L"認識中",L"파악 중"),print,14,500,1);
  button(a,458,531,163,34,value(15)>0,id==15,m.aux?name(15):tr(L"Aux offline",L"出力未接続",L"보조 출력 미연결"),m.aux&&!by);
  }
  wchar_t level[100];auto db=[](float x){return 20*log10(std::max(1.e-5f,x));};
  swprintf(level,100,L"IN %.1f   OUT %.1f   GR %.1f",db(m.pre),db(m.peak),db(1-m.limit.load()));
  if(page< -1)button(a,632,531,127,34,value(204)>.5,id==204,name(204),advanced);
  if(page< -1){
   wchar_t gr[40];swprintf(gr,40,L"GR %.1f dB",std::max<float>(0.f,-db(1-m.limit.load())));
   a.label(764,531,126,34,gr,print,13,600,1,4);
  }else a.label(626,530,264,36,level,print,14,600,1,4);
  const wchar_t* tabs[]={tr(L"Output / Limit",L"出力・制限",L"출력 · 리미터"),name(177),name(184),name(191),tr(L"Fine controls",L"詳細設定",L"세부 설정")};
  a.fill(25,580,865,39,well,4);
  for(int j=0;j<5;j++){
   int x=25+j*173;bool selectedTab=page==-(j+1);
   if(selectedTab)a.fill(x+3,583,167,33,langSel,3);
   else if(j)a.fill(x,588,1,23,RGB(70,72,65));
   a.label(x,581,173,36,tabs[j],selectedTab?mint:ink,15,600,1);
   if(j<=3&&value(j?dynSwitch(j-1):7)>.5&&!by)a.fill(x+12,597,6,6,amber,3);
  }
  a.fill(0,628,W,1,rule);a.fill(0,629,W,1,ivory);
  a.label(25,drag>=0?639:636,130,drag>=0?25:52,name(id),print,15,700);
  if(drag>=0)a.label(25,662,125,20,tr(L"Shift · Fine",L"Shift · 微調整",L"Shift · 미세 조정"),oxide,14,500);
  a.fill(160,643,1,38,rule);
  a.label(174,638,558,24,item(id,3),print,15,500);
  auto note=unsaved?tr(L"Language not saved",L"保存エラー",L"언어 저장 실패"):by?tr(L"Bypassed · Peak protection off",L"バイパス中 · ピーク制限なし",L"바이패스 중 · 피크 제한 해제"):page==21&&!tracking?tr(L"Enable Focus",L"話者優先を有効にしてください",L"화자 집중을 켜야 적용됩니다."):page>=0?tr(L"Experimental · A target cut applies only to the detected share.",L"試験機能 · 検出した成分だけを抑えます。",L"실험 기능 · 감쇠량은 감지한 성분에만 적용됩니다."):value(14)>.5?tr(L"External limiter required",L"後段のリミッターを使用",L"외부 제한 · 다음 단계에 리미터가 필요합니다."):value(7)>.5?tr(L"Internal limiter",L"内蔵リミッター",L"내장 리미터 사용 중"):tr(L"No peak protection",L"制限なし",L"피크 제한 꺼짐");
  if(page< -1&&!by&&!unsaved)note=page==-5?tr(L"Shared dynamics controls",L"ダイナミクス共通設定",L"게이트와 컴프레서, 증폭에 쓰는 세부 설정입니다."):value(dynSwitch(-page-2))>.5?item(dynSwitch(-page-2),3):tr(L"Off · Settings are retained.",L"オフ・設定は保持されます。",L"꺼짐 · 이 효과를 켜면 적용됩니다.");
  a.label(174,662,558,23,note,oxide,14,500);
  a.fill(743,646,132,34,rule,3);a.fill(744,647,130,32,ivory,2);
  a.label(743,646,132,34,std::wstring(tr(L"Reset  ",L"初期値  ",L"기본값  "))+num(id,info.norm(info.initial)),print,14,500,1);
  if(picking){
   a.fill(29,79,854,228,well,4);
   for(int k=0;k<24;k++){
    int x=32+k%4*212,y=82+k/4*37;
    a.fill(x,y,210,35,k==page?langSel:surface,2);
    a.label(x+14,y,185,35,k==23?output:cats[language][k],k==23?ink:k<10?mint:amber,15,500);
   }
  }
  if(calibrating)drawRoom(a);
  if(menu)languageList(a);
 }
#include "view.inc"
