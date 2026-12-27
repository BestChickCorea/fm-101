// SPDX-License-Identifier: MPL-2.0
// One FM 101: the whole firmware on a simulated FM-1, as the browser emulator runs it (plugin/translate.sh). No framework here:
// tests/core_test.cpp holds its sound to the emulator's, sample for sample. One thread at a time: the caller locks.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Fm101 {
public:
    static constexpr double RATE = 72000000.0 / 1632.0;      // 44,117.647 Hz, the FM-1's
    static constexpr int SCREEN = 240, KEYS = 27, MASTER = 2800, MASTER_MAX = 4096;
    enum { FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCT_DN, OCT_UP, BUTTONS };       // plat.h B_*
    enum { SELECT, ALGORITHM, PRESETS, K1, K2, K3, K4, ENCODERS };                                         // plat.h EN_*
    using Bytes = std::vector<uint8_t>;
    struct Control { std::string key, label; int lo, hi, scope; bool list; std::vector<std::string> choices; };
    struct State { int slot = 0; bool unsaved = false; std::string name; };

    explicit Fm101(const std::vector<Bytes>& store = {});    // starts, with what it had saved (an empty one: nothing)
    ~Fm101();
    Fm101(const Fm101&) = delete;
    Fm101& operator=(const Fm101&) = delete;
    bool ok() const;                                         // false: it stopped (never seen; then it is silent)

    void render(float* l, float* r, int n);                  // n frames at RATE; time in there goes on with them
    void midi(uint8_t status, uint8_t d1, uint8_t d2);
    void buttons(uint32_t mask);                             // held now, a bit each
    void key(int k, bool down);
    void turn(int encoder, int clicks);
    void master(int v);                                      // 0 .. MASTER_MAX
    uint32_t litButtons(), dimButtons(), litKeys(), dimKeys();
    uint32_t frames();                                       // goes up when the screen changes
    void screen(uint32_t* argb);                             // SCREEN x SCREEN
    uint32_t now();                                          // ms

    // app/remote.inc: the controls as the firmware describes them
    const std::vector<Control>& controls();
    std::vector<int> values();
    void set(const std::vector<std::pair<int, int>>& iv);
    std::string text(int control, int value);
    State state();
    bool load(int slot);
    std::string slotName(int slot);                          // "F02 GLASS EP"
    int slots(), factory();
    std::string version();
    std::string words(), says();                             // the whole screen; the control turned last and what it is doing

    std::vector<Bytes> store();                              // what it has saved
private:
    Bytes ask(uint8_t cmd, const Bytes& args = {});
    struct Impl;
    std::unique_ptr<Impl> m;
};
