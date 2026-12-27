// SPDX-License-Identifier: MPL-2.0
#include "Fm101.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>
extern "C" {
#include "firmware.h"
}

// what the firmware's C library asks of the computer: only the time, which here is the sound's own
struct w2c_wasi__snapshot__preview1 { uint64_t ns = 0; w2c_fm101* fw = nullptr; };
using Wasi = struct w2c_wasi__snapshot__preview1;
static void put(Wasi* w, uint32_t at, const void* p, size_t n)
{
    auto* mem = w2c_fm101_memory(w->fw);
    if (at + n <= mem->size) std::memcpy(mem->data + at, p, n);
}
extern "C" {
u32 w2c_wasi__snapshot__preview1_clock_time_get(Wasi* w, u32, u64, u32 out) { put(w, out, &w->ns, 8); return 0; }
u32 w2c_wasi__snapshot__preview1_environ_get(Wasi*, u32, u32) { return 0; }
u32 w2c_wasi__snapshot__preview1_environ_sizes_get(Wasi* w, u32 a, u32 b) { u32 z = 0; put(w, a, &z, 4); put(w, b, &z, 4); return 0; }
u32 w2c_wasi__snapshot__preview1_fd_close(Wasi*, u32) { return 0; }
u32 w2c_wasi__snapshot__preview1_fd_fdstat_get(Wasi*, u32, u32) { return 0; }
u32 w2c_wasi__snapshot__preview1_fd_seek(Wasi*, u32, u64, u32, u32) { return 0; }
u32 w2c_wasi__snapshot__preview1_fd_write(Wasi* w, u32, u32, u32, u32 out) { u32 z = 0; put(w, out, &z, 4); return 0; }
void w2c_wasi__snapshot__preview1_proc_exit(Wasi*, u32) { throw std::runtime_error("the firmware ended"); }
// a fault in there ends that FM 101, not the host (the C is compiled to let this pass: CMakeLists.txt)
void fm101_trap(wasm_rt_trap_t code) { throw std::runtime_error(wasm_rt_strerror(code)); }
}

struct Fm101::Impl {
    w2c_fm101 fw{};
    Wasi wasi;
    bool ok = false;
    uint32_t held = 0;
    std::vector<Control> controls;
    uint8_t* at(uint32_t p, size_t n)
    {
        auto* mem = w2c_fm101_memory(&fw);
        if (p + n > mem->size) throw std::runtime_error("out of its memory");
        return mem->data + p;
    }
};
template <class F, class R> static R guard(bool& ok, R none, F f)
{
    if (!ok) return none;
    try { return f(); } catch (const std::exception&) { ok = false; return none; }
}
#define TRY(none, ...) guard(m->ok, none, [&] { __VA_ARGS__ })

Fm101::Fm101(const std::vector<Bytes>& st) : m(new Impl)
{
    static const bool rt = (wasm_rt_init(), true);
    (void)rt;
    m->wasi.fw = &m->fw;
    m->ok = true;
    TRY(0,
        wasm2c_fm101_instantiate(&m->fw, &m->wasi);
        w2c_fm101_0x5Finitialize(&m->fw);
        const uint32_t max = w2c_fm101_web_store_max(&m->fw);
        for (uint32_t i = 0; i < st.size() && i < w2c_fm101_web_nobj(&m->fw); i++) {
            if (st[i].empty()) continue;
            const uint32_t n = std::min<uint32_t>((uint32_t)st[i].size(), max);
            std::memcpy(m->at(w2c_fm101_web_store(&m->fw, i), n), st[i].data(), n);
            w2c_fm101_web_store_set_len(&m->fw, i, n);
        }
        w2c_fm101_web_master(&m->fw, MASTER);
        w2c_fm101_web_boot(&m->fw);
        return 0;);
}
Fm101::~Fm101() { wasm2c_fm101_free(&m->fw); }
bool Fm101::ok() const { return m->ok; }

