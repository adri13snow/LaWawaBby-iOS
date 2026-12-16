// Pruebas del DSP sin Qt:  g++ -std=c++17 -O2 -I../src/audio dsp_test.cpp -o dsp_test && ./dsp_test
#include <cstdio>
#include <cstdlib>
#include <random>
#include "Dsp.h"
#include "Spectrum.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); ++fails; } else std::printf("ok:   %s\n", msg); } while (0)

static float rms(const std::vector<float>& v, size_t a, size_t b) {
    double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return float(std::sqrt(s / (b - a)));
}

// Genera seno estéreo, procesa por bloques de 256 y devuelve el canal L
static std::vector<float> run(nd::FxChain& fx, float freq, float amp, int frames) {
    std::vector<float> out(frames);
    std::vector<float> L(256), R(256);
    int t = 0;
    for (int off = 0; off < frames; off += 256) {
        int n = std::min(256, frames - off);
        for (int i = 0; i < n; ++i, ++t) L[i] = R[i] = amp * std::sin(2 * nd::kPi * freq * t / 44100.f);
        fx.process(L.data(), R.data(), n);
        for (int i = 0; i < n; ++i) { out[off + i] = L[i]; if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { std::printf("NaN!\n"); std::exit(2);} }
    }
    return out;
}

int main() {
    const int N = 44100 * 2;
    { // bypass transparente
        nd::FxChain fx; fx.prepare(44100);
        auto o = run(fx, 440, 0.5f, N);
        CHECK(std::fabs(rms(o, N / 2, N) - 0.5f / std::sqrt(2.f)) < 0.01f, "bypass: nivel intacto");
    }
    { // paso-bajo: 8 kHz casi eliminado a filter=-0.9 ; 200 Hz intacto
        nd::FxChain fx; fx.prepare(44100); fx.p.filter = -0.9f;
        auto hi = run(fx, 8000, 0.5f, N);
        nd::FxChain fx2; fx2.prepare(44100); fx2.p.filter = -0.9f;
        auto lo = run(fx2, 200, 0.5f, N);
        CHECK(rms(hi, N / 2, N) < 0.02f, "LP: 8 kHz atenuado");
        CHECK(rms(lo, N / 2, N) > 0.25f, "LP: 200 Hz se conserva");
    }
    { // paso-alto: 100 Hz eliminado a filter=+0.9
        nd::FxChain fx; fx.prepare(44100); fx.p.filter = 0.9f;
        auto lo = run(fx, 100, 0.5f, N);
        CHECK(rms(lo, N / 2, N) < 0.03f, "HP: 100 Hz atenuado");
    }
    { // bajos +12 dB a 60 Hz
        nd::FxChain fx; fx.prepare(44100); fx.p.bassDb = 12.f;
        auto o = run(fx, 60, 0.1f, N);
        float g = rms(o, N / 2, N) / (0.1f / std::sqrt(2.f));
        CHECK(g > 3.0f && g < 4.6f, "Bass shelf: ~+12 dB (x4) a 60 Hz");
    }
    { // eco: impulso (tras calentar el suavizado) -> repeticiones a t=0.375 s, alternando canal (ping-pong)
        nd::FxChain fx; fx.prepare(44100); fx.p.echo = 1.f;
        const int M = 44100 * 2, imp = 10000;
        std::vector<float> L(M, 0.f), R(M, 0.f); L[imp] = R[imp] = 0.5f;
        for (int off = 0; off < M; off += 256) { int n = std::min(256, M - off); fx.process(&L[off], &R[off], n); }
        const int d = int(0.375f * 44100);
        auto peakNear = [&](std::vector<float>& v, int c) { float m = 0; for (int i = c - 40; i < c + 40; ++i) m = std::max(m, std::fabs(v[i])); return m; };
        float e1 = peakNear(L, imp + d), e2 = peakNear(L, imp + 2 * d), e3 = peakNear(L, imp + 3 * d);
        std::printf("      eco: 1a=%.3f 2a=%.3f 3a=%.3f\n", e1, e2, e3);
        CHECK(e1 > 0.05f, "Eco: primera repeticion a 0.375 s");
        CHECK(e3 < e1 || e3 < 0.02f, "Eco: las repeticiones decaen");
    }
    { // reverb: cola tras silencio, y estable
        nd::FxChain fx; fx.prepare(44100); fx.p.reverb = 1.f;
        std::vector<float> L(44100 * 4, 0.f), R(44100 * 4, 0.f);
        for (int i = 0; i < 2000; ++i) L[i] = R[i] = 0.5f * std::sin(i * 0.1f);
        for (size_t off = 0; off < L.size(); off += 256) { int n = int(std::min<size_t>(256, L.size() - off)); fx.process(&L[off], &R[off], n); }
        float tail1 = rms(L, 20000, 30000), tail2 = rms(L, 150000, 170000);
        std::printf("      reverb: cola 0.5s=%.4f  3.5s=%.4f\n", tail1, tail2);
        CHECK(tail1 > 0.001f, "Reverb: hay cola");
        CHECK(tail2 < tail1, "Reverb: la cola decae");
    }
    { // todo al máximo: no satura más allá de ±1 y no hay NaN
        nd::FxChain fx; fx.prepare(44100);
        fx.p.echo = 1; fx.p.reverb = 1; fx.p.bassDb = 12; fx.p.width = 2; fx.p.filter = 0.3f;
        auto o = run(fx, 110, 0.9f, N);
        float mx = 0; for (float v : o) mx = std::max(mx, std::fabs(v));
        std::printf("      todo-al-max: pico %.3f\n", mx);
        CHECK(mx <= 1.0001f, "Limitador: |x| <= 1");
    }
    { // espectro: seno de 1 kHz -> la banda más alta debe contener 1 kHz
        nd::SpectrumAnalyzer sa; sa.setSampleRate(44100);
        for (int i = 0; i < 4096; ++i) sa.push(0.8f * std::sin(2 * nd::kPi * 1000.f * i / 44100.f));
        float b[nd::SpectrumAnalyzer::kBands];
        for (int k = 0; k < 10; ++k) sa.analyze(b);
        int arg = 0; for (int i = 1; i < nd::SpectrumAnalyzer::kBands; ++i) if (b[i] > b[arg]) arg = i;
        // banda esperada: log(1000/40)/log(16000/40)*32
        int expect = int(std::log(1000.f / 40.f) / std::log(16000.f / 40.f) * 32);
        std::printf("      espectro: pico en banda %d (esperada ~%d), valor %.2f\n", arg, expect, b[arg]);
        CHECK(std::abs(arg - expect) <= 1, "Espectro: 1 kHz en la banda correcta");
    }
    std::printf(fails ? "\n%d FALLOS\n" : "\nTODO OK\n", fails);
    return fails ? 1 : 0;
}
