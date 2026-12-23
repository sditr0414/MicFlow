 bool eqPage=false;
 void showEQ(){
  showBasic(true);eqPage=true;
  for(int j=0;j<6;j++)rows[j]=ToneBase+j;
  selected=ToneBase;invalidate();
 }
 int toneHit(int x,int y)const{
  if(inside(x,y,770,19,120,36))return 1;
  for(int j=0;j<3;j++){
   if(inside(x,y,headerX(j),19,92,36))return ToneBase+6+j;

  }
  for(int j=0;j<2;j++)if(inside(x,y,24+351*j,527,345,49))return ToneBase+9+j;
  for(int j=0;j<6;j++)if(inside(x,y,center(j)-69,352,138,172))return ToneBase+j;
  return -1;
 }
 const wchar_t* toneLabel(int i){
  switch(i-ToneBase){
   case 0:return tr(L"Low cut",L"低域カット",L"저역 차단");
   case 6:return tr(L"Input EQ",L"入力 EQ",L"입력 EQ");
   case 7:return tr(L"Output EQ",L"出力 EQ",L"출력 EQ");
   case 8:return tr(L"Reverb",L"リバーブ",L"리버브");
   case 9:return tr(L"Reverb level",L"残響量",L"잔향 세기");
   case 10:return tr(L"Softness",L"柔らかさ",L"부드러움");
   default:return i==1?label(1):ctrl[i].name;
  }
 }
 const wchar_t* toneHelp(int i){
  switch(i-ToneBase){
   case 0:return tr(L"Reduces rumble. High cutoffs can thin lower voices.",L"振動音を抑えます。上げすぎると声が細くなります。",L"책상 진동과 저음을 줄입니다. 기준을 너무 높이면 낮은 목소리가 가늘어집니다.");
   case 1:return tr(L"Reduce boxiness before noise reduction.",L"ノイズ除去の前に、声のこもりを抑えます。",L"소음 제거 전에 목소리의 먹먹함을 줄입니다. 너무 낮추면 목소리가 가벼워집니다.");
   case 2:return tr(L"Controls the nasal midrange of the voice.",L"声の鼻にかかる響きを調整します。",L"코에 걸리는 듯한 중역을 조절합니다. 너무 줄이면 목소리가 멀게 들립니다.");
   case 3:return tr(L"Raises consonants and presence. Excess can sound harsh.",L"子音を際立たせます。上げすぎると耳に刺さります。",L"자음을 선명하게 하고 목소리를 앞으로 당깁니다. 지나치면 거칠게 들립니다.");
   case 4:return tr(L"Reduce sharp S sounds and bright clicks.",L"歯擦音や高いクリック音を抑えます。",L"‘ㅅ’처럼 날카롭게 튀는 소리를 줄입니다. 너무 줄이면 발음이 둔해집니다.");
   case 5:return tr(L"Adjusts air and brightness above the high shelf.",L"高音の抜けと明るさを調整します。",L"고역의 밝기와 개방감을 조절합니다. 높이면 숨소리나 남은 잡음도 커집니다.");
   case 6:return tr(L"Low cut and 350 Hz run before denoising.",L"低域カットと350 Hzをノイズ除去の前に適用します。",L"저역 차단과 350Hz 조절을 소음 제거 전에 적용합니다.");
   case 7:return tr(L"Four tone bands run after compression and before reverb.",L"圧縮後、リバーブの前に4つの帯域を調整します。",L"컴프레서 뒤에서 네 대역의 음색을 조절합니다. 리버브와 리미터는 그다음입니다.");
   case 8:return tr(L"Adds a short room tail after the output EQ.",L"出力 EQ の後で短い残響を加えます。",L"출력 EQ를 거친 목소리에 짧은 잔향을 더합니다. 끄면 원음만 남습니다.");
   case 9:return tr(L"0% removes the tail. Raising the amount turns reverb on.",L"0% で残響を消し、上げるとリバーブがオンになります。",L"0%에서는 잔향이 없습니다. 세기를 높이면 리버브가 켜집니다.");
   case 10:return tr(L"Higher values soften bright reflections. Lower values sound crisper.",L"上げると高音の響きが丸くなり、下げると輪郭が際立ちます。",L"높이면 잔향의 날카로운 고음이 줄고, 낮추면 반사음이 또렷해집니다.");
   default:return item(1,3);
  }
 }
 void tonePanel(Panel& a,int id){
  bool by=value(1)>.5,pre=value(ToneBase+6)>.5,post=value(ToneBase+7)>.5,wet=value(ToneBase+8)>.5;
  for(int j=0;j<3;j++){
   int i=ToneBase+6+j;button(a,headerX(j),19,92,36,value(i)>.5,id==i,toneLabel(i),!by);
  }
  languageButton(a);statusButton(a,id,by);
  analyzer(a);
  for(int j=0;j<2;j++){
   int x=j?310:25,w=j?578:274;
   a.fill(x,324,w,26,well,3);
   a.label(x,324,w,26,j?tr(L"POST  /  After compressor",L"出力  /  コンプの後",L"출력 EQ   /   압축 후"):tr(L"PRE  /  Before denoise",L"入力  /  ノイズ除去の前",L"입력 EQ   /   소음 제거 전"),(!by&&(j?post:pre))?mint:muted,14,600,1);
  }
  for(int j=0;j<6;j++){
   int i=rows[j],x=center(j);bool active=i==id;
   bool enabled=!by&&(j<2?pre:post);
   COLORREF c=enabled?print:RGB(99,96,86);
   a.label(x-69,355,138,26,toneLabel(i),c,16,700,1);
   dial(a,x,435,i,active);
   if(active)a.fill(x-14,514,28,2,enabled?oxide:c);
   auto desc=num(i,value(i));if(j&&ctrl[i].plain(value(i))>.049)desc=L"+"+desc;
   bool editing=selected==i&&!input.empty();
   if(editing)a.fill(x-66,484,132,29,ivory,3);
   a.label(x-69,484,138,30,editing?input+L"│":desc,active&&enabled?oxide:c,16,700,1,4);
  }
  for(int j=0;j<2;j++){
   int x=24+351*j,i=ToneBase+9+j;
   bool active=i==id,enabled=wet&&!by;
   int left=x+106,end=left+146,thumb=left+int(std::lround(146*value(i)));
   a.fill(x,529,345,47,ivory,5);a.fill(x,527,345,47,well,5);
   a.fill(x+2,529,341,43,surface,4);
   a.label(x+7,527,96,47,toneLabel(i),enabled?ink:sub,14,600,1);
   a.fill(left-2,547,151,7,well,3);
   if(thumb>left)a.fill(left,549,thumb-left,3,enabled?(j?mint:amber):muted,1);
   for(int k=0;k<5;k++)a.fill(left+int(std::lround(36.5*k)),538,1,k==2?6:3,k==2?ink:muted);
   a.fill(thumb-7,541,15,22,well,3);
   a.fill(thumb-5,543,11,18,enabled?ivory:sub,2);
   a.fill(thumb,546,1,12,print);
   auto text=num(i,value(i));
   if(selected==i&&!input.empty())text=input+L"│";
   a.label(x+261,527,78,47,text,enabled?(j?mint:amber):sub,14,600,1,4);
   if(active)a.fill(x+12,569,321,2,enabled?(j?mint:amber):muted,1);
  }
  for(int j=0;j<2;j++)button(a,734+j*81,533,75,36,plugin->slot==j,false,j?L"B":L"A");
  a.fill(0,586,W,1,rule);a.fill(0,587,W,1,ivory);
  a.label(25,594,132,51,toneLabel(id),print,16,700);a.fill(157,600,1,40,rule);
  a.label(174,595,554,24,toneHelp(id),print,15,500);
  int k=id-ToneBase;
  bool off=k>=0&&!(k<2||k==6?pre:k<6||k==7?post:wet);
  const wchar_t* spec[]={L"12 dB/oct",L"Bell  ·  Q 1.50",L"Bell  ·  Q 1.50",L"Bell  ·  Q 1.20",L"Bell  ·  Q 2.00",L"High shelf  ·  Q 0.71"};
  auto note=by?tr(L"Bypassed",L"バイパス中",L"바이패스 중"):off&&k>=8?toneHelp(ToneBase+9):off?tr(L"Off · Enable the section above.",L"上のボタンで有効にします。",L"상단에서 해당 기능을 켜면 적용됩니다."):k>=0&&k<6?spec[k]:k>=8?tr(L"0% off  ·  50% reference  ·  First reflection 75 ms",L"0% でオフ  ·  基準 50%  ·  初期反射 75 ms",L"0% 꺼짐  ·  기존 잔향 50%  ·  첫 반사음 75 ms"):L"MicFlow Studio";
  a.label(174,620,554,23,note,oxide,14,500);
  a.fill(743,604,132,34,rule,3);a.fill(744,605,130,32,ivory,2);
  auto text=num(id,ctrl[id].norm(ctrl[id].initial));
  a.label(743,604,132,34,std::wstring(tr(L"Reset  ",L"初期値  ",L"기본값  "))+text,print,14,500,1);
  if(calibrating)drawRoom(a);
  if(menu)languageList(a);
 }
