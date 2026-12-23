<p align="center">
  <a href="../../README.md">한국어</a> &nbsp;·&nbsp; <strong>English</strong> &nbsp;·&nbsp; <a href="../ja/README.md">日本語</a>
</p>

<h1 align="center">
  <img src="../icon.png" width="38" height="38" align="absmiddle" alt="">
  MicFlow Lite
</h1>

<p align="center">
  Real-time microphone processing for streaming and calls<br>
  Windows x64 · 48 kHz · <a href="https://github.com/sditr0414/MicFlow/releases/tag/v26.12.23">26.12.23</a>
</p>

<p align="center">
  <a href="https://github.com/sditr0414/MicFlow/releases/download/v26.12.23/MicFlow-Lite-26.12.23-Windows-x64.zip"><img src="app.svg" alt="Download the Windows app (ZIP)" width="148" height="42"></a>
  &nbsp;
  <a href="https://github.com/sditr0414/MicFlow/releases/download/v26.12.23/MicFlow-Lite-26.12.23-VST3-x64.zip"><img src="plugin.svg" alt="Download the VST3 plug-in (ZIP)" width="148" height="42"></a>
</p>

<p align="center">
  <img src="micflow.png" width="720" alt="MicFlow waveform with the mic input in orange and the processed output in green">
</p>

MicFlow reduces keyboard noise and background voices. **Auto Gain** adjusts your level as you move closer to or farther from the mic. Open **Effects** to fine-tune the EQ, gate, compressor, reverb and limiter.

## Getting started

Choose the **Windows app** to connect your mic directly, or the **VST3 plug-in** to use MicFlow in Cantabile or a DAW. You only need one.

### Windows app

1. Close Cantabile if it’s running. Extract the entire ZIP and run `MicFlowLite.exe`.
2. Open **Audio devices** and choose your input and output. Use ASIO for both or Windows (WASAPI) for both.
3. New connections start muted. Put on headphones, click **Unmute** and speak into the mic.

MicFlow opens in English. Use the globe in the upper right to switch to Korean or Japanese.

### VST3 plug-in

1. Extract the ZIP and copy `MicFlow Lite.vst3` to `C:\Program Files\Common Files\VST3`.
2. Rescan plug-ins in your host and set the sample rate to **48 kHz**.
3. Add **MicFlow Lite** to your mic track. For a single mic, use a mono track.

## FAQ

<details>
<summary><strong>How do I send the processed audio to Discord?</strong></summary>

MicFlow doesn’t install a virtual microphone. Use a virtual audio cable or the loopback feature on your audio interface.

| Connection | MicFlow output | Discord input |
| --- | --- | --- |
| Virtual audio cable | CABLE Input | CABLE Output |
| Audio interface | Output pair for your stream | Loopback for that pair |

For a virtual cable, choose **Windows** for both devices in MicFlow. If callers hear themselves, remove PC playback from the loopback mix.

</details>

<details>
<summary><strong>How do I choose ASIO channels?</strong></summary>

Install the driver from your audio interface manufacturer and reopen MicFlow. In **Audio devices**, select an ASIO input channel. MicFlow lists the output pairs on the same interface.

For example, if your mic is on channel 2 and your stream uses channels 5 and 6, select `Analogue 2` and `Playback 5 + Playback 6`. Channel names vary by device. You can’t pair an ASIO input with a Windows output.

</details>

<details>
<summary><strong>How do I reduce other voices in the room?</strong></summary>

Open **Effects → Noise reduction** and turn on **Focus**. To have MicFlow remember your voice between sessions, set up **Voice lock**.

![Focus and Voice lock in the Noise reduction panel](controls.png)

1. Choose **Record… → Voice**, then click **Record**.
2. Read the prompt softly and click **Next**. Keep the same distance from the mic.
3. Read it again at your usual volume. Click **Stop recording**, then **Apply profile**. Turn on **Voice lock**.

MicFlow encrypts your voice profile on this PC using your Windows account. It saves the recording as a WAV file only if you choose to export it. If several people share the mic, turn **Focus** off.

</details>

---

[Build and test (Korean)](../../BUILDING.md) · [Releases](https://github.com/sditr0414/MicFlow/releases) · [Report an issue](https://github.com/sditr0414/MicFlow/issues) · [GPLv3](../../LICENSE) · [Third-party licenses](../../THIRD_PARTY.txt)