void Fm101::render(float* l, float* r, int n)
{
    while (n > 0) {
        const int k = std::min(n, 128);
        const bool done = TRY(false,
            w2c_fm101_web_render(&m->fw, (u32)k);
            std::memcpy(l, m->at(w2c_fm101_web_out_l(&m->fw), 4u * (size_t)k), 4u * (size_t)k);
            std::memcpy(r, m->at(w2c_fm101_web_out_r(&m->fw), 4u * (size_t)k), 4u * (size_t)k);
            m->wasi.ns += (uint64_t)(k * 1e9 / RATE);
            return true;);
        if (!done) std::fill(l, l + k, 0.0f), std::fill(r, r + k, 0.0f);
        l += k; r += k; n -= k;
    }
}
void Fm101::midi(uint8_t s, uint8_t a, uint8_t b)
{
    TRY(0, w2c_fm101_web_midi_in(&m->fw, 0, (u32)(s >> 4) | (u32)s << 8 | (u32)a << 16 | (u32)b << 24); return 0;);
}
void Fm101::buttons(uint32_t mask) { TRY(0, w2c_fm101_web_buttons(&m->fw, mask); return 0;); }
void Fm101::key(int k, bool down)
{
    if (k < 0 || k >= KEYS) return;
    m->held = down ? m->held | 1u << k : m->held & ~(1u << k);
    TRY(0, w2c_fm101_web_keys(&m->fw, m->held); return 0;);
}
void Fm101::turn(int e, int n) { TRY(0, w2c_fm101_web_enc(&m->fw, (u32)e, (u32)n); return 0;); }
void Fm101::master(int v) { TRY(0, w2c_fm101_web_master(&m->fw, (u32)std::clamp(v, 0, MASTER_MAX)); return 0;); }
uint32_t Fm101::litButtons() { return TRY(0u, return (uint32_t)w2c_fm101_web_lit_buttons(&m->fw);); }
uint32_t Fm101::dimButtons() { return TRY(0u, return (uint32_t)w2c_fm101_web_dim_buttons(&m->fw);); }
uint32_t Fm101::litKeys() { return TRY(0u, return (uint32_t)w2c_fm101_web_lit_keys(&m->fw);); }
uint32_t Fm101::dimKeys() { return TRY(0u, return (uint32_t)w2c_fm101_web_dim_keys(&m->fw);); }
uint32_t Fm101::frames() { return TRY(0u, return (uint32_t)w2c_fm101_web_blits(&m->fw);); }
uint32_t Fm101::now() { return TRY(0u, return (uint32_t)w2c_fm101_web_now(&m->fw);); }
void Fm101::screen(uint32_t* out)
{
    TRY(0,
        const uint8_t* p = m->at(w2c_fm101_web_fb(&m->fw), SCREEN * SCREEN * 2);
        for (int i = 0; i < SCREEN * SCREEN; i++, p += 2) {              // RGB565, the high byte first
            const uint32_t v = (uint32_t)p[0] << 8 | p[1], r = v >> 11, g = v >> 5 & 63u, b = v & 31u;
            out[i] = 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
        }
        return 0;);
}

