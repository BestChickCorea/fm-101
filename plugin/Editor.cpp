// SPDX-License-Identifier: MPL-2.0
#include "Editor.h"
#include "BinaryData.h"
using namespace juce;

namespace {
const Colour BACK(0xff140f24), TRAY(0xff1f1838), EDGE(0xff3b3160), FACE(0xff2b2249), INK(0xfff6f1ff), QUIET(0xffa79cc4), LIT(0xfff25ac4),
    DIM(0xff6b3364), HELD(0xff8cffea), KEYW(0xffd9d5e6), KEYB(0xff0c0916);
Font face(float h, bool bold = true)
{
    static const auto b = Typeface::createSystemTypefaceFor(BinaryData::BarlowSemiCondensedBold_ttf, BinaryData::BarlowSemiCondensedBold_ttfSize);
    static const auto m = Typeface::createSystemTypefaceFor(BinaryData::BarlowSemiCondensedMedium_ttf, BinaryData::BarlowSemiCondensedMedium_ttfSize);
    return Font(FontOptions(bold ? b : m).withHeight(h));
}
const char* const BUTTON[] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
const char* const KNOB[] = {"SELECT", "ALGORITHM", "PRESETS", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
constexpr int TAP = 25;                          // ms: the FM-1 looks at its panel now and then, not at once
}

// Something to press or turn: a component each, so the keyboard and a screen reader find them
class Control : public Component, public SettableTooltipClient {
public:
    Control(const String& name, const String& how) : label(name) { setTitle(name); setDescription(how); setTooltip(how); setWantsKeyboardFocus(true); setMouseCursor(MouseCursor::PointingHandCursor); }
    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }
    String label;
protected:
    void ring(Graphics& g, Rectangle<float> r, float round) { if (hasKeyboardFocus(false)) { g.setColour(HELD); g.drawRoundedRectangle(r.reduced(1.0f), round, 2.0f); } }
};

class Panel : public Component, private Timer {
public:
    explicit Panel(Processor&);
    void paint(Graphics&) override;
    void press(int b, bool down);
    void latch(int b) { latched ^= 1u << b; send(); }
    void turn(int e, int n);
    void key(int k, bool down) { p.post(down ? Processor::KEY_DOWN : Processor::KEY_UP, k, 0, down ? 0 : TAP); }
    bool isDown(int b) const { return ((pressed | latched | (sel ? 1u << Fm101::SEL : 0u)) >> b & 1u) != 0; }
    Processor& p;
    uint32_t lit = 0, dim = 0, keysLit = 0, keysDim = 0;
private:
    void timerCallback() override;
    void send() { p.post(Processor::BUTTONS, (int)(pressed | latched | (sel ? 1u << Fm101::SEL : 0u)), 0, TAP); repaint(); }
    void shift(bool on) { if (on != sel) sel = on, send(); }

