 int keyIndex(int i){return i>=177?23+i-177:i<16?i:16+(i-16)%7;}
 const wchar_t* item(int i,int offset){
  static constexpr const wchar_t* table[][6]={
   {L"Masking",L"マスキング",L"마스킹",L"Keep more texture under strong speech.",L"声が強い帯域ではノイズを少し残し、音色を守ります。",L"말소리에 묻히는 대역은 덜 깎아 목소리의 질감을 살립니다."},
   {L"Bypass",L"バイパス",L"바이패스",L"Pass the delayed input. The limiter is also bypassed.",L"原音を出力します。ピーク制限も解除されます。",L"지연만 맞춘 원음이 나옵니다. 피크 제한도 해제됩니다."},
   {L"Max Peak",L"最大ピーク",L"최대 피크",L"Lower the ceiling to tame sudden loud sounds. Requires Limiter.",L"リミッター使用時の上限です。下げるほど大声を抑えます。",L"리미터를 켜면 큰 웃음이나 고함이 설정한 상한을 넘지 않도록 줄입니다."},
   {L"Output Trim",L"出力ゲイン",L"출력 게인",L"Adjust all sound before limiting. Boosting also raises residual noise.",L"制限前の音量です。上げると残ったノイズも大きくなります。",L"리미터에 들어가는 전체 음량입니다. 높이면 남은 잡음도 함께 커집니다."},
   {L"Release",L"リリース",L"피크 회복",L"Longer times keep the level down longer after a peak. Zero selects Auto.",L"長くすると大声の後も音量が抑えられます。0で自動です。",L"큰 소리 뒤에 원래 음량으로 돌아오는 시간입니다. 길면 다음 말도 작아집니다."},
   {L"Focus",L"話者優先",L"화자 집중",L"Follow a recent voice. Turn off for group discussions.",L"直前の話者を優先します。複数人で話す場合はオフにします。",L"최근 화자의 특징을 임시로 기억해 주변 발화를 줄입니다. 여럿이 대화할 때는 끄세요."},
   {L"Recovery",L"声の保護",L"음성 복원",L"Up to +3 dB protects quiet speech. Higher values also retain more ambience.",L"+3 dBまでは小声を保護します。さらに上げると周囲の音も残ります。",L"+3 dB까지 작은 목소리를 더 살립니다. 더 높이면 주변 소리도 더 남습니다."},
   {L"Limiter",L"リミッター",L"리미터",L"Limit peaks after output gain. No automatic gain boost.",L"出力ゲイン後のピークを制限します。自動増幅はしません。",L"출력 게인 뒤에서 상한을 넘는 피크만 줄입니다. 작은 소리는 키우지 않습니다."},
   {L"Tail Protect",L"語尾保護",L"말끝 보호",L"Keep speech settings active longer as the voice fades.",L"長くすると声が消えた後も発話中の設定が続きます。",L"길게 잡으면 목소리가 작아져도 발화 중 설정을 유지해 말끝이 덜 잘립니다."},
   {L"Process",L"分離処理",L"분리 처리",L"Turn off to compare the original with output gain and limiting intact.",L"オフでも出力ゲインとリミッターは有効です。",L"끄면 분리 전 소리를 듣습니다. 출력 게인과 리미터 설정은 유지됩니다."},
   {L"True Peak",L"真のピーク",L"트루 피크",L"Estimate peaks between samples at 4×. Leaves extra headroom.",L"4倍補間でサンプル間のピークも推定し、余裕を持たせます。",L"샘플 사이의 피크도 4배 보간으로 추정합니다. 순간 음량이 조금 더 낮아질 수 있습니다."},
   {L"Voice lock",L"話者固定",L"화자 고정",L"Use both saved voice samples on each launch. Without a profile, lock only this session.",L"登録した小声と普通の声の特徴を起動時に読み込みます。未登録時は一時固定です。",L"저장된 두 목소리 특징을 사용합니다. 미등록 상태에서는 이번 실행 중에만 고정합니다."},
   {L"Forget",L"記憶消去",L"기억 지우기",L"Unlock and remove the saved speaker reference. Other calibration stays intact.",L"話者固定を解除し、登録した話者の特徴を削除します。ほかの補正は残ります。",L"화자 고정을 해제하고 등록된 목소리 특징을 지웁니다. 다른 보정값은 유지합니다."},
   {L"Uncertain",L"保護上限",L"오인식 보호",L"Limit cuts on uncertain sounds during speech. Zero protects most.",L"発話中に判別しにくい音の抑制を制限します。0で最も保護します。",L"말하는 동안 구분이 모호한 소리에 허용할 감쇠량입니다. 0에 가까울수록 보호합니다."},
   {L"External",L"外部制限",L"외부 제한",L"Disable internal limiting. Use a downstream limiter such as LoudMax.",L"内蔵制限を解除します。後段にリミッターが必要です。",L"내장 리미터가 꺼집니다. 최대 피크는 뒤에 연결한 LoudMax 등에서 설정하세요."},
   {L"Removed",L"除去音",L"제거음",L"Send the removed signal to the separate monitor bus only.",L"除去した音を別のモニター出力にのみ送ります。",L"제거된 성분을 보조 출력에만 보냅니다. 메인 출력은 바뀌지 않습니다."},
   {L"Reduce",L"抑制",L"감쇠",L"Turn off to preserve this class. Other classes can still overlap.",L"オフにするとこの項目を保護します。他の音との重なりには注意。",L"끄면 이 항목을 직접 줄이지 않습니다. 다른 소리로 잘못 감지되면 일부 줄 수 있습니다."},
   {L"Gap",L"発話の間",L"무발화",L"Set the target cut during pauses. Zero leaves this component untouched.",L"話していない間の目標抑制量です。0で原音を残します。",L"말하지 않을 때의 감쇠 목표입니다. 0 dB에서는 해당 성분을 줄이지 않습니다."},
   {L"Overlap",L"発話中",L"발화 중",L"Set the cut under speech. Heavy cuts can thin the voice.",L"発話と重なったときの抑制量です。強いと声も細くなります。",L"말과 겹칠 때 줄일 양입니다. 너무 많이 깎으면 목소리도 얇아질 수 있습니다."},
   {L"Attack",L"アタック",L"감쇠 시작",L"Short times catch sharp hits but can soften consonants.",L"短いと衝撃音を捉えやすく、子音も弱くなることがあります。",L"짧으면 순간 소음을 빨리 잡지만 첫 자음도 약해질 수 있습니다."},
   {L"Hold",L"ホールド",L"유지 시간",L"Hold the cut through gaps between repeated sounds.",L"連続した音の合間にも抑制を保ちます。",L"감쇠를 유지하는 시간입니다. 연속 타건 사이에 잡음이 다시 올라오는 것을 줄입니다."},
   {L"Return",L"復帰",L"복귀 시간",L"Ease back after a cut. Longer times may soften the next word.",L"抑制から戻る時間です。長いと次の言葉も弱くなります。",L"감쇠를 풀어 원래 음량으로 돌아옵니다. 길면 다음 말의 첫소리까지 약해질 수 있습니다."},
   {L"Detect",L"感度",L"감도",L"Higher sensitivity catches faint events but can mistake similar sounds.",L"高いほど小さな音にも反応し、似た音も拾いやすくなります。",L"높이면 약한 소리에도 반응합니다. 비슷한 다른 소리도 함께 줄어들 수 있습니다."},
#include "dyntext.inc"
  };
  if(i==idx(21)+6&&offset==3)
   return tr(L"High reduces background voices sooner. Use Normal if soft words fade.",
             L"高いと周囲の声を早めに抑えます。小声が消えるときは標準にします。",
             L"높이면 주변 목소리를 더 일찍 줄입니다. 작은 말소리가 약해지면 보통을 쓰세요.");
  return table[keyIndex(i)][language+offset];
 }
 const wchar_t* label(int i){return item(i,0);}
