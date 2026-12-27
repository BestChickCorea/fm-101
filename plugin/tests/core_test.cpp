// SPDX-License-Identifier: MPL-2.0
// The plugin's FM 101 without a host. Prints its sound's fingerprint for tests/plugin_core.mjs to compare with the browser emulator's.
#include "../Fm101.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
static int bad;
static void check(bool ok, const char* what) { if (!ok) bad++, std::printf("FAIL %s\n", what); }
static uint32_t hash(uint32_t h, const float* p, int n)
{
    for (int i = 0; i < n; i++) { uint32_t u; std::memcpy(&u, p + i, 4); for (int k = 0; k < 4; k++) h = (h ^ (u >> 8 * k & 255u)) * 16777619u; }
    return h;
}
static float run(Fm101& f, int blocks, uint32_t* h = nullptr)
{
    float l[128], r[128], top = 0;
    for (int b = 0; b < blocks; b++) {
        f.render(l, r, 128);
        if (h) *h = hash(hash(*h, l, 128), r, 128);
        for (float v : l) top = std::max(top, std::fabs(v));
    }
    return top;
}
int main()
{
    Fm101 a;
    const auto t0 = std::chrono::steady_clock::now();
    uint32_t h = 2166136261u;
    run(a, 300, &h);
    const int chord[] = {60, 64, 67, 71};
    for (int slot = 0; slot < 48; slot++) {                  // every factory sound, by MIDI
        check(a.load(slot), "a sound loads");
        for (int n : chord) a.midi(0x90, (uint8_t)n, 100);
        const float top = run(a, 80, &h);
        if (top < 0.002f) bad++, std::printf("FAIL F%02d is silent (%.4f)\n", slot + 1, (double)top);      // (a pad has only begun by now)
        for (int n : chord) a.midi(0x80, (uint8_t)n, 0);
        run(a, 60, &h);
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), sound = (300 + 48 * 140) * 128 / Fm101::RATE;
    std::printf("sound %08x\n", h);
    check(a.controls().size() == 75, "75 controls");
    check(a.controls()[0].key == "op1.ratio" && a.controls()[33].choices.size() == 5, "described by the firmware");
    check(!a.version().empty(), "its version");

    // two at once don't share anything; what one saved and was set to makes another the same
    Fm101 b;
    a.load(9);
    run(a, 10);
    auto v = a.values();
    a.set({{0, 7}, {33, 4}, {58, 133}});
    v = a.values();
    check(v[0] == 7 && v[33] == 4 && v[58] == 133, "set and read");
    check(b.values()[58] != 133, "another keeps its own");
    a.buttons(1u << Fm101::SAVE); run(a, 20); a.buttons(0); run(a, 20);       // SAVE twice, by hand: into U01
    a.buttons(1u << Fm101::SAVE); run(a, 20); a.buttons(0); run(a, 2000);
    check(!a.state().unsaved && a.state().slot >= 48, "saved, and written");
    Fm101 c(a.store());
    check(c.state().slot == a.state().slot && c.state().name == a.state().name, "its saved sound comes back");
    check(c.values()[0] == 7 && c.values()[33] == 4, "as it was");
    std::vector<uint32_t> s0(57600), s1(57600);
    a.screen(s0.data()); a.turn(Fm101::K1, 3); run(a, 60); a.screen(s1.data());
    check(s0 != s1, "a knob shows");
    std::printf("%s, %.1f%% of one core here\n", bad ? "plugin core: FAILED" : "plugin core: all checks passed", 100 * secs / sound);
    return bad ? 1 : 0;
}