    struct Button : Control {
        Button(Panel& o, int i) : Control(BUTTON[i], i == Fm101::SEL ? "Hold with another button or knob. Shift does the same. Right-click keeps it down" : "Right-click keeps it down"), panel(o), id(i) {}
        void paint(Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced(2.0f);
            const bool on = panel.lit >> id & 1u, held = panel.isDown(id), half = panel.dim >> id & 1u;
            g.setColour(on ? LIT : half ? DIM : FACE);
            g.fillRoundedRectangle(r, 9.0f);
            g.setColour(held ? HELD : EDGE);
            g.drawRoundedRectangle(r, 9.0f, held ? 3.0f : 1.5f);
            g.setColour(on ? BACK : INK);
            g.setFont(face(21.0f));
            g.drawText(label, getLocalBounds(), Justification::centred);
            ring(g, getLocalBounds().toFloat(), 9.0f);
        }
        void mouseDown(const MouseEvent& e) override { if (e.mods.isPopupMenu()) panel.latch(id); else down = true, panel.press(id, true); }
        void mouseUp(const MouseEvent&) override { if (down) down = false, panel.press(id, false); }
        bool keyPressed(const KeyPress& k) override
        {
            if (k != KeyPress::returnKey && k != KeyPress::spaceKey) return false;
            panel.press(id, true); panel.press(id, false);
            return true;
        }
        std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override
        {
            return std::make_unique<AccessibilityHandler>(*this, AccessibilityRole::button,
                AccessibilityActions().addAction(AccessibilityActionType::press, [this] { panel.press(id, true); panel.press(id, false); }));
        }
        Panel& panel; const int id; bool down = false;
    };
    struct Knob : Control {
        Knob(Panel& o, int i) : Control(KNOB[i], "Drag up or down, or scroll. Arrow keys when it has the focus. With Shift: SEL + this knob"), panel(o), id(i) {}
        void paint(Graphics& g) override { dial(g, angle, INK); }
        void dial(Graphics& g, float a, Colour mark)
        {
            const float w = (float)getWidth(), r = 33.0f, x = w / 2, y = 62.0f;
            g.setFont(face(18.0f)); g.setColour(INK);
            g.drawText(label, 0, 0, getWidth(), 22, Justification::centred);
            g.setColour(EDGE); g.fillEllipse(x - r - 3, y - r - 3, 2 * r + 6, 2 * r + 6);
            g.setColour(FACE); g.fillEllipse(x - r, y - r, 2 * r, 2 * r);
            g.setColour(mark);
            g.drawLine(x + std::sin(a) * r * 0.45f, y - std::cos(a) * r * 0.45f, x + std::sin(a) * r * 0.85f, y - std::cos(a) * r * 0.85f, 4.0f);
            ring(g, {x - r - 7, y - r - 7, 2 * r + 14, 2 * r + 14}, r + 7);
        }
        virtual void by(int n) { angle += (float)n * 0.26f; panel.turn(id, n); repaint(); }
        void mouseDown(const MouseEvent& e) override { last = e.position.y; }
        void mouseDrag(const MouseEvent& e) override { const int n = (int)((last - e.position.y) / 7.0f); if (n) last -= (float)n * 7.0f, by(n); }
        void mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) override
        {
            const float d = std::fabs(w.deltaY) >= std::fabs(w.deltaX) ? w.deltaY : w.deltaX;      // (Shift turns a wheel sideways on a Mac)
            roll += (w.isReversed ? -d : d) * (w.isSmooth ? 16.0f : 5.0f);
            const int n = w.isSmooth || std::fabs(roll) >= 1.0f ? (int)roll : roll > 0 ? 1 : roll < 0 ? -1 : 0;
            if (n) roll = 0, by(n);
        }
        bool keyPressed(const KeyPress& k) override
        {
            const int c = k.getKeyCode();
            const int n = c == KeyPress::upKey || c == KeyPress::rightKey ? 1 : c == KeyPress::downKey || c == KeyPress::leftKey ? -1 : c == KeyPress::pageUpKey ? 10 : c == KeyPress::pageDownKey ? -10 : 0;
            if (n) by(n);
            return n != 0;
        }
        Panel& panel; const int id; float angle = 0, last = 0, roll = 0;
    };
    struct Volume : Knob {
        explicit Volume(Panel& o) : Knob(o, 0) { label = "VOLUME"; setTitle(label); setTooltip("How loud. Double-click: as it came"); setDescription(getTooltip()); }
        float turned() const { return -2.4f + 4.8f * panel.p.volume->getValue(); }
        void paint(Graphics& g) override { dial(g, turned(), LIT); }
        void to(float v) { auto* q = panel.p.volume; q->beginChangeGesture(); q->setValueNotifyingHost(jlimit(0.0f, 1.0f, v)); q->endChangeGesture(); repaint(); }
        void by(int n) override { to(panel.p.volume->getValue() + (float)n * 0.02f); }
        void mouseDoubleClick(const MouseEvent&) override { to(panel.p.volume->getDefaultValue()); }
    };
    struct Keys : Component {                    // F3 .. G5
        explicit Keys(Panel& o) : panel(o) { setTitle("Keys, F3 to G5"); setMouseCursor(MouseCursor::PointingHandCursor); }
        static bool black(int k) { const int n = (k + 5) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
        Rectangle<float> box(int k) const
        {
            const float w = (float)getWidth() / 16.0f, h = (float)getHeight();
            int white = 0;
            for (int i = 0; i < k; i++) white += !black(i);
            return black(k) ? Rectangle<float>((float)white * w - w * 0.3f, 0, w * 0.6f, h * 0.6f) : Rectangle<float>((float)white * w + 1.5f, 0, w - 3.0f, h);
        }
        int at(Point<float> q) const
        {
            for (int pass = 1; pass >= 0; pass--) for (int k = 0; k < Fm101::KEYS; k++) if (black(k) == (pass == 1) && box(k).contains(q)) return k;
            return -1;
        }
        void paint(Graphics& g) override
        {
            for (int pass = 0; pass < 2; pass++)
                for (int k = 0; k < Fm101::KEYS; k++) if (black(k) == (pass == 1)) {
                    const bool on = panel.keysLit >> k & 1u, half = panel.keysDim >> k & 1u;
                    g.setColour(on ? LIT : half ? (pass ? DIM : Colour(0xffe3b8d8)) : pass ? KEYB : KEYW);
                    g.fillRoundedRectangle(box(k), 5.0f);
                    if (pass) g.setColour(EDGE), g.drawRoundedRectangle(box(k), 5.0f, 1.5f);
                }
        }
        void go(int k) { if (k == now) return; if (now >= 0) panel.key(now, false); now = k; if (k >= 0) panel.key(k, true); }
        void mouseDown(const MouseEvent& e) override { go(at(e.position)); }
        void mouseDrag(const MouseEvent& e) override { go(at(e.position)); }
        void mouseUp(const MouseEvent&) override { go(-1); }
        Panel& panel; int now = -1;
    };
    struct Screen : Component {
        Screen() : image(Image::RGB, Fm101::SCREEN, Fm101::SCREEN, true) { setTitle("Screen"); setWantsKeyboardFocus(true); }
        void paint(Graphics& g) override
        {
            const float s = g.getInternalContext().getPhysicalPixelScaleFactor() * (float)getWidth() / Fm101::SCREEN;
            g.setImageResamplingQuality(std::fabs(s - std::round(s)) < 0.01f ? Graphics::lowResamplingQuality : Graphics::highResamplingQuality);
            g.drawImage(image, getLocalBounds().toFloat());
        }
        std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override { return std::make_unique<AccessibilityHandler>(*this, AccessibilityRole::staticText); }
        Image image;
    };
    OwnedArray<Button> buttons;
    OwnedArray<Knob> knobs;
    Volume vol;
    Keys keys;
    Screen screen;
    TooltipWindow tips{this, 900};
    uint32_t pressed = 0, latched = 0, shown = 0xFFFFFFFFu, selUntil = 0;
    bool sel = false, mouseSel = false;
    float drawnVolume = -1;
    String said, heard;
    int still = 0;
};

