// SPDX-License-Identifier: MPL-2.0
#pragma once
#include <deque>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Fm101.h"
#include "Resampler.h"

class Processor;
// One of the firmware's controls, as the host sees it: a whole number in the firmware's range, in the firmware's words
class Param : public juce::RangedAudioParameter {
public:
    Param(Processor&, int index, const juce::String& id, const juce::String& name, int lo, int hi, int def, bool list, bool automate);
    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
    float getValue() const override { return convertTo0to1((float)now.load()); }
    void setValue(float v) override { now = juce::roundToInt(convertFrom0to1(v)); }
    float getDefaultValue() const override { return convertTo0to1((float)def); }
    int getNumSteps() const override { return hi - lo + 1; }
    bool isDiscrete() const override { return list; }
    bool isAutomatable() const override { return automate; }
    juce::String getText(float v, int) const override;
    float getValueForText(const juce::String&) const override;
    std::atomic<int> now;                        // what the host has it at
    int known;                                   // and what the FM 101 was last known to have (under the lock)
    bool tell = false;                           // it changed in there: the host is to be told (under the lock)
    const int index, lo, hi, def;                // index: the firmware's number, or SOUND, VOLUME
    const bool list, automate;
    enum { SOUND = -1, VOLUME = -2 };
private:
    Processor& owner;
    juce::NormalisableRange<float> range;
};

class Processor : public juce::AudioProcessor, private juce::Timer {
public:
    Processor();
    ~Processor() override { stopTimer(); }

    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "FM 101"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // the window's: everything on it goes in as a hand's would, in the FM-1's own time (a tap is never too short to count)
    enum In { BUTTONS, KEY_DOWN, KEY_UP, TURN };
    void post(In what, int a, int b = 0, int afterMs = 0);
    template <class F> auto with(F f) { const juce::ScopedLock l(lock); return f(*fm); }
    std::vector<Param*> params;
    Param *sound = nullptr, *volume = nullptr;
    std::atomic<float> scale{1.0f};              // the window's size, kept with the project

private:
    struct Event { uint32_t at; In what; int a, b; };
    void timerCallback() override;
    void toFm();                                 // the host's changes in, under the lock
    void fromFm();                               // the FM 101's own out, under the lock
    void render(float* l, float* r, int n);
    juce::CriticalSection lock;
    std::unique_ptr<Fm101> fm;
    Resampler rs;
    std::deque<Event> events;
    uint32_t lastPost = 0;
    std::atomic<juce::uint32> lastBlock{0};
    juce::uint32 lastIdle = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
