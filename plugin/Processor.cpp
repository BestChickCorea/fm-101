// SPDX-License-Identifier: MPL-2.0
#include "Processor.h"
#include "Editor.h"

// ---- a control
Param::Param(Processor& p, int i, const juce::String& id, const juce::String& name, int l, int h, int d, bool li, bool au)
    : juce::RangedAudioParameter(juce::ParameterID(id, 1), name), now(d), known(d), index(i), lo(l), hi(h), def(d), list(li),
      automate(au), owner(p), range((float)l, (float)h, 1.0f)
{
}
juce::String Param::getText(float v, int) const
{
    const int n = juce::roundToInt(convertFrom0to1(v));
    if (index == VOLUME) return juce::String(n) + "%";
    return owner.with([&](Fm101& f) { return juce::String(index == SOUND ? f.slotName(n) : f.text(index, n)); });
}
float Param::getValueForText(const juce::String& t) const
{
    if (index != VOLUME)
        for (int n = lo; n <= hi; n++)
            if (getText(convertTo0to1((float)n), 0).equalsIgnoreCase(t.trim())) return convertTo0to1((float)n);
    return convertTo0to1((float)juce::jlimit(lo, hi, t.retainCharacters("-0123456789").getIntValue()));
}

// ---- the instrument
Processor::Processor() : juce::AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)), fm(new Fm101)
{
    const auto values = fm->values();
    auto add = [this](Param* p) { params.push_back(p); addParameter(p); return p; };
    sound = add(new Param(*this, Param::SOUND, "sound", "SOUND", 0, juce::jmax(1, fm->slots() - 1), fm->state().slot, false, true));
    volume = add(new Param(*this, Param::VOLUME, "volume", "VOLUME", 0, 100, 68, false, true));
    int i = 0;
    for (const auto& c : fm->controls()) {
        juce::String name(c.label), key(c.key);
        if (c.scope == 2 && !key.startsWith("rhythm.")) name = key.upToFirstOccurrenceOf(".", false, false).toUpperCase() + " " + name;
        add(new Param(*this, i, key, name, c.lo, c.hi, i < (int)values.size() ? values[(size_t)i] : c.lo, c.list, c.scope != 1));
        i++;
    }
    rs.prepare(Fm101::RATE, 48000.0);
    startTimerHz(30);
}
void Processor::prepareToPlay(double rate, int)
{
    const juce::ScopedLock l(lock);
    rs.prepare(Fm101::RATE, rate);
    setLatencySamples(rs.latency());
}
void Processor::reset()
{
    const juce::ScopedLock l(lock);
    for (int c = 0; c < 16; c++) fm->midi((uint8_t)(0xB0 | c), 123, 0);
}

void Processor::toFm()
{
    if (sound->now != sound->known) {            // first: the rest are of the sound it brings
        std::vector<std::pair<int, int>> over;
        for (auto* p : params) if (p->index >= 0 && p->now != p->known) over.push_back({p->index, p->now});
        sound->known = sound->now;
        fm->load(sound->known);
        fm->set(over);
        fromFm();
    }
    if (volume->now != volume->known) {
        volume->known = volume->now;
        fm->master(volume->known * Fm101::MASTER / 68);
    }
    std::vector<std::pair<int, int>> iv;
    for (auto* p : params) if (p->index >= 0 && p->now != p->known) iv.push_back({p->index, p->now}), p->known = p->now;
    if (!iv.empty()) fm->set(iv), fromFm();      // (it may have had its own idea: more hits than steps, a lesson's lock)
}
void Processor::fromFm()
{
    const auto v = fm->values();
    auto take = [](Param* p, int n) { if (p->known != n || p->now != n) p->now = p->known = n, p->tell = true; };
    for (auto* p : params) if (p->index >= 0 && p->index < (int)v.size()) take(p, v[(size_t)p->index]);
    take(sound, fm->state().slot);
}
void Processor::post(In what, int a, int b, int afterMs)
{
    const juce::ScopedLock l(lock);
    const uint32_t now = fm->now(), at = lastPost + (uint32_t)afterMs;       // afterMs: at least that long after the one before
    lastPost = (int32_t)(at - now) > 0 ? at : now;
    events.push_back({lastPost, what, a, b});
}
void Processor::render(float* l, float* r, int n)            // the host's frames
{
    rs.process(l, r, n, [this](float* a, float* b, int k) {
        while (k > 0) {
            while (!events.empty() && (int32_t)(fm->now() - events.front().at) >= 0) {
                const Event e = events.front();
                events.pop_front();
                if (e.what == BUTTONS) fm->buttons((uint32_t)e.a);
                else if (e.what == TURN) fm->turn(e.a, e.b);
                else fm->key(e.a, e.what == KEY_DOWN);
            }
            const int m = events.empty() ? k : juce::jmin(k, 32);
            fm->render(a, b, m);
            a += m; b += m; k -= m;
        }
    });
}
void Processor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const juce::ScopedLock l(lock);
    lastBlock = juce::Time::getMillisecondCounter();
    toFm();
    float *a = buf.getWritePointer(0), *b = buf.getWritePointer(1);
    int at = 0;
    const int n = buf.getNumSamples();
    for (const auto m : midi) {
        const int to = juce::jlimit(at, n, m.samplePosition);
        if (to > at) render(a + at, b + at, to - at), at = to;
        if (m.numBytes >= 1 && m.numBytes <= 3 && m.data[0] < 0xF0)
            fm->midi(m.data[0], m.numBytes > 1 ? m.data[1] : 0, m.numBytes > 2 ? m.data[2] : 0);
    }
    if (n > at) render(a + at, b + at, n - at);
    midi.clear();
}
void Processor::timerCallback()                  // the message thread
{
    std::vector<Param*> told;
    {
        const juce::ScopedLock l(lock);
        const auto now = juce::Time::getMillisecondCounter();
        toFm();
        if (now - lastBlock > 250 && getActiveEditor() != nullptr) {       // the host isn't asking for sound: the screen goes on
            float x[128], y[128];
            for (int left = (int)(juce::jmin((juce::uint32)100, now - lastIdle) * Fm101::RATE / 1000.0); left > 0; left -= 128) render(x, y, 128);
        }
        lastIdle = now;
        fromFm();
        for (auto* p : params) if (p->tell) p->tell = false, told.push_back(p);
    }
    for (auto* p : told) p->beginChangeGesture(), p->sendValueChangedMessageToListeners(p->getValue()), p->endChangeGesture();
}

