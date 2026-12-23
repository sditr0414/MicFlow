# Windows에서 빌드하기

64비트 Windows에서 Python 3.10 이상과 x86_64 MinGW-w64를 사용합니다. Python 패키지를 따로 설치할 필요가 없습니다. 테스트한 도구는 Python 3.14와 GCC 8.1.0입니다.

## 빌드와 검사

PowerShell에서 `gcc`, `g++`, `windres`가 실행되는지 확인한 뒤 저장소 루트에서 실행합니다. 아래 명령의 `python`은 PC 환경에 따라 `py -3`으로 바꿔도 됩니다.

```powershell
git clone https://github.com/sditr0414/MicFlow.git
Set-Location MicFlow
python build.py
python check.py
```

`build/Windows`에 앱과 모델, 기본 프리셋이 생기고 `build/VST3`에 모델을 내장한 플러그인이 생깁니다. 배포용 ZIP 두 개는 `build`에 저장됩니다. 컴파일에 필요한 소스와 모델은 저장소에 포함되어 있어 빌드 중 추가로 내려받는 파일이 없습니다.

`check.py`는 임시 설정 폴더에서 합성 신호로 기본 프리셋과 VST3 로딩, 우회 신호의 지연, 출력 유효성을 검사합니다. 실제 마이크를 열지 않습니다.

장치 선택 화면과 보정, 트레이 동작도 검사하려면 아래 명령을 사용하세요. 테스트용 화면과 합성 음원은 `build/panel`에만 생성됩니다.

```powershell
python build.py --panel-test
python check.py --panel-test
```

## 버전 관리

배포일을 `YY.MM.DD`로 표기합니다. 예를 들어 2026년 12월 23일에 공개한 버전은 `26.12.23`, Git 태그는 `v26.12.23`입니다.

평소 수정은 로컬 Git에서 관리합니다. 빌드나 테스트는 GitHub에 아무것도 올리지 않습니다. 공개 배포를 요청한 시점에만 `VERSION`과 README의 다운로드 링크를 갱신하고, 테스트한 커밋에 태그를 붙여 ZIP 두 개를 게시합니다. 기존 태그와 배포 파일은 유지합니다.

## 코드를 찾을 때

| 위치 | 역할 |
| --- | --- |
| `src/Studio.cpp`, `src/route.inc` | 앱 실행, 드라이버와 입출력 채널 선택 |
| `src/Main.cpp`, `src/vst.inc` | VST3 진입점, 호스트 파라미터와 상태 저장 |
| `src/flow_core.h`, `src/engine.h` | 두 버전이 공유하는 48 kHz 신호 처리와 모델 추론 |
| `src/editor.h`, `src/rack.inc` | 기본 화면과 효과 설정 |
| `assets/` | 학습된 가중치와 앱용 기본 프리셋 7개 |
| `third_party/` | Windows x64 빌드에 필요한 외부 소스와 라이선스 |

`assets/student.bin`은 편집 가능한 리틀 엔디언 float32 가중치입니다. `Engine::init`에서 읽는 순서는 `net`, `key`, `locator`, `rescue`, `rivalNet`, `presence`이고 각 배열의 형태는 해당 구조체의 `Weights`에 정의되어 있습니다. 공개 범위는 실행과 수정, 빌드에 필요한 코드와 가중치입니다. 학습 자료와 개인 음성, 사용자의 설정 파일은 저장소에 포함하지 않습니다.

## 외부 소스

- [Steinberg ASIO SDK 2.3.5](https://www.steinberg.net/developers/asiosdk-open/)의 GPLv3 선택지를 사용합니다. Windows x64에서 PortAudio의 콜백 형식과 일치하도록 `common/asio.h`의 `ASIOInt32`를 32비트 `long`으로 맞췄습니다. 크기는 컴파일할 때 확인합니다.
- [PortAudio](https://github.com/PortAudio/portaudio/tree/628552cae0e9fefc3d035cc86ad93fa7574928cf)는 WASAPI와 ASIO만 활성화합니다. 오디오 인터페이스 제조사의 드라이버는 포함하지 않습니다.
- [RNNoise](https://github.com/xiph/rnnoise/tree/70f1d256acd4b34a572f999a05c87bf00b67730d)에 피치와 주파수 분석 결과를 전달하는 코드를 추가했습니다. 모델 식별자는 `third_party/rnnoise/model_version`에 있습니다. [KISS FFT](https://github.com/mborgerding/kissfft)와 [VST 3 인터페이스](https://github.com/steinbergmedia/vst3_pluginterfaces)도 함께 빌드합니다.

재배포 시 [LICENSE](LICENSE)와 [저작권 안내](NOTICE.md)를 확인하고 수정본에 대응하는 소스와 빌드 방법을 함께 제공하세요.
