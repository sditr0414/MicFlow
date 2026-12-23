// Minimal in-process VST3 host for checking the binary built by build.py.
#define NOMINMAX
#include <windows.h>
#include "inc.h"
#include "pluginterfaces/gui/iplugview.h"
#include <cstdio>
#include <cassert>
#include <cmath>
using namespace Steinberg;
using namespace Steinberg::Vst;

int main() {
    auto dll = LoadLibraryW(L"build\\VST3\\MicFlow Lite.vst3");
    assert(dll);
    assert(((bool(*)())GetProcAddress(dll, "InitDll"))());
    auto factory = ((IPluginFactory*(*)())GetProcAddress(dll, "GetPluginFactory"))();
    PClassInfo info{};
    assert(factory && !factory->getClassInfo(0, &info));
    IComponent* component = nullptr;
    assert(!factory->createInstance(info.cid, IComponent_iid, (void**)&component));
    assert(!component->initialize(nullptr));
    IAudioProcessor* audio = nullptr;
    IEditController* editor = nullptr;
    assert(!component->queryInterface(IAudioProcessor_iid, (void**)&audio));
    assert(!component->queryInterface(IEditController_iid, (void**)&editor));

    ProcessSetup setup{kRealtime, kSample64, 512, 44100};
    assert(audio->setupProcessing(setup) != 0);
    setup.sampleRate = 48000;
    SpeakerArrangement mono = SpeakerArr::kMono;
    assert(!audio->setBusArrangements(&mono, 1, &mono, 1));
    assert(!audio->setupProcessing(setup));
    assert(!component->setActive(1));
    assert(!audio->setProcessing(1));

    auto view = editor->createView("editor");
    assert(view);
    ViewRect rc;
    view->getSize(&rc);
    HWND window = CreateWindowW(L"STATIC", L"host", WS_POPUP, 0, 0, rc.right, rc.bottom,
                                 nullptr, nullptr, nullptr, nullptr);
    assert(window && !view->attached(window, "HWND"));
    auto latency = audio->getLatencySamples();
    assert(latency == 1456);
    printf("Editor %dx%d, latency %u samples\n", rc.right, rc.bottom, latency);

    double x[512]{}, y[512]{};
    double* in[] = {x};
    double* out[] = {y};
    AudioBusBuffers b, d;
    b.numChannels = d.numChannels = 1;
    b.channelBuffers64 = in;
    d.channelBuffers64 = out;
    ProcessData p;
    p.inputs = &b;
    p.outputs = &d;
    p.numInputs = p.numOutputs = 1;
    p.symbolicSampleSize = kSample64;
    p.processMode = kRealtime;

    // Compare the delayed bypass signal sample by sample across irregular callbacks.
    assert(!editor->setParamNormalized(1, 1));
    for (int i = 0; i < 5000; i += p.numSamples) {
        p.numSamples = 1 + (i * 19 + 23) % 501;
        for (int j = 0; j < p.numSamples; j++) x[j] = (i+j) * .0001;
        assert(!audio->process(p));
        for (int j = 0; j < p.numSamples; j++) {
            double expected = i+j < latency ? 0. : (i+j-latency) * .0001;
            assert(std::abs(y[j]-expected) < 1e-6);
        }
    }
    assert(!editor->setParamNormalized(1, 0));
    double peak = 0;
    for (int i = 0; i < 140; i++) {
        p.numSamples = 480;
        for (int j = 0; j < 480; j++) x[j] = .16 * sin((480*i+j)*.027) * sin(i*.11);
        assert(!audio->process(p));
        for (int j = 0; j < 480; j++) {
            assert(std::isfinite(y[j]));
            if (i > 30 && std::abs(y[j]) > peak) peak = std::abs(y[j]);
        }
    }
    assert(peak > .00001);
    view->removed();
    view->release();
    DestroyWindow(window);
    audio->setProcessing(0);
    component->setActive(0);
    audio->release();
    editor->release();
    component->terminate();
    component->release();
    factory->release();
    ((bool(*)())GetProcAddress(dll, "ExitDll"))();
    FreeLibrary(dll);
    puts("VST3 OK");
}
