// SPDX-License-Identifier: MPL-2.0
// The window: the FM-1's screen, large, with its knobs, buttons and keys. What they do is the firmware's business.
#pragma once
#include "Processor.h"

class Panel;
class Editor : public juce::AudioProcessorEditor {
public:
    explicit Editor(Processor&);
    ~Editor() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    static constexpr int W = 1040, H = 700;
private:
    Processor& p;
    std::unique_ptr<Panel> panel;
};
