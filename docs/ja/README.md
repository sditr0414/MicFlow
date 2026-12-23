<p align="center">
  <a href="../../README.md">한국어</a> &nbsp;·&nbsp; <a href="../en/README.md">English</a> &nbsp;·&nbsp; <strong>日本語</strong>
</p>

<h1 align="center">
  <img src="../icon.png" width="38" height="38" align="absmiddle" alt="">
  MicFlow Lite
</h1>

<p align="center">
  配信・通話向けのリアルタイム音声処理<br>
  Windows x64 · 48 kHz · <a href="https://github.com/sditr0414/MicFlow/releases/tag/v26.12.23">26.12.23</a>
</p>

<p align="center">
  <a href="https://github.com/sditr0414/MicFlow/releases/download/v26.12.23/MicFlow-Lite-26.12.23-Windows-x64.zip"><img src="app.svg" alt="Windows アプリをダウンロード（ZIP）" width="148" height="42"></a>
  &nbsp;
  <a href="https://github.com/sditr0414/MicFlow/releases/download/v26.12.23/MicFlow-Lite-26.12.23-VST3-x64.zip"><img src="plugin.svg" alt="VST3 プラグインをダウンロード（ZIP）" width="148" height="42"></a>
</p>

<p align="center">
  <img src="micflow.png" width="720" alt="MicFlow の波形表示。オレンジが入力、黄緑が処理後の出力です。">
</p>

MicFlow は、キーボードの打鍵音や周囲の話し声を抑えます。マイクとの距離が変わっても、**自動ゲイン** が声の大きさを整えます。**エフェクト** では、EQ、ゲート、コンプレッサー、リバーブ、リミッターを個別に調整できます。

## はじめに

マイクを直接つなぐ場合は **Windows アプリ**、Cantabile や DAW で使う場合は **VST3 プラグイン** をダウンロードしてください。どちらか一方で使えます。

### Windows アプリ

1. Cantabile が起動している場合は終了します。ZIP ファイルをすべて展開し、`MicFlowLite.exe` を起動します。
2. **オーディオ機器** でマイクの入力と出力先を選びます。入出力はどちらも ASIO または Windows（WASAPI）にそろえます。
3. 新しい接続では出力がミュートされています。ヘッドホンをつけて **ミュート解除** を押し、声を出して確認します。

初回起動時の表示は英語です。右上の地球儀アイコンから日本語または韓国語に切り替えられます。

### VST3 プラグイン

1. ZIP ファイルを展開し、`MicFlow Lite.vst3` を `C:\Program Files\Common Files\VST3` にコピーします。
2. ホスト側でプラグインを再スキャンし、サンプルレートを **48 kHz** に設定します。
3. マイクのトラックに **MicFlow Lite** を追加します。マイクが 1 本ならモノラルトラックがおすすめです。

## よくある質問

<details>
<summary><strong>処理した音声を Discord に送るには？</strong></summary>

MicFlow には仮想マイクが付属していません。仮想オーディオケーブルか、オーディオインターフェースのループバック機能を使います。

| 接続方法 | MicFlow の出力 | Discord の入力 |
| --- | --- | --- |
| 仮想オーディオケーブル | CABLE Input | CABLE Output |
| オーディオインターフェース | 配信用の出力チャンネル | その出力を受けるループバック |

仮想ケーブルを使う場合は、MicFlow の入出力を両方とも **Windows** に設定します。通話相手に自分の声が返ってしまう場合は、ループバックから PC の再生音を外してください。

</details>

<details>
<summary><strong>ASIO の入出力チャンネルを選ぶには？</strong></summary>

オーディオインターフェースのメーカーが提供するドライバーをインストールし、MicFlow を再起動します。**オーディオ機器** で ASIO の入力を 1 つ選ぶと、同じ機器の出力が 2 チャンネルずつ表示されます。

たとえば、マイクが 2 番、配信用の出力が 5・6 番なら、`Analogue 2` と `Playback 5 + Playback 6` を選びます。チャンネル名は機器によって異なります。ASIO 入力と Windows 出力は併用できません。

</details>

<details>
<summary><strong>周りの人の声も入ってしまうときは？</strong></summary>

**エフェクト → ノイズ除去** で **話者優先** をオンにします。自分の声を登録しておくと、次回の起動時から **話者固定** に使えます。

![ノイズ除去画面の話者優先と録音設定](controls.png)

1. **録音設定… → 声** を選び、**録音開始** を押します。
2. 画面の文章を小声で読み、**次へ** を押します。マイクとの距離は変えないでください。
3. 同じ文章を普段の声で読みます。**録音終了 → 補正を適用** の順に押し、**話者固定** をオンにします。

声の特徴は Windows アカウントで暗号化し、この PC に保存します。録音した音声は、自分で WAV ファイルに書き出した場合にだけ残ります。複数人でマイクを共有するときは **話者優先** をオフにしてください。

</details>

---

[ビルドとテスト（韓国語）](../../BUILDING.md) · [リリース一覧](https://github.com/sditr0414/MicFlow/releases) · [不具合の報告](https://github.com/sditr0414/MicFlow/issues) · [GPLv3](../../LICENSE) · [外部ライセンス](../../THIRD_PARTY.txt)
