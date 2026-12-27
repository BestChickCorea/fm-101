// SPDX-License-Identifier: MPL-2.0
// The plugin as a host uses it: every rate, automation, a project saved and opened, the window. plugin_test [picture.png]
#include "../Processor.h"
#include <cstdio>
using namespace juce;
static int bad;
static void check(bool ok, const String& what) { if (!ok) bad++, std::printf("FAIL %s\n", what.toRawUTF8()); }
static Param* find(Processor& p, const char* id) { for (auto* q : p.params) if (q->paramID == id) return q; return nullptr; }
static AudioBuffer<float> run(Processor& p, int blocks, int size, std::vector<std::pair<int, MidiMessage>> ev = {})
{
    AudioBuffer<float> all(2, blocks * size), b(2, size);
    for (int i = 0; i < blocks; i++) {
        MidiBuffer m;
        for (auto& [at, e] : ev) if (at / size == i) m.addEvent(e, at % size);
        p.processBlock(b, m);
        for (int c = 0; c < 2; c++) all.copyFrom(c, i * size, b, c, 0, size);
    }
    return all;
}
static double pitch(const AudioBuffer<float>& a, int from, int n, double rate)       // by its rising zero crossings
{
    const float* x = a.getReadPointer(0, from);
    double first = -1, last = 0; int k = 0;
    for (int i = 1; i < n; i++) if (x[i - 1] < 0 && x[i] >= 0) { const double t = i - x[i] / (double)(x[i] - x[i - 1]); if (first < 0) first = t; else k++; last = t; }
    return k ? k * rate / (last - first) : 0;
}
int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> made(createPluginFilter());
    auto& p = dynamic_cast<Processor&>(*made);
    check(p.params.size() == 77, "75 controls, the sound and the volume");
    check(find(p, "op1.ratio")->getText(find(p, "op1.ratio")->convertTo0to1(10), 0) == "x2.00", "values in the firmware's words");
    check(p.sound->getText(p.sound->convertTo0to1(1), 0).startsWith("F02 "), "sounds by name");
    check(std::abs(p.sound->convertFrom0to1(p.sound->getValueForText(p.sound->getText(p.sound->convertTo0to1(9), 0))) - 9) < 0.5f, "and back");

    std::vector<int> late;
    for (double rate : {44100.0, 48000.0, 96000.0, 22050.0, 192000.0}) {
        p.setRateAndBufferSizeDetails(rate, 512);
        p.prepareToPlay(rate, 512);
        p.sound->now = 0;                       // F01, one sine: A4 is 440 Hz whatever the rate
        run(p, 40, 512);
        const auto a = run(p, (int)(rate / 512), 512, {{100, MidiMessage::noteOn(1, 69, (uint8)100)}});
        const double hz = pitch(a, (int)(rate / 2), (int)(rate / 3), rate);
        check(std::abs(hz - 440.0) < 0.3, "in tune at " + String(rate) + ": " + String(hz, 3));
        check(a.getMagnitude(0, a.getNumSamples()) > 0.02f, "sounds at " + String(rate));
        run(p, (int)(rate / 256), 512, {{0, MidiMessage::noteOff(1, 69)}});
    }
    p.prepareToPlay(48000, 64);
    for (int k = 0; k < 40; k++) {                            // how long after its time a note begins
        const int at = 64 + k * 37;
        const auto a = run(p, 90, 64, {{at, MidiMessage::noteOn(1, 72, (uint8)127)}});
        int i = at; while (i < a.getNumSamples() && std::abs(a.getSample(0, i)) < 1e-4f) i++;
        late.push_back(i - at);
        run(p, 800, 64, {{0, MidiMessage::noteOff(1, 72)}});
    }
    std::sort(late.begin(), late.end());
    std::printf("a note begins %.1f to %.1f ms after its time (the host makes up for %.1f of that)\n", late.front() / 48.0, late.back() / 48.0, p.getLatencySamples() / 48.0);
    check(late.back() < 48 * 9 && late.front() >= p.getLatencySamples(), "notes in time");

    // the host turns, the firmware follows; the panel turns, the host is told
    auto* ratio = find(p, "op2.ratio");
    ratio->setValueNotifyingHost(ratio->convertTo0to1(27));
    run(p, 4, 64);
    check(p.with([&](Fm101& f) { return f.values()[(size_t)ratio->index]; }) == 27, "automation reaches it");
    p.sound->setValueNotifyingHost(p.sound->convertTo0to1(6));
    run(p, 4, 64);
    check(ratio->now != 27 && ratio->now == p.with([&](Fm101& f) { return f.values()[(size_t)ratio->index]; }), "a new sound's values reach the host");
    const int bright = find(p, "brightness")->now;
    p.post(Processor::TURN, Fm101::K1, -5);
    run(p, 200, 64);
    { MemoryBlock m; p.getStateInformation(m); }
    check(find(p, "brightness")->now < bright, "a knob on the panel reaches the host");

    // a project: closed and opened, and opened by another instance
    p.post(Processor::BUTTONS, 1 << Fm101::SAVE, 0, 30); p.post(Processor::BUTTONS, 0, 0, 60); p.post(Processor::BUTTONS, 1 << Fm101::SAVE, 0, 60); p.post(Processor::BUTTONS, 0, 0, 60);
    run(p, 8000, 64);
    ratio->setValueNotifyingHost(ratio->convertTo0to1(31));
    find(p, "rhythm.tempo")->setValueNotifyingHost(find(p, "rhythm.tempo")->convertTo0to1(97));
    find(p, "settings.theme")->setValueNotifyingHost(find(p, "settings.theme")->convertTo0to1(0));
    p.volume->setValueNotifyingHost(0.5f);
    MemoryBlock state;
    p.getStateInformation(state);
    std::unique_ptr<AudioProcessor> made2(createPluginFilter());
    auto& q = dynamic_cast<Processor&>(*made2);
    q.setStateInformation(state.getData(), (int)state.getSize());
    q.prepareToPlay(48000, 64);
    run(q, 100, 64);
    int differ = 0;
    for (size_t i = 0; i < p.params.size(); i++) if (p.params[i]->now != q.params[i]->now) differ++, std::printf("  %s: %d, %d\n", p.params[i]->paramID.toRawUTF8(), (int)p.params[i]->now, (int)q.params[i]->now);
    check(differ == 0, "a project opens as it was saved");
    check(q.sound->now >= 48 && q.with([](Fm101& f) { return f.state().name; }) == p.with([](Fm101& f) { return f.state().name; }), "with the player's own sound");
    q.setStateInformation("rubbish", 7);
    check(q.sound->now >= 48, "rubbish changes nothing");

    q.sound->setValueNotifyingHost(q.sound->convertTo0to1(6));
    q.post(Processor::BUTTONS, 1 << Fm101::EDIT, 0, 30); q.post(Processor::BUTTONS, 0, 0, 60);
    run(q, 200, 64);
    run(q, 60, 64, {{0, MidiMessage::noteOn(1, 60, (uint8)110)}, {0, MidiMessage::noteOn(1, 67, (uint8)110)}, {0, MidiMessage::noteOn(1, 72, (uint8)110)}});
    q.post(Processor::TURN, Fm101::K3, 5);
    run(q, 500, 64);
    std::unique_ptr<AudioProcessorEditor> ed(q.createEditor());
    check(ed->getWidth() == 1040 && ed->isResizable(), "the window");
    if (argc > 1) {
        const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        File f = File::getCurrentWorkingDirectory().getChildFile(argv[1]);
        f.deleteFile();
        FileOutputStream o(f);
        PNGImageFormat().writeImageToStream(img, o);
    }
    std::printf(bad ? "plugin: %d failed\n" : "plugin: all checks passed\n", bad);
    return bad ? 1 : 0;
}