Panel::Panel(Processor& o) : p(o), vol(*this), keys(*this)
{
    setSize(Editor::W, Editor::H);
    addAndMakeVisible(screen);
    screen.setBounds(30, 30, 480, 480);
    for (int i = 0; i < Fm101::ENCODERS; i++) addAndMakeVisible(knobs.add(new Knob(*this, i)));
    for (int i = 0; i < 4; i++) knobs[Fm101::K1 + i]->setBounds(538 + i * 119, 34, 119, 102);
    addAndMakeVisible(vol);
    vol.setBounds(538, 158, 119, 102);
    int x = 657;
    for (int e : {(int)Fm101::SELECT, (int)Fm101::PRESETS, (int)Fm101::ALGORITHM}) knobs[e]->setBounds(x, 158, 119, 102), x += 119;
    for (int i = 0; i < Fm101::BUTTONS; i++) addAndMakeVisible(buttons.add(new Button(*this, i)));
    for (int i = 0; i < 12; i++) buttons[i]->setBounds(540 + i % 6 * 79, 290 + i / 6 * 66, 75, 58);
    buttons[Fm101::OCT_DN]->setBounds(540, 422, 154, 58);
    buttons[Fm101::OCT_UP]->setBounds(698, 422, 154, 58);
    addAndMakeVisible(keys);
    keys.setBounds(30, 536, Editor::W - 60, 124);
    startTimerHz(30);
    timerCallback();
}
void Panel::paint(Graphics& g)
{
    g.fillAll(BACK);
    g.setColour(TRAY);
    g.fillRoundedRectangle(526.0f, 20.0f, 500.0f, 500.0f, 16.0f);
    g.fillRoundedRectangle(20.0f, 20.0f, 500.0f, 500.0f, 16.0f);
    g.fillRoundedRectangle(20.0f, 528.0f, (float)Editor::W - 40.0f, 140.0f, 12.0f);
    g.setColour(LIT); g.setFont(face(34.0f)); g.drawText("FM 101", 866, 420, 148, 40, Justification::centredRight);
    g.setColour(QUIET); g.setFont(face(17.0f, false)); g.drawText(heard, 866, 454, 148, 24, Justification::centredRight);
    g.drawText("Shift = SEL.  Right-click a button to keep it down.  Drag or scroll a knob.  Lessons: SEL + HOME.", 30, 672, Editor::W - 60, 22, Justification::centredLeft);
}
void Panel::press(int b, bool down)
{
    if (down && ModifierKeys::getCurrentModifiers().isShiftDown() && b != Fm101::SEL) shift(true), mouseSel = true;
    pressed = down ? pressed | 1u << b : pressed & ~(1u << b);
    send();
    if (!down && mouseSel) mouseSel = false, shift(false);
}
void Panel::turn(int e, int n)
{
    if (ModifierKeys::getCurrentModifiers().isShiftDown()) shift(true), selUntil = Time::getMillisecondCounter() + 400;
    p.post(Processor::TURN, e, n, sel && !mouseSel ? TAP : 0);
}
void Panel::timerCallback()
{
    bool lights = false;
    p.with([&](Fm101& f) {
        const uint32_t n = f.frames();
        if (n != shown) {
            shown = n;
            uint32_t px[Fm101::SCREEN * Fm101::SCREEN];
            f.screen(px);
            Image::BitmapData d(screen.image, Image::BitmapData::writeOnly);
            for (int y = 0; y < Fm101::SCREEN; y++) for (int x = 0; x < Fm101::SCREEN; x++) d.setPixelColour(x, y, Colour(px[y * Fm101::SCREEN + x]));
            screen.repaint();
        }
        const uint32_t v[] = {f.litButtons(), f.dimButtons(), f.litKeys(), f.dimKeys()};
        lights = v[0] != lit || v[1] != dim || v[2] != keysLit || v[3] != keysDim;
        lit = v[0]; dim = v[1]; keysLit = v[2]; keysDim = v[3];
        if (heard.isEmpty()) heard = f.version();
        // what it says about the control turned last, for a screen reader, once it has settled
        const String s(f.says());
        if (s != said) said = s, still = 0;
        else if (still < 100 && ++still == 12 && s.trim().isNotEmpty()) screen.setDescription(String(f.words())), AccessibilityHandler::postAnnouncement(s, AccessibilityHandler::AnnouncementPriority::medium);
    });
    if (lights) { for (auto* b : buttons) b->repaint(); keys.repaint(); }
    if (drawnVolume != p.volume->getValue()) drawnVolume = p.volume->getValue(), vol.repaint();
    if (sel && !mouseSel && Time::getMillisecondCounter() > selUntil) shift(false);
}

Editor::Editor(Processor& o) : AudioProcessorEditor(o), p(o), panel(new Panel(o))
{
    const float s = jlimit(0.5f, 2.0f, p.scale.load());        // (before the limits below: they size the window, and that is kept)
    addAndMakeVisible(*panel);
    setResizable(true, true);
    setResizeLimits(W / 2, H / 2, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio((double)W / H);
    setSize(roundToInt((float)W * s), roundToInt((float)H * s));
}
Editor::~Editor() { p.post(Processor::BUTTONS, 0); }
void Editor::paint(Graphics& g) { g.fillAll(BACK); }
void Editor::resized()
{
    const float s = (float)getWidth() / (float)W;
    p.scale = s;
    panel->setTransform(AffineTransform::scale(s));
}
