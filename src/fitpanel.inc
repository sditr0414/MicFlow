 bool calibrating=false,saveFailed=false;int confirmErase=0;
 int chosenRoom=0,chosenReaction=3;
 MicTake take;
 void discardTake(){
  auto& link=plugin->meter.local;
  link.start(0);take.clear();take.drain(link);
  confirmErase=0;saveFailed=false;
 }
 void leaveRoom(){
  if(calibrating)discardTake();
  calibrating=false;confirmErase=0;saveFailed=false;
 }
 void closeRoom(){
  if(take.device){take.stop();return;}
  if(take.session&&!take.exported&&confirmErase!=3){confirmErase=3;return;}
  leaveRoom();
 }
 bool commitProfile(Room15 r){
  saveFailed=!r.save();confirmErase=0;
  if(!saveFailed)plugin->meter.local.publish(r);
  return !saveFailed;
 }
 void toggleProfile(){
  Room15 r=plugin->meter.local.ui;
  if(!r.slots){calibrating=true;return;}
  r.enabled^=1;
  if(!commitProfile(r))calibrating=true;
 }
 void roomAction(int x,int y){
  auto& link=plugin->meter.local;
  int s=link.status();
  take.drain(link);
  if(inside(x,y,770,85,102,29)){closeRoom();return;}
  if(inside(x,y,594,85,164,29)&&link.ui.slots){toggleProfile();return;}
  if(s>=1&&s<=8){
   confirmErase=0;
   if(inside(x,y,42,258,130,33))discardTake();
   else if(inside(x,y,684,258,188,33))link.finishStep();
   return;
  }
  if(s>=9){
   confirmErase=0;
   if(inside(x,y,42,258,130,33)){discardTake();return;}
   if(inside(x,y,184,258,176,33)){
    take.preview(GetParent(hwnd),tr(L"Choose headphones · Avoid broadcast outputs",L"ヘッドホンを選択・配信出力は避けてください",L"헤드폰 선택 · 방송 출력 장치는 피하세요"));
   }else if(inside(x,y,372,258,160,33)){
    take.saveAs(GetParent(hwnd),chosenRoom,tr(L"Save microphone recording",L"マイク録音を保存",L"마이크 녹음 저장"));
   }else if(inside(x,y,684,258,188,33)&&s==RoomLink::Done&&!take.applied&&!take.failed){
    take.stop();auto next=link.answer;next.enabled=1;
    take.applied=commitProfile(next);
   }
   return;
  }
  if(inside(x,y,42,258,130,33)||inside(x,y,181,258,130,33)){
   int which=x<180?1:2;
   if(!link.ui.slots||(which==2&&!(link.ui.slots&(1u<<chosenRoom))))return;
   if(confirmErase!=which){confirmErase=which;return;}
   Room15 next=link.ui;
   if(which==2)next.remove(chosenRoom);else next=Room15{};
   commitProfile(next);return;
  }
  confirmErase=0;saveFailed=false;
  if(inside(x,y,684,258,188,33)&&value(1)<.5){
   discardTake();link.start(chosenRoom+1);take.session=link.command.load();
   return;
  }
  for(int k=0;k<4;k++)if(inside(x,y,42+210*k,120,200,32)){
   chosenRoom=k==3?chosenReaction:k;return;
  }
  if(chosenRoom>=3)for(int k=0;k<5;k++)if(inside(x,y,42+168*k,157,158,26)){
   chosenRoom=chosenReaction=k+3;return;
  }
 }
 void drawRoom(Panel& a){
  auto& link=plugin->meter.local;
  const auto& r=link.ui;
  int s=link.status();bool running=s>0&&s<9;
  auto box=[&](int x,int y,int w,int h,const std::wstring& t,bool active,bool enabled=true){
   a.fill(x,y,w,h,active?langSel:surface,3);
   a.label(x+2,y,w-4,h,t,!enabled?muted:active?mint:ink,15,600,1);
  };
  a.fill(26,77,860,231,well,4);
  a.label(42,82,450,34,tr(L"Mic calibration",L"マイク補正",L"마이크 보정"),ivory,18,600);
  box(594,85,164,29,r.enabled?tr(L"Profile on",L"補正オン",L"보정 켜짐"):tr(L"Profile off",L"補正オフ",L"보정 꺼짐"),r.enabled,r.slots);
  box(770,85,102,29,tr(L"Close",L"閉じる",L"닫기"),false);
  const wchar_t* tabs[]={tr(L"Noise A",L"環境音 A",L"소음 A"),tr(L"Noise B",L"環境音 B",L"소음 B"),
   tr(L"Voice",L"声",L"목소리"),tr(L"Reactions",L"リアクション",L"반응음")};
  const wchar_t* kinds[]={tr(L"Laugh",L"笑い声",L"웃음"),tr(L"Yawn",L"あくび",L"하품"),tr(L"Sigh",L"ため息",L"한숨"),
     tr(L"Humming",L"鼻歌",L"흥얼거림"),tr(L"Other",L"その他",L"기타 반응")};
  for(int k=0;k<4;k++){
   int x=42+210*k;bool on=k==std::min(chosenRoom,3);
   box(x,120,200,32,tabs[k],on,!s||on);
   if(r.slots&(k==3?248u:(1u<<k)))a.fill(x+9,133,6,6,mint,2);
   if(on)a.fill(x+4,150,192,2,amber);
  }
  if(chosenRoom>=3)for(int k=0;k<5;k++){
   int x=42+168*k;bool on=k+3==chosenRoom;
   box(x,157,158,26,kinds[k],on,!s||on);
   if(r.slots&(8u<<k))a.fill(x+9,167,6,6,mint,2);
  }
  const wchar_t* lines[]={
   tr(L"Stay silent. Leave the fan or steady room noise at its usual level.",L"話さずに、ファンや部屋の音を普段の状態で測ります。",L"말하지 않고 선풍기나 방 안의 소리를 평소 상태로 유지하세요."),
   tr(L"Type or move the mouse as usual. Repeat with brief pauses. Do not speak.",L"話さずに、普段どおり短い間をあけてキー入力やマウス操作を繰り返します。",L"말하지 않고 타이핑이나 마우스 조작을 평소처럼 잠깐씩 쉬어 가며 반복하세요."),
   tr(L"“I’m checking the microphone. Can you hear me clearly? Let’s start in a moment.”",L"「今、マイクの音を確認しています。声は聞こえますか。もうすぐ始めます。」",L"“지금 마이크 소리를 확인하고 있어요. 제 목소리가 잘 들리나요? 잠시 후에 시작할게요.”"),
   tr(L"Laugh as you would on air. A couple of short laughs work too.",L"配信中のように自然に笑ってください。短い笑いを数回でも構いません。",L"방송할 때처럼 자연스럽게 웃으세요. 짧게 두세 번 웃어도 됩니다."),
   tr(L"Capture a natural yawn. Skip this slot if you prefer.",L"自然なあくびを収録します。この項目は省略できます。",L"자연스럽게 하품할 때 나는 소리를 담으세요. 억지로 할 필요는 없습니다."),
   tr(L"Let out a relaxed sigh at your usual distance.",L"普段の距離で、自然にため息をついてください。",L"마이크와의 거리를 유지하고 편하게 한숨을 한두 번 내쉬세요."),
   tr(L"Hum gently for a few seconds at a comfortable pitch.",L"楽な高さで数秒間、軽く鼻歌を歌ってください。",L"편한 음높이로 몇 초간 가볍게 흥얼거리세요."),
   tr(L"Repeat one sound you want to keep, such as a short exclamation.",L"残したい反応を1種類、例えば短い感嘆の声を繰り返してください。",L"남기고 싶은 감탄사나 짧은 반응 한 종류를 평소처럼 반복하세요.")};
  auto pos=link.progress.load();
  const int mode=chosenRoom+1,phase=int(pos&3),elapsed=int(pos>>2);
  const bool measuring=MicTiming::collecting(phase),eligible=measuring&&elapsed>=MicTiming::window(mode);
  const int minimum=MicTiming::window(mode)/MicTiming::hz;
  auto secs=[&](int seconds){return std::to_wstring(seconds)+tr(L" s",L"秒",L"초");};
  auto clockText=[](size_t seconds){
   wchar_t t[40];swprintf(t,40,L"%02llu:%02llu",(unsigned long long)(seconds/60),(unsigned long long)(seconds%60));return std::wstring(t);
  };
  if(s>=9){
   auto title=take.device?tr(L"Playing · Original microphone input",L"再生中 · マイク原音",L"재생 중 · 마이크 원음"):tr(L"Original microphone input",L"マイク原音",L"마이크 원음");
   a.label(42,chosenRoom>=3?183:163,420,27,title,ivory,16,600);
   a.label(467,chosenRoom>=3?183:163,405,27,clockText(take.used/48000)+L"    48 kHz   ·   16 bit   ·   Mono",sub,14,500,2,4);
  }else{
   if(chosenRoom==2){
    auto step=!running?tr(L"Read the same line softly, then normally. Keep the same distance.",L"距離を変えず、最初は小声で、次は普通の声で読みます。",L"거리를 유지하고 작은 목소리와 평소 목소리로 같은 문장을 읽으세요."):
     phase==0?tr(L"Get ready to speak softly",L"小声で読む準備",L"작은 목소리로 읽을 준비"):
     phase==1?tr(L"1 / 2    Soft voice · Select Next when ready",L"1 / 2    小声で読み、終わったら「次へ」",L"1 / 2    작게 읽은 뒤 ‘다음’을 누르세요."):
     phase==2?tr(L"Pause · Get ready to speak normally",L"ひと呼吸おいて、普段の声の準備",L"잠시 쉬고 평소 목소리로 준비하세요."):
              tr(L"2 / 2    Normal voice · Stop when finished",L"2 / 2    普段の声で読み、終わったら録音を終了",L"2 / 2    평소 목소리로 읽은 뒤 ‘녹음 종료’를 누르세요.");
    a.label(42,156,830,27,step,amber,15,600);
   }
   a.label(42,chosenRoom<2?163:183,830,27,lines[chosenRoom],ivory,15,500);
  }
  const wchar_t* msg=tr(L"Recording continues when minimized. Only Save WAV creates a file.",L"最小化しても録音は続きます。WAV 保存を選んだときだけファイルに残します。",L"최소화해도 녹음은 계속됩니다. WAV 저장을 눌러야 녹음 파일이 남습니다.");
  if(running)msg=phase==0?tr(L"Get ready",L"準備中",L"녹음 준비"):phase==2?tr(L"Pause",L"休憩",L"잠시 휴식"):
    eligible?tr(L"Recording · Minimum reached",L"録音中 · 最低時間に到達",L"녹음 중 · 최소 시간 충족"):tr(L"Recording",L"録音中",L"녹음 중");
  if(s==9)msg=take.applied?tr(L"Calibration saved. You can still play or export this take.",L"補正を保存しました。引き続き再生や保存ができます。",L"보정값을 저장했습니다. 이 녹음은 계속 듣거나 파일로 저장할 수 있습니다."):
   tr(L"Preview with headphones. Applying calibration and saving audio are separate.",L"ヘッドホンで確認してください。補正と録音の保存は別です。",L"헤드폰으로 원음을 확인하세요. 보정 적용과 WAV 저장은 별개입니다.");
  if(mode==3&&!s)msg=r.registered.available()?
   tr(L"Voice registered. Applying a new take replaces both voice references.",L"登録済みです。新しく補正を適用すると両方の声の特徴が置き換わります。",L"목소리 등록됨 · 새 보정을 적용하면 두 목소리의 특징이 교체됩니다."):
   tr(L"Record both levels and apply to remember your voice on this PC. WAV export is optional.",L"両方の声を録音して補正を適用すると、この PC に声の特徴を保存します。",L"두 목소리를 녹음하고 보정 적용을 누르면 이 PC에 화자 특징을 저장합니다. WAV 저장은 선택입니다.");
  if(mode==3&&s==9)msg=take.applied?
   tr(L"Voice saved. Voice lock will reuse it after restarting.",L"登録しました。再起動後も話者固定で使用できます。",L"목소리 등록 완료 · 화자 고정을 켜면 다음 실행부터도 이 목소리를 사용합니다."):
   tr(L"Apply to store both voice references encrypted under your Windows account.",L"補正を適用すると両方の特徴を Windows アカウントで暗号化して保存します。",L"보정 적용을 누르면 두 목소리의 특징을 Windows 계정으로 암호화해 저장합니다.");
  if(s==10)msg=tr(L"Input too low. Check the input and try again.",L"入力が小さすぎます。入力を確認してください。",L"입력이 너무 작습니다. 입력 신호를 확인하세요.");
  if(s==11)msg=tr(L"Speak for at least 3 seconds in each part.",L"各パートで3秒以上話してください。",L"각 구간에서 말소리가 3초 이상 감지되도록 다시 읽어 주세요.");
  if(s==12)msg=tr(L"Speech detected. Capture noise alone.",L"声を検出しました。環境音だけを収録してください。",L"말소리가 감지됐습니다. 소음만 다시 측정하세요.");
  if(s==13)msg=tr(L"Input too loud. Lower the mic gain.",L"入力が大きすぎます。ゲインを下げてください。",L"입력이 너무 큽니다. 마이크 게인을 낮추세요.");
  if(s==14)msg=tr(L"Normal speech must be louder than soft speech. Check both levels.",L"普段の声が小さな声よりも大きくなるように測り直してください。",L"평소 목소리와 작은 목소리의 크기 차이가 부족하거나 순서가 바뀌었습니다.");
  if(value(1)>.5&&!s)msg=tr(L"Disable bypass to measure.",L"バイパスを解除してください。",L"측정하려면 바이패스를 해제하세요.");
  if(confirmErase==2)msg=tr(L"Click again to clear this slot only.",L"もう一度押すと、この項目だけを削除します。",L"한 번 더 누르면 선택한 항목만 삭제합니다.");
  if(confirmErase==2&&chosenRoom==2&&r.registered.available())msg=tr(L"Click again to erase the voice levels and both saved references.",L"もう一度押すと声の音量と登録した特徴を削除します。",L"한 번 더 누르면 목소리 음량과 등록된 두 화자 특징을 함께 지웁니다.");
  if(confirmErase==1)msg=tr(L"Click again to delete all calibration values from this PC.",L"もう一度押すとこのPCの補正値をすべて削除します。",L"한 번 더 누르면 이 PC에 저장한 모든 보정값을 지웁니다.");
  if(saveFailed)msg=tr(L"Could not write settings. Existing values are unchanged.",L"保存に失敗しました。変更はありません。",L"저장하지 못했습니다. 이전 보정값을 유지합니다.");
  if(s==15||take.failed)msg=tr(L"Recording interrupted. Calibration unchanged.",L"録音が中断されました。補正は変更されません。",L"녹음이 중단되었습니다. 보정값은 바뀌지 않았습니다.");
  if(take.playError)msg=tr(L"Playback unavailable. Try another Windows output.",L"再生できません。別の出力をお試しください。",L"재생할 수 없습니다. 다른 Windows 출력 장치를 선택하세요.");
  if(take.fileError)msg=tr(L"Could not save the WAV. Choose a new file or folder.",L"WAV を保存できません。別の保存先を選んでください。",L"WAV 파일을 저장하지 못했습니다. 다른 이름이나 폴더를 선택하세요.");
  if(confirmErase==3)msg=tr(L"Close again to discard this unsaved recording.",L"もう一度閉じると未保存の録音を破棄します。",L"한 번 더 닫으면 파일로 저장하지 않은 녹음이 사라집니다.");
  a.fill(42,241,830,4,surface);
  if(running){
   int duration=measuring?MicTiming::window(mode):phase==0?MicTiming::ready:MicTiming::pause;
   auto timer=measuring?(eligible?clockText(elapsed/100):clockText(elapsed/100)+L"  /  "+clockText(duration/100)):secs((duration-elapsed+99)/100);
   a.label(42,209,643,29,msg,confirmErase==3||!measuring?amber:mint,15,600);
   a.label(689,209,183,29,timer,ivory,17,600,2);
   a.fill(42,241,830*std::min(elapsed,duration)/duration,4,measuring?mint:amber);
   box(42,258,130,33,tr(L"Cancel",L"キャンセル",L"녹음 취소"),false);
   box(684,258,188,33,mode==3&&phase<=1?tr(L"Next",L"次へ",L"다음"):tr(L"Stop recording",L"録音終了",L"녹음 종료"),eligible,eligible);
   a.label(186,258,481,33,eligible?tr(L"Continue for as long as needed.",L"必要なだけ録音を続けられます。",L"필요한 만큼 계속 녹음할 수 있습니다."):tr(L"Minimum per take  ",L"最低録音時間  ",L"구간별 최소 녹음 시간  ")+secs(minimum),sub,14,500,1);
   return;
  }
  a.label(42,209,830,29,msg,s>9||saveFailed||confirmErase||take.fileError||take.playError?amber:sub,14,500);
  if(s>=9){
   if(take.used)a.fill(42,241,take.device?int(830.*take.cursor/take.used):830,4,mint);
   box(42,258,130,33,take.exported?tr(L"Done",L"完了",L"완료"):tr(L"Discard",L"破棄",L"녹음 버리기"),false);
   box(184,258,176,33,take.device?tr(L"Stop",L"停止",L"재생 정지"):tr(L"Play on…",L"再生先…",L"미리 듣기…"),take.device!=nullptr,take.used>0);
   box(372,258,160,33,tr(L"Save WAV…",L"WAV 保存…",L"WAV 저장…"),false,take.used>0);
   if(take.exported)a.label(535,258,145,33,tr(L"Saved",L"保存済み",L"파일 저장됨"),mint,14,600,1);
   box(684,258,188,33,take.applied?tr(L"Applied",L"保存済み",L"보정 저장됨"):tr(L"Apply profile",L"補正を適用",L"보정 적용"),s==9&&!take.applied,s==9&&!take.applied&&!take.failed);
   return;
  }
  auto yes=tr(L"Confirm",L"削除する",L"삭제 확인");
  box(42,258,130,33,confirmErase==1?yes:tr(L"Clear all",L"全消去",L"전체 삭제"),false,r.slots);
  box(181,258,130,33,confirmErase==2?yes:tr(L"Clear slot",L"項目削除",L"선택 삭제"),false,r.slots&(1u<<chosenRoom));
  auto timing=tr(L"Minimum  ",L"最低  ",L"최소  ")+secs(minimum)+(mode==3?tr(L" × 2 parts",L" × 2 回",L" × 2구간"):L"");
  a.label(316,258,363,33,timing,sub,14,500,1);
  box(684,258,188,33,tr(L"Record",L"録音開始",L"녹음 시작"),true,value(1)<.5);
 }