// ---- a project keeps what the FM-1 would (its saved sounds and settings) and every control as it is now, by name
void Processor::getStateInformation(juce::MemoryBlock& out)
{
    juce::XmlElement x("FM101");
    {
        const juce::ScopedLock l(lock);
        toFm();
        fromFm();
        x.setAttribute("format", 1);
        x.setAttribute("firmware", juce::String(fm->version()));
        x.setAttribute("factory", fm->factory());
        x.setAttribute("sound", sound->known);
        x.setAttribute("volume", volume->known);
        x.setAttribute("scale", (double)scale.load());
        for (auto* p : params) if (p->index >= 0) {
            auto* e = x.createNewChildElement("control");
            e->setAttribute("key", p->paramID);
            e->setAttribute("value", p->known);
        }
        int i = 0;
        for (const auto& s : fm->store()) x.createNewChildElement("saved")->setAttribute("object", i++),
            x.getChildElement(x.getNumChildElements() - 1)->addTextElement(juce::Base64::toBase64(s.data(), s.size()));
    }
    copyXmlToBinary(x, out);
}
void Processor::setStateInformation(const void* data, int size)
{
    const auto x = getXmlFromBinary(data, size);
    if (x == nullptr || !x->hasTagName("FM101")) return;
    std::vector<Fm101::Bytes> st;
    for (auto* e : x->getChildWithTagNameIterator("saved")) {
        const auto i = (size_t)juce::jlimit(0, 15, e->getIntAttribute("object"));
        juce::MemoryOutputStream m;
        if (!juce::Base64::convertFromBase64(m, e->getAllSubText())) continue;
        if (st.size() <= i) st.resize(i + 1);
        const auto* p = static_cast<const uint8_t*>(m.getData());
        st[i].assign(p, p + m.getDataSize());
    }
    auto next = std::make_unique<Fm101>(st);                 // a fresh one, as when an FM-1 is switched on
    int slot = x->getIntAttribute("sound");
    const int was = x->getIntAttribute("factory", next->factory());
    if (slot >= was) slot += next->factory() - was;          // (the bank has grown since: your own sounds come after it)
    if (slot != next->state().slot) next->load(slot);
    const auto v = next->values();
    std::vector<std::pair<int, int>> iv;
    for (auto* e : x->getChildWithTagNameIterator("control"))
        for (auto* p : params)
            if (p->index >= 0 && p->index < (int)v.size() && p->paramID == e->getStringAttribute("key") && v[(size_t)p->index] != e->getIntAttribute("value"))
                iv.push_back({p->index, e->getIntAttribute("value")});
    next->set(iv);
    next->set(iv);                                           // (twice: one may have waited for another, as hits do for steps)
    const juce::ScopedLock l(lock);
    fm.swap(next);
    events.clear();
    lastPost = 0;
    volume->now = volume->known = juce::jlimit(0, 100, x->getIntAttribute("volume", 68));
    volume->tell = true;
    fm->master(volume->known * Fm101::MASTER / 68);
    scale = (float)x->getDoubleAttribute("scale", 1.0);
    fromFm();
}
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
