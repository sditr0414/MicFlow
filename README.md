<p align="center">
  <strong>한국어</strong> &nbsp;·&nbsp; <a href="docs/en/README.md">English</a> &nbsp;·&nbsp; <a href="docs/ja/README.md">日本語</a>
</p>

<h1 align="center">
  <img src="docs/icon.png" width="38" height="38" align="absmiddle" alt="">
  MicFlow Lite
</h1>

<p align="center">
  방송과 통화를 위한 실시간 마이크 프로세서<br>
  Windows x64 · 48 kHz · <a href="https://github.com/sditr0414/MicFlow/releases/tag/v26.12.23">26.12.23</a>
</p>

<p align="center">
  <a href="https://github.com/sditr0414/MicFlow/releases/download/v26.12.23/MicFlow-Lite-26.12.23-Windows-x64.zip"><img src="docs/app.svg" alt="Windows 앱 다운로드 (ZIP)" width="148" height="42"></a>
  &nbsp;
  <a href="https://github.com/sditr0414/MicFlow/releases/download/v26.12.23/MicFlow-Lite-26.12.23-VST3-x64.zip"><img src="docs/plugin.svg" alt="VST3 플러그인 다운로드 (ZIP)" width="148" height="42"></a>
</p>

<p align="center">
  <img src="docs/micflow.png" width="720" alt="MicFlow 기본 화면. 주황색은 마이크 입력, 연두색은 처리한 출력입니다.">
</p>

MicFlow는 타건음과 주변 말소리를 줄이고, 마이크와의 거리가 달라질 때 음량을 맞춰 줍니다. **효과 설정**에서 EQ, 게이트, 컴프레서, 리버브, 리미터를 따로 조절할 수 있습니다.

## 시작하기

마이크를 직접 연결하려면 **Windows 앱**을, Cantabile이나 DAW에서 쓰려면 **VST3**를 받으세요.

### Windows 앱

1. ZIP 파일을 모두 풀고 `MicFlowLite.exe`를 실행합니다. Cantabile이 열려 있다면 먼저 종료하세요.
2. **오디오 장치**에서 ASIO 또는 Windows(WASAPI) 입력과 출력을 선택합니다.
3. 처음 연결하면 출력이 음소거됩니다. 헤드폰을 쓰고 **음소거 해제**를 눌러 소리를 확인하세요.

처음에는 영어로 열립니다. 오른쪽 위 지구본에서 한국어나 일본어를 선택할 수 있습니다.

### VST3 플러그인

1. 압축을 풀고 `MicFlow Lite.vst3`를 `C:\Program Files\Common Files\VST3`에 복사합니다.
2. 호스트에서 플러그인을 다시 검색하고 샘플 레이트를 **48 kHz**로 설정합니다.
3. 마이크 트랙에 **MicFlow Lite**를 추가합니다. 마이크가 하나라면 모노 트랙을 권합니다.

## 자주 묻는 질문

<details>
<summary><strong>Discord에서 처리한 목소리를 쓰려면?</strong></summary>

MicFlow는 가상 마이크를 설치하지 않습니다. 아래 두 가지 중 장비에 맞는 방법을 고르세요.

| 연결 방식 | MicFlow 출력 | Discord 입력 |
| --- | --- | --- |
| 가상 오디오 케이블 | CABLE Input | CABLE Output |
| 오디오 인터페이스 | 방송용 출력 채널 | 해당 채널을 받는 루프백 |

가상 케이블을 쓸 때는 MicFlow 입출력을 모두 **Windows**로 선택하세요. 상대방에게 자기 목소리가 돌아간다면 루프백에서 PC 재생음을 빼 주세요.

</details>

<details>
<summary><strong>ASIO 입력과 출력은 어떻게 고르나요?</strong></summary>

오디오 인터페이스 제조사의 드라이버를 설치한 뒤 앱을 다시 엽니다. **오디오 장치**에서 ASIO 입력 하나를 고르면 같은 장치의 출력이 두 채널씩 표시됩니다.

예를 들어 마이크가 2번이고 방송용 출력이 5·6번이라면 `Analogue 2`와 `Playback 5 + Playback 6`을 선택합니다. 이름은 장치마다 다릅니다. ASIO 입력과 Windows 출력을 섞어 쓸 수는 없습니다.

</details>

<details>
<summary><strong>주변 사람의 말소리도 들어와요.</strong></summary>

**효과 설정 → 소음 제거**에서 **화자 집중**을 켜세요. 내 목소리를 등록해 두면 다음 실행부터 **화자 고정**에 활용할 수 있습니다.

![소음 제거 설정에서 화자 집중과 목소리 등록 위치](docs/controls.png)

1. **녹음 설정 → 목소리**에서 녹음을 시작합니다.
2. 마이크와의 거리를 유지한 채 작은 목소리로 읽고 **다음**을 누릅니다.
3. 평소 목소리로 한 번 더 읽고 **녹음 종료 → 보정 적용**을 누른 다음 **화자 고정**을 켭니다.

화자 특징은 현재 Windows 계정으로 암호화해 이 PC에 저장합니다. 원본 녹음은 직접 WAV로 저장할 때만 파일로 남습니다. 여러 사람이 마이크를 함께 쓸 때는 **화자 집중**을 끄세요.

</details>

---

[빌드와 테스트](BUILDING.md) · [이전 버전](https://github.com/sditr0414/MicFlow/releases) · [문제 신고](https://github.com/sditr0414/MicFlow/issues) · [GPLv3](LICENSE) · [외부 라이선스](THIRD_PARTY.txt)
