 bool historyMode=true,menu=false;
 int menuRow=0;
 void toggleMenu(){
  finish();menu=!menu;menuRow=language;hover=-1;invalidate();
 }
 void languageButton(Panel& a){
  if(menu)a.fill(711,18,45,38,print,3);
  using namespace Gdiplus;
  Graphics g(a.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.ScaleTransform(zoom,zoom);
  COLORREF tone=menu?ink:print;
  Pen pen(Color(255,GetRValue(tone),GetGValue(tone),GetBValue(tone)),1.4f);
  g.DrawEllipse(&pen,723,27,20,20);g.DrawEllipse(&pen,729,27,8,20);
  g.DrawLine(&pen,724,34,742,34);g.DrawLine(&pen,724,40,742,40);
 }
 void languageList(Panel& a){
  a.fill(585,62,174,134,shadow,11);
  a.fill(583,59,174,134,edge,11);a.fill(584,60,172,132,surface,10);
  for(int k=0;k<3;k++){
   int y=65+41*k;
   if(k==menuRow)a.fill(590,y,159,39,langSel,6);
   a.label(605,y,110,39,languageName(k),k==language?mint:ink,15,600,0,k);
   if(k==language){
    using namespace Gdiplus;
    Graphics g(a.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.ScaleTransform(zoom,zoom);
    Pen check(Color(255,GetRValue(mint),GetGValue(mint),GetBValue(mint)),2.f);
    g.DrawLine(&check,717,y+19,722,y+24);g.DrawLine(&check,722,y+24,732,y+13);
   }
  }
 }
 void analyzer(Panel& a){
  constexpr int L=70,R=861,T=125,B=276,mid=(T+B)/2;
  a.fill(18,73,876,242,ivory,6);
  a.fill(18,71,876,243,print,6);a.fill(20,74,872,238,edge,4);
  a.fill(22,75,868,235,well,3);
#ifdef MICFLOW_STUDIO
  if(routeState==0){
   constexpr int heights[]={5,10,20,12,27,18,7,14,5};
   for(int i=0;i<9;i++)a.fill(422+i*8,122-heights[i],4,heights[i]*2,i==4?amber:mint,2);
   a.fill(90,122,295,1,grid);a.fill(528,122,295,1,grid);
   a.label(80,151,752,32,tr(L"Connect a microphone",L"マイクを接続",L"마이크를 연결하세요"),ink,21,600,1);
   a.label(50,187,812,28,tr(L"Choose a microphone and an output. New connections start muted.",L"入力と出力を選びます。新しい接続はミュートで始まります。",L"마이크와 출력 장치를 선택하세요. 새 연결은 출력이 음소거된 상태로 시작합니다."),sub,15,500,1);
   a.fill(347,238,218,41,langSel,5);
   a.label(347,238,218,41,tr(L"Audio devices…",L"オーディオ機器…",L"오디오 장치 선택…"),mint,16,600,1);
   return;
  }
#endif
  a.fill(37,85,181,28,surface,2);
  a.fill(historyMode?38:126,86,91,26,langSel,2);
  a.label(38,85,89,28,tr(L"Waveform",L"波形",L"파형"),historyMode?mint:sub,14,500,1);
  a.label(127,85,90,28,tr(L"Spectrum",L"周波数",L"주파수"),!historyMode?mint:sub,14,500,1);
  a.label(229,85,50,28,L"dBFS",muted,13,500,0,0);
  a.fill(451,98,22,2,amber);a.label(479,85,77,28,tr(L"Input",L"入力",L"입력"),sub,14,500);
  a.fill(552,98,22,2,mint);a.label(580,85,78,28,routeState==2?tr(L"Muted",L"消音",L"음소거"):tr(L"Output",L"出力",L"출력"),routeState==2?amber:sub,14,500);
  a.fill(654,94,18,10,cutColor,1);a.label(680,85,92,28,tr(L"Reduced",L"減衰",L"감쇠 구간"),sub,14,500);
  a.fill(784,85,88,28,scope.paused?langSel:base,2);
  a.label(784,84,88,29,scope.paused?tr(L"Resume",L"再開",L"재개"):tr(L"Freeze",L"停止",L"멈춤"),scope.paused?mint:ink,14,500,1);
  for(int j=0;j<=4;j++){
   int y=T+(B-T)*j/4;a.fill(L,y,R-L,1,grid);
   int mark=historyMode?(-36*(2-std::abs(j-2))):(-j*24);
   a.label(26,y-10,35,19,std::to_wstring(mark),muted,13,500,2,0);
  }
  if(!scope.paused){
   bool active=plugin->meter.local.ui.enabled;
   a.fill(291,85,140,28,active?langSel:surface,2);
   a.label(291,85,140,28,tr(L"Calibrate mic",L"マイク補正",L"마이크 보정"),active?mint:ink,14,600,1);
  }
  if(scope.paused){
   a.fill(304,94,3,10,amber);a.fill(310,94,3,10,amber);
   a.label(319,85,126,28,tr(L"Display frozen",L"表示停止中",L"그래프 정지"),amber,13,500);
  }

  if(historyMode){
   for(int j=0;j<=8;j++){
    int x=L+(R-L)*j/8;
    a.fill(x,T,1,B-T,grid);
    if(!(j%2))a.label(x-24,280,48,21,j==8?tr(L"Now",L"現在",L"현재"):(std::to_wstring(j/2-4)+L" s"),muted,13,500,1);
   }
  }else{
   for(int hz:{50,100,200,500,1000,2000,5000,10000,20000}){
    int x=L+int((R-L)*scope.location(float(hz)));
    a.fill(x,T,1,B-T,grid);
    std::wstring label=hz<1000?std::to_wstring(hz):std::to_wstring(hz/1000)+L"k";
    a.label(x-22,280,44,21,label,muted,13,500,1,0);
   }
   a.label(31,280,27,21,L"Hz",muted,13,500,2,0);
  }
  using namespace Gdiplus;
  Graphics g(a.dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.ScaleTransform(zoom,zoom);
  auto rgba=[](COLORREF c,int opacity){return Color(opacity,GetRValue(c),GetGValue(c),GetBValue(c));};
  const int n=historyMode?scope.length:scope.count;
  PointF points[2][Spectrum52::length*2+2];
  bool visible[2]={false,false};
  for(int ch=0;ch<2;ch++){
   for(int i=0;i<n;i++){
    float db=historyMode?scope.envelope[ch][i]:scope.curves[ch][i];
    if(!historyMode&&i>0&&i+1<n)db=(scope.curves[ch][i-1]+2*db+scope.curves[ch][i+1])*.25f;
    float x=L+(R-L)*i/float(n-1);
    float y=historyMode?mid-(mid-T)*std::clamp((db+72)/72,0.f,1.f):T-(B-T)*db/96.f;
    visible[ch]|=y<(historyMode?mid:B)-.01f;
    points[ch][i]=PointF(x,y);
    points[ch][2*n-1-i]=PointF(x,historyMode?2*mid-y:B);
   }
  }
  LinearGradientBrush area(PointF(L,T),PointF(L,B+1),rgba(mint,115),rgba(mint,historyMode?115:7));
  if(visible[1])g.FillPolygon(&area,points[1],2*n);
  SolidBrush removed(rgba(cutColor,185));
  // A continuous contour avoids blending shared edges twice between bins.
  PointF band[2*Spectrum52::length];
  bool attenuated=false;
  for(int i=0;i<n;i++){
   auto upper=points[0][i],lower=points[1][i];
   attenuated|=upper.Y<lower.Y;
   upper.Y=std::min(upper.Y,lower.Y);
   band[i]=upper;band[2*n-1-i]=lower;
  }
  if(attenuated){
   g.FillPolygon(&removed,band,2*n);
 #ifdef MICFLOW_STUDIO
  if(routeState==0){
   a.fill(26,116,859,188,well,2);
   a.label(80,151,752,32,tr(L"Connect a microphone",L"マイクを接続",L"마이크를 연결하세요"),ink,21,600,1);
   a.label(50,187,812,28,tr(L"Choose a microphone and an output. New connections start muted.",L"入力と出力を選びます。新しい接続はミュートで始まります。",L"마이크와 출력 장치를 선택하세요. 새 연결은 출력이 음소거된 상태로 시작합니다."),sub,15,500,1);
   a.fill(347,236,218,39,langSel,5);
   a.label(347,236,218,39,tr(L"Audio devices…",L"オーディオ機器…",L"오디오 장치 선택…"),mint,16,600,1);
   return;
  }
#endif
  if(historyMode){
    for(int i=0;i<2*n;i++)band[i].Y=2*mid-band[i].Y;
    g.FillPolygon(&removed,band,2*n);
   }
  }
  for(int c=0;c<2;c++){
   if(!visible[c])continue;
   Pen trace(rgba(c?mint:amber,236),c?1.75f:1.15f);trace.SetLineJoin(LineJoinRound);
   g.DrawLines(&trace,points[c],n);
   if(historyMode)g.DrawLines(&trace,points[c]+n,n);
  }
 }