// ---- app/remote.inc: F0 7D 46 4D cmd .. F7, answered by cmd | 40
static int in2(const uint8_t* p) { return p[0] << 7 | p[1]; }
static void add2(Fm101::Bytes& b, int v) { b.push_back((uint8_t)(v >> 7 & 0x7F)); b.push_back((uint8_t)(v & 0x7F)); }
static std::string word(const Fm101::Bytes& b, size_t& at)
{
    std::string s;
    while (at < b.size() && b[at]) s += (char)b[at++];
    at++;
    return s;
}
Fm101::Bytes Fm101::ask(uint8_t cmd, const Bytes& args)
{
    return TRY(Bytes{},
        Bytes f{0xF0, 0x7D, 0x46, 0x4D, cmd};
        f.insert(f.end(), args.begin(), args.end());
        f.push_back(0xF7);
        w2c_fm101_web_sx_out_clear(&m->fw);
        std::memcpy(m->at(w2c_fm101_web_sx_in_buf(&m->fw), f.size()), f.data(), f.size());
        w2c_fm101_web_sx_in(&m->fw, (u32)f.size());
        const uint32_t n = w2c_fm101_web_sx_out_len(&m->fw);
        const uint8_t* p = m->at(w2c_fm101_web_sx_out_buf(&m->fw), n);
        Bytes out(p, p + n);
        w2c_fm101_web_sx_out_clear(&m->fw);
        if (n < 6u || out[4] != (cmd | 0x40)) return Bytes{};
        return Bytes(out.begin() + 5, out.end() - 1););
}
const std::vector<Fm101::Control>& Fm101::controls()
{
    if (m->controls.empty()) {
        const Bytes h = ask(1);
        const int n = h.size() > 3 ? in2(&h[1]) : 0;
        for (int i = 0; i < n; i++) {
            Bytes q;
            add2(q, i);
            const Bytes a = ask(2, q);
            if (a.size() < 9) break;
            Control c;
            c.scope = a[2]; c.list = a[3] != 0; c.lo = in2(&a[4]) - 8192; c.hi = in2(&a[6]) - 8192;
            size_t at = 8;
            c.key = word(a, at);
            c.label = word(a, at);
            if (c.list) {
                std::string s;
                for (; at < a.size(); at++) { if (a[at] == 10) { c.choices.push_back(s); s.clear(); } else s += (char)a[at]; }
                c.choices.push_back(s);
            }
            m->controls.push_back(c);
        }
    }
    return m->controls;
}
std::vector<int> Fm101::values()
{
    const Bytes a = ask(3);
    std::vector<int> v;
    for (size_t i = 0; i + 1 < a.size(); i += 2) v.push_back(in2(&a[i]) - 8192);
    return v;
}
void Fm101::set(const std::vector<std::pair<int, int>>& iv)
{
    for (size_t k = 0; k < iv.size(); k += 50) {             // (640 bytes a message at most)
        Bytes q;
        for (size_t i = k; i < iv.size() && i < k + 50; i++) add2(q, iv[i].first), add2(q, iv[i].second + 8192);
        ask(4, q);
    }
}
std::string Fm101::text(int c, int v)
{
    Bytes q;
    add2(q, c);
    add2(q, v + 8192);
    const Bytes a = ask(8, q);
    size_t at = 2;
    return a.size() > 2 ? word(a, at) : std::string();
}
Fm101::State Fm101::state()
{
    const Bytes a = ask(5);
    State s;
    if (a.size() > 15) {
        size_t at = 15;
        s.slot = in2(&a[0]);
        s.unsaved = (a[2] & 64) != 0;
        s.name = word(a, at);
    }
    return s;
}
bool Fm101::load(int slot)
{
    Bytes q{1};
    add2(q, slot);
    const Bytes a = ask(6, q);
    return a.size() > 1 && a[1] == 0;
}
std::string Fm101::version() { const Bytes h = ask(1); return h.size() > 8 ? std::string(h.begin() + 8, h.end()) : std::string(); }
int Fm101::slots() { const Bytes h = ask(1); return h.size() > 6 ? in2(&h[3]) : 0; }
int Fm101::factory() { const Bytes h = ask(1); return h.size() > 6 ? in2(&h[5]) : 0; }
std::string Fm101::slotName(int slot)
{
    Bytes q;
    add2(q, slot);
    const Bytes a = ask(7, q);
    size_t at = 2;
    return a.size() > 2 ? word(a, at) : std::string();
}
static std::string plain(const Fm101::Bytes& a)
{
    std::string s;
    for (uint8_t c : a) s += c >= 32 ? (char)c : ' ';
    return s;
}
std::string Fm101::words() { return plain(ask(9)); }
std::string Fm101::says() { return plain(ask(10)); }
std::vector<Fm101::Bytes> Fm101::store()
{
    return TRY(std::vector<Bytes>{},
        std::vector<Bytes> out;
        for (uint32_t i = 0; i < w2c_fm101_web_nobj(&m->fw); i++) {
            const int n = (int)w2c_fm101_web_store_len(&m->fw, i);
            const uint8_t* p = n > 0 ? m->at(w2c_fm101_web_store(&m->fw, i), (size_t)n) : nullptr;
            out.emplace_back(p ? Bytes(p, p + n) : Bytes{});
        }
        return out;);
}
