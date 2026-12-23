// Standalone signal chain. Row selection and power are deliberately separate.
 bool rack=false,showReference=false;
 static constexpr int rackHeader(int x,int y){
  return x>=430&&x<692&&y>=19&&y<55?(x<544?0:1):-1;
 }
 const wchar_t* reference(int r)const{
  static const wchar_t* names[]={L"TDR Nova 1",L"RX 10 Voice De-noise + Clear",L"ATKExpander",L"TDR Kotelnikov",L"",L"TDR Nova 2",L"ReverbSolo",L"LoudMax 2"};
  return r==4?tr(L"Added in MicFlow",L"MicFlow で追加",L"MicFlow에서 추가한 기능"):names[r];
 }
 int rackLink(int x,int y)const{
  if(effect!=1)return -1;
  if(inside(x,y,604,416,99,36))return 2;
  if(inside(x,y,710,416,160,36))return 0;
  return -1;
 }
 int effect=1,hotRow=-1;
 static constexpr int T=ToneBase;
 struct Stage {int power;int knobs[6];int aux[3];int flags[3];};
 static constexpr Stage stages[]={
  {T+6,{T,T+1},{},{}},
  {9,{Count,6,8},{idx(21)+1,idx(21)+2},{0,5,11}},
  {177,{178,179,180,181,182,183},{198,201,202},{204}},
  {184,{185,186,187,188,189,190},{199,200,201},{}},
  {191,{192,193,194,195,196,197},{},{}},
  {T+7,{T+2,T+3,T+4,T+5},{},{}},
  {T+8,{T+9,T+10},{},{}},
  {7,{203,3,2,4},{},{10,14}}
 };
 // Zero is also the masking switch. Use explicit counts for the flag list.
 static constexpr int flagCounts[]={0,3,1,0,0,0,0,2};
 static int rowX(int r){return 24+(r/4)*435;}
 static int rowY(int r){return 77+(r%4)*57;}
 static int rackRow(int x,int y){
  for(int i=0;i<8;i++)if(inside(x,y,rowX(i),rowY(i),429,55))return i;
  return -1;
 }
 void openStage(int r){
  if(r<0||r>7)return;
  showBasic(true);rack=true;effect=r;hotRow=-1;
  std::copy_n(stages[r].knobs,6,rows);
  selected=rows[0];invalidate();
 }
 const wchar_t* stageName(int r)const{
  switch(r){
   case 0:return tr(L"Input EQ",L"入力 EQ",L"입력 EQ");
   case 1:return tr(L"Noise reduction",L"ノイズ除去",L"소음 제거");
   case 2:return tr(L"Gate / Expander",L"ゲート・エキスパンダー",L"게이트 · 익스팬더");
   case 3:return tr(L"Compressor",L"コンプレッサー",L"컴프레서");
   case 4:return tr(L"Auto gain",L"自動ゲイン",L"자동 증폭");
   case 5:return tr(L"Output EQ",L"出力 EQ",L"출력 EQ");
   case 6:return tr(L"Reverb",L"リバーブ",L"리버브");
   default:return tr(L"Gain / Limiter",L"ゲイン・リミッター",L"고정 증폭 · 리미터");
  }
 }
 const wchar_t* role(int r)const{
  switch(r){
   case 0:return tr(L"Cut rumble and clear up muddy vocals",L"低い振動や声のこもりを抑える",L"바닥 진동과 목소리의 먹먹한 저음을 줄입니다.");
   case 1:return tr(L"Reduce room noise and background voices",L"生活音や周囲の話し声を抑える",L"생활 소음과 주변 사람의 말소리를 줄입니다.");
   case 2:return tr(L"Lower quiet sounds between phrases",L"言葉の合間に残る小さな音を抑える",L"말 사이에 남는 작은 소리를 낮춥니다.");
   case 3:return tr(L"Tame loud speech and sudden shouts",L"大きな声を抑え、声量の差を縮める",L"큰 목소리를 눌러 평소 말소리와 차이를 좁힙니다.");
   case 4:return tr(L"Follow gradual changes in speaking level",L"マイクとの距離による音量差を補う",L"마이크와 거리가 바뀔 때 음량을 서서히 맞춥니다.");
   case 5:return tr(L"Shape vocal presence and brightness",L"声の明瞭さと明るさを整える",L"발음의 선명도와 고음의 밝기를 조절합니다.");
   case 6:return tr(L"Add a short room tail to the voice",L"声に短い残響を加えて奥行きを出す",L"목소리에 짧은 잔향을 더해 공간감을 줍니다.");
   default:return tr(L"Boost the signal and cap peak level",L"音量を上げ、ピークに上限を設ける",L"전체 소리를 키우고 피크가 상한을 넘지 않게 합니다.");
  }
 }
 const wchar_t* fxLabel(int i){
  if(i==idx(21)+1)return tr(L"Voices · gaps",L"周囲の声・無言時",L"주변 음성 · 말 사이");
  if(i==idx(21)+2)return tr(L"Voices · overlap",L"周囲の声・発話時",L"주변 음성 · 발화 중");
  if(i==3)return tr(L"Output trim",L"出力調整",L"출력 미세 조정");
  if(i>=T)return toneLabel(i);
  return simpleName(i);
 }
 std::wstring fxNum(int i,double n){
  auto v=num(i,n);
  if(i==179||i==186){wchar_t s[32];swprintf(s,32,L"%.1f:1",ctrl[i].plain(n));return s;}
  if((i==203||i==190||i==202||i>=T+1&&i<=T+5)&&ctrl[i].plain(n)>.049)v=L"+"+v;
  return v;
 }
 std::wstring summary(int r){
  auto v=[&](int i){return fxNum(i,value(i));};
  switch(r){
   case 0:return v(T);
   case 1:return v(Count);
   case 2:return v(178);
   case 3:return v(186);
   case 4:return v(192);
   case 5:return tr(L"4 bands",L"4 バンド",L"4밴드");
   case 6:return v(T+9);
   default:return v(203)+L" / "+v(2);
  }
 }
 int extraSlot(int id)const{
  for(int k=0;k<3;k++)if(id>0&&stages[effect].aux[k]==id)return k;
  return -1;
 }
 int rackHit(int x,int y)const{
  if(inside(x,y,770,19,120,36))return 1;
  int r=rackRow(x,y);
  if(r>=0)return x>=rowX(r)+357?stages[r].power:-1;
  const auto& g=stages[effect];
  for(int k=0;k<flagCounts[effect];k++)
   if(inside(x,y,325+k*130,319,125,33))return g.flags[k];
  for(int k=0;k<6;k++)if(rows[k]&&inside(x,y,center(k)-69,353,138,168))return rows[k];
  for(int k=0;k<3;k++)if(g.aux[k]&&inside(x,y,24+k*290,529,283,43))return g.aux[k];
  if(effect==1&&inside(x,y,604,529,283,43))return 12;
  return -1;
 }
 void rackTab(int step){
  int ids[22],n=0;
  for(int i:rows)if(i)ids[n++]=i;
  const auto& g=stages[effect];
  for(int i:g.aux)if(i)ids[n++]=i;
  for(int i=0;i<flagCounts[effect];i++)ids[n++]=g.flags[i];
  if(effect==1)ids[n++]=12;
  ids[n++]=g.power;ids[n++]=1;
  int p=0;while(p<n&&ids[p]!=selected)++p;
  selected=ids[(p+n+step)%n];invalidate();
 }
 bool fxEnabled(int i){
  if(value(1)>.5)return false;
  if(i==3||i==14||i==202)return true;
  for(auto& stage:stages)if(i==stage.power)return value(i)>.5;
  if(i==201)return value(177)>.5||value(184)>.5||value(191)>.5;
  if(i==204&&value(9)<.5)return false;
  if(i==11||i==idx(21)+1||i==idx(21)+2)
   if(value(5)<.5||value(idx(21))<.5)return false;
  return value(stages[effect].power)>.5;
 }

 // Preview on the GUI thread with a separate copy of the actual tone filters.
 // Cache 5 ms energy windows for the wet-only impulse, never microphone data.
 ToneValues plotted{};
 int plotMode=-1;
 float traceDb[192]{};
 void plotResponse(Panel& a,int left,bool active){
  const int w=887-left;
  bool tail=effect==6;
  if(tail&&!active){
   a.fill(left,361,w,149,well,5);
   a.label(left+16,399,w-32,32,tr(L"Reverb off",L"リバーブ オフ",L"리버브 꺼짐"),ink,17,600,1);
   a.label(left+16,435,w-32,28,tr(L"Other effects keep their settings",L"ほかの設定は変わりません",L"다른 효과는 그대로 적용됩니다."),sub,14,500,1);
   return;
  }
  auto values=plugin->getTone();
  if(effect!=plotMode||values!=plotted){
   plotted=values;plotMode=effect;
   auto sim=std::make_unique<StudioTone>();
   values[8]=1;sim->setup(values.data());
   for(int j=0;j<192;j++){
    if(tail){
     double e=0;
     for(int k=0;k<240;k++){
      double t=sim->room.step(j==0&&k==0?1.f:0.f,float(sim->smooth[10]))*sim->smooth[9];
      e+=t*t;
     }
     traceDb[j]=float(10*log10(e+1e-18));
    }else{
     double angle=6.283185307179586*20*pow(1000.,j/191.)/48000.;
     double c=cos(angle),s=sin(angle);
     auto mag=[&](double b0,double b1,double b2){
      double x=b0+b1*c+b2*(2*c*c-1),y=b1*s+2*b2*s*c;
      return x*x+y*y;
     };
     double g=effect==0?1:sim->postTrim*sim->postTrim;
     for(int h=effect==0?0:2;h<(effect==0?2:6);h++){
      auto& f=sim->filters[h];g*=mag(f.b0,f.b1,f.b2)/mag(1,f.a1,f.a2);
     }
     traceDb[j]=float(10*log10(g+1e-18));
    }
   }
  }
  a.fill(left,361,w,149,well,5);
  a.label(left+13,364,w-26,26,tail?tr(L"Reverb decay",L"残響の減衰",L"잔향 감쇠"):tr(L"EQ response",L"周波数特性",L"주파수 응답"),active?mint:muted,14,600);
  a.label(left+w-102,364,90,26,active?L"dB":tr(L"Preview",L"プレビュー",L"미리보기"),muted,13,500,2);
  int x=left+43,span=w-76;
  for(int k=0;k<=2;k++){
   a.fill(x,398+k*40,span,1,k==1?edge:grid);
   a.label(left+3,388+k*40,33,20,std::to_wstring(tail?-20-50*k:15-15*k),muted,12,500,2,4);
  }
  for(int k=0;k<=3;k++){
   int u=x+span*k/3;a.fill(u,398,1,81,grid);
   const wchar_t* hz[]={L"20",L"200",L"2k",L"20k"};
   a.label(u-25,482,50,23,tail?std::to_wstring(k*320)+(k==3?L" ms":L""):hz[k],muted,12,500,1,4);
  }
  using namespace Gdiplus;
  Graphics g(a.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.ScaleTransform(zoom,zoom);
  Color c=active?Color(255,203,231,161):Color(255,167,166,150);
  Pen pen(c,1.9f); Pen bar(Color(150,228,156,85),1.5f);
  PointF pts[192];
  for(int k=0;k<192;k++){
   float h=std::clamp(tail?(traceDb[k]+120)/100:(traceDb[k]+15)/30,0.f,1.f);
   pts[k]=PointF(x+span*k/191.f,478-80*h);
   if(active&&tail&&h>0)g.DrawLine(&bar,pts[k],PointF(pts[k].X,478));
  }
  g.DrawLines(&pen,pts,192);
 }
 void drawRack(Panel& a,int id){
  bool by=value(1)>.5;
  auto& m=plugin->meter;
  languageButton(a);statusButton(a,id,by);
  a.fill(430,19,262,36,well,4);
  a.fill(showReference?545:432,22,showReference?145:111,30,langSel,3);
  a.label(430,19,114,36,tr(L"Functions",L"機能説明",L"기능 설명"),showReference?sub:mint,14,600,1);
  a.label(544,19,148,36,tr(L"Cantabile plug-ins",L"元のプラグイン",L"기존 플러그인"),showReference?mint:sub,14,600,1);
  a.fill(18,71,876,240,print,6);a.fill(21,74,870,234,well,4);
  a.fill(455,83,1,216,edge);
  for(int r=0;r<8;r++){
   int x=rowX(r),y=rowY(r),p=stages[r].power;
   bool sel=r==effect,on=value(p)>.5;
   if(sel||r==hotRow)a.fill(x,y,429,55,sel?langSel:base,4);
   if(!sel&&r%4)a.fill(x+10,y-1,408,1,grid);
   a.label(x+5,y,35,54,L"0"+std::to_wstring(r+1),sel?amber:muted,15,600,1,4);
   a.label(x+45,y+3,172,24,stageName(r),sel?mint:ink,16,700);
   a.label(x+217,y+4,129,23,summary(r),on&&!by?amber:muted,14,600,2,4);
   a.label(x+45,y+26,304,25,showReference?reference(r):role(r),showReference?ink:sub,showReference?15:14,showReference?500:400);
   a.fill(x+357,y+11,65,33,id==p?ink:on&&!by?mint:edge,5);
   a.fill(x+358,y+12,63,31,on&&!by?langSel:well,4);
   a.fill(x+367,y+24,7,7,on&&!by?mint:muted,4);
   a.label(x+377,y+11,41,33,on?tr(L"ON",L"オン",L"켜짐"):tr(L"OFF",L"オフ",L"꺼짐"),on&&!by?mint:sub,14,600,1);
  }
  const auto& g=stages[effect];bool active=!by&&value(g.power)>.5;
  a.label(25,317,272,36,stageName(effect),print,20,700);
  if(!flagCounts[effect]){
   auto detail=effect==0?tr(L"Before noise reduction",L"ノイズ除去の前",L"소음 제거 전 저역 정리"):
    effect==5?tr(L"After auto gain · Before reverb",L"自動ゲインの後・リバーブの前",L"자동 증폭 후 · 리버브 전"):
    effect==6&&!active?tr(L"Dry",L"残響なし",L"잔향 없음"):effect==6?tr(L"First reflection at 75 ms",L"初期反射  75 ms",L"첫 반사음  75 ms"):
    effect==3?tr(L"Peak control · Makeup follows compression",L"圧縮後にメイクアップを適用",L"압축 후 보상 게인 적용"):
    tr(L"Long-term level correction",L"長期的な音量補正",L"장기 음량 보정");
   a.label(282,319,430,32,showReference?role(effect):detail,print,14,500,2);
  }
  for(int k=0;k<flagCounts[effect];k++){
   int i=g.flags[k];button(a,325+k*130,319,125,33,value(i)>.5,id==i,label(i),fxEnabled(i));
  }
  for(int j=0;j<2;j++)button(a,742+j*75,319,72,32,plugin->slot==j,false,j?L"B":L"A");
  for(int j=0;j<6&&rows[j];j++){
   int i=rows[j],x=center(j);bool hot=i==id;
   auto c=fxEnabled(i)?print:RGB(97,94,84);
   a.label(x-69,356,138,24,fxLabel(i),c,16,700,1);
   dial(a,x,435,i,hot);
   bool editing=selected==i&&!input.empty();
   if(editing)a.fill(x-64,485,128,27,ivory,2);
   a.label(x-69,484,138,30,editing?input+L"│":fxNum(i,value(i)),hot?oxide:c,16,700,1,4);
   if(hot)a.fill(x-14,514,28,2,oxide);
  }
  if(effect==0||effect==6)plotResponse(a,319,active);
  if(effect==5)plotResponse(a,606,active);
  if(effect==1||effect==7){
   int left=effect==1?461:606;
   a.fill(left,361,887-left,149,well,4);
   auto line=[&](int k,const wchar_t* l,std::wstring v){
    a.label(left+16,370+k*44,130,42,l,sub,15,500);
    a.label(left+147,370+k*44,887-left-178,42,v,active?mint:muted,16,600,2);
    if(k<2)a.fill(left+16,413+k*44,887-left-32,1,grid);
   };
   if(effect==1){
    int st=m.speaker;
    line(0,label(5),!active||value(5)<.5||value(idx(21))<.5?tr(L"Off",L"オフ",L"꺼짐"):!routeState?L"—":st==5?tr(L"Registered voice",L"登録話者に固定",L"등록 음성 고정"):st==3?tr(L"Locked",L"固定中",L"고정됨"):st==2?tr(L"Tracking",L"追跡中",L"추적 중"):st==4?tr(L"Holding",L"待機中",L"기억 유지"):tr(L"Learning",L"認識中",L"파악 중"));

    a.label(left+16,414,130,42,tr(L"Calibration",L"マイク補正",L"마이크 보정"),sub,15,500);
    bool enabled=m.local.ui.enabled&&m.local.ui.slots;
    button(a,604,416,99,34,enabled,false,enabled?tr(L"On",L"オン",L"켜짐"):tr(L"Off",L"オフ",L"꺼짐"),active);
    a.fill(710,416,160,36,base,3);
    a.label(710,416,160,36,tr(L"Record…",L"録音設定…",L"녹음 설정…"),ink,15,500,1);
    a.fill(left+16,457,887-left-32,1,grid);
#ifdef MICFLOW_SAVED_VOICE
    line(2,tr(L"Voice profile",L"登録音声",L"목소리 등록"),m.local.ui.registered.available()?tr(L"Soft + normal",L"小声・普通の声",L"작은 목소리 + 평소 목소리"):tr(L"Not registered",L"未登録",L"미등록"));
#else
    line(2,fxLabel(Count),active?fxNum(Count,value(Count)):tr(L"Off",L"オフ",L"꺼짐"));
#endif
   }else{
    wchar_t t[28];swprintf(t,28,L"%.1f dB",std::abs(20.*log10(std::max(.00001f,1.f-m.limit.load()))));
    line(0,fxLabel(203),active?fxNum(203,value(203)):L"—");
    line(1,fxLabel(2),active?fxNum(2,value(2)):L"—");
    line(2,tr(L"Peak reduction",L"ピーク抑制",L"피크 감쇠"),routeState&&active?t:L"—");
   }
  }
  if(!g.aux[0]){
   meters(a,by);
  }else{
   for(int k=0;k<3&&g.aux[k];k++){
    int i=g.aux[k],x=24+290*k;
    bool hot=i==id;
    a.fill(x,529,283,43,well,4);
    a.label(x+9,529,111,43,fxLabel(i),hot?mint:ink,14,600);
    a.fill(x+122,549,73,4,edge,2);
    int n=int(std::lround(value(i)*73));
    a.fill(x+122,549,n,4,fxEnabled(i)?amber:muted,2);
    a.fill(x+118+n,542,9,18,ivory,2);
    a.label(x+200,529,76,43,selected==i&&!input.empty()?input+L"│":fxNum(i,value(i)),hot?mint:ink,14,600,2,4);
   }
   if(effect==1)button(a,604,529,283,43,false,id==12,label(12),active&&value(5)>.5);
  }
  a.fill(0,585,W,1,rule);a.fill(0,586,W,1,ivory);
  a.label(24,593,136,53,fxLabel(id),print,15,700);a.fill(163,600,1,40,rule);
  auto tip=id==idx(21)+1?tr(L"Reduces other voices when the main speaker pauses.",L"主話者が黙っている間の周囲の声を抑えます。",L"주 화자가 쉬는 동안 다른 사람의 말소리를 줄입니다."):
   id==idx(21)+2?tr(L"Reduces overlapping voices. Strong cuts can also weaken yours.",L"同時に話す人の声を抑えます。強すぎると自分の声も弱まります。",L"동시에 말하는 사람의 소리를 줄입니다. 강하면 내 목소리도 약해질 수 있습니다."):
   id==Count?tr(L"Controls typing, impacts, fans and other room noise together.",L"打鍵音や衝撃音などの生活音をまとめて調整します。",L"타건음과 충격음, 선풍기 등 생활 소음의 감쇠 기준을 함께 조절합니다."):
   id==T+9&&active?tr(L"Raise the amount for a more spacious voice.",L"上げると声に奥行きが出ます。",L"높일수록 목소리 뒤에 따라오는 울림이 커집니다."):
   id>=T?toneHelp(id):item(id,3);
  auto note=by?tr(L"Bypassed · All processing is off",L"バイパス中・全処理停止",L"바이패스 중 · 모든 효과가 해제됩니다."):
   effect==6&&!active?tr(L"50% matches the previous reference level.",L"従来の基準量は 50% です。",L"이전 기본 잔향은 50%입니다."):
   showReference?tr(L"Cantabile equivalents · Audio uses MicFlow’s built-in effects.",L"Cantabile との対応例です。音声は内蔵エフェクトで処理します。",L"Cantabile에서 같은 역할을 하던 플러그인입니다. 소리는 내장 효과로 처리합니다."):
   !fxEnabled(id)?tr(L"Inactive · Settings are retained",L"無効・設定は保持されます",L"적용 안 됨 · 설정값은 유지됩니다."):
   effect==6?tr(L"0% off · 50% matches the previous reference level.",L"0% でオフ、50% で従来の基準量になります。",L"0%에서 꺼집니다. 이전 기본 잔향은 50%입니다."):
   effect==7?tr(L"Fixed gain follows the dynamics stage.",L"固定ゲインは自動ゲインの後に適用します。",L"고정 증폭은 자동 증폭 다음에 적용됩니다."):
   effect==1?tr(L"Focus follows one speaker. Turn it off for groups.",L"複数人で話すときは話者優先をオフにします。",L"여럿이 함께 말할 때는 화자 집중을 끄세요."):
   tr(L"Shift · Fine adjustment",L"Shift · 微調整",L"Shift · 미세 조정");
#ifdef MICFLOW_SAVED_VOICE
  if(effect==1&&!by&&!showReference){
   if(value(11)>.5&&!m.local.ui.registered.available())note=tr(L"Session only. Record both voice levels under Record → Voice.",L"一時固定です。「録音設定 → 声」で登録してください。",L"현재는 임시 고정입니다. 녹음 설정 → 목소리에서 두 목소리를 등록하세요.");
   else if(value(11)>.5&&value(5)>.5&&active)note=tr(L"Voice lock uses the saved voice even with acoustic calibration off.",L"マイク補正をオフにしても話者固定は登録した声を使います。",L"화자 고정은 마이크 보정을 꺼도 등록된 목소리를 사용합니다.");
  }
#endif
  a.label(177,595,551,24,tip,print,15,500);a.label(177,620,551,23,note,oxide,14,500);
  a.fill(743,604,132,34,rule,3);a.fill(744,605,130,32,ivory,2);
  a.label(743,604,132,34,std::wstring(tr(L"Reset  ",L"初期値  ",L"기본값  "))+fxNum(id,ctrl[id].norm(ctrl[id].initial)),print,14,500,1);
  if(calibrating)drawRoom(a);
  if(menu)languageList(a);
 }
