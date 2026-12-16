// LaWawaBby - NIGHT DRIVE
// Analizador de espectro (FFT radix-2 propia, sin dependencias).
// El hilo de audio escribe muestras mono con push(); el hilo de UI llama a analyze().
#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <vector>

#include "Dsp.h"

namespace nd {

class SpectrumAnalyzer {
public:
    static constexpr int kFft = 1024;
    static constexpr int kBands = 32;

    SpectrumAnalyzer() { buildTables(44100.f); }

    void setSampleRate(float sr) { buildTables(sr); }

    // Hilo de audio. Lock-free, un solo productor.
    inline void push(float mono) {
        const int w = wr_.load(std::memory_order_relaxed);
        ring_[w & (kFft - 1)].store(mono, std::memory_order_relaxed);
        wr_.store(w + 1, std::memory_order_release);
    }

    // Hilo de UI (~30 Hz). Rellena bands[0..kBands) con valores 0..1 suavizados
    // y devuelve la energía de graves (0..1) para pulsos visuales.
    float analyze(float* bands) {
        const int end = wr_.load(std::memory_order_acquire);
        for (int i = 0; i < kFft; ++i)
            re_[i] = ring_[(end - kFft + i) & (kFft - 1)].load(std::memory_order_relaxed) * win_[i];
        std::fill(im_.begin(), im_.end(), 0.f);
        fft();

        for (int b = 0; b < kBands; ++b) {
            float e = 0.f; int cnt = 0;
            for (int k = lo_[b]; k < hi_[b]; ++k, ++cnt) e = std::max(e, std::hypot(re_[k], im_[k]));
            (void)cnt;
            // magnitud -> dB -> 0..1 (rango -70..-10 dB, compensando +3 dB/octava)
            const float mag = e / (kFft * 0.25f);
            const float tilt = 1.f + 0.08f * float(b);
            float db = 20.f * std::log10(mag * tilt + 1e-7f);
            float v = std::clamp((db + 70.f) / 60.f, 0.f, 1.f);
            // ataque rápido, caída lenta
            smooth_[b] += (v > smooth_[b] ? 0.7f : 0.22f) * (v - smooth_[b]);
            bands[b] = smooth_[b];
        }
        float bass = (smooth_[0] + smooth_[1] + smooth_[2] + smooth_[3]) * 0.25f;
        bassS_ += (bass > bassS_ ? 0.7f : 0.15f) * (bass - bassS_);
        return bassS_;
    }

    // Hilo de UI. Osciloscopio: copia n puntos (-1..1) de la señal reciente, cada uno
    // promedio de 2 muestras, arrancando en un cruce por cero ascendente (trigger)
    // para que la onda quede estable en pantalla.
    void scope(float* out, int n) const {
        const int span = n * 2;
        const int end = wr_.load(std::memory_order_acquire);
        auto at = [&](int i) { return ring_[(end - kFft + i) & (kFft - 1)].load(std::memory_order_relaxed); };
        int t = kFft - span;                       // sin trigger: la ventana más reciente
        for (int i = kFft - span - 1; i >= 1; --i) {
            if (at(i - 1) <= 0.f && at(i) > 0.f) { t = i; break; }
        }
        t = std::max(0, t);
        for (int k = 0; k < n; ++k)
            out[k] = std::clamp((at(t + 2 * k) + at(t + 2 * k + 1)) * 0.5f, -1.f, 1.f);
    }

    void clear() { std::fill(smooth_.begin(), smooth_.end(), 0.f); bassS_ = 0.f; }

private:
    void buildTables(float sr) {
        for (int i = 0; i < kFft; ++i) win_[i] = 0.5f - 0.5f * std::cos(2.f * kPi * i / (kFft - 1));
        // bandas log entre 40 Hz y 16 kHz
        const float fmin = 40.f, fmax = std::min(16000.f, sr * 0.45f);
        const float binHz = sr / kFft;
        for (int b = 0; b < kBands; ++b) {
            const float f0 = fmin * std::pow(fmax / fmin, float(b) / kBands);
            const float f1 = fmin * std::pow(fmax / fmin, float(b + 1) / kBands);
            lo_[b] = std::max(1, int(f0 / binHz));
            hi_[b] = std::max(lo_[b] + 1, std::min(kFft / 2, int(f1 / binHz)));
        }
    }

    void fft() {
        // bit-reversal
        for (int i = 1, j = 0; i < kFft; ++i) {
            int bit = kFft >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) { std::swap(re_[i], re_[j]); std::swap(im_[i], im_[j]); }
        }
        for (int len = 2; len <= kFft; len <<= 1) {
            const float ang = -2.f * kPi / len;
            const float wr = std::cos(ang), wi = std::sin(ang);
            for (int i = 0; i < kFft; i += len) {
                float cr = 1.f, ci = 0.f;
                for (int k = 0; k < len / 2; ++k) {
                    const int a = i + k, b = i + k + len / 2;
                    const float tr = re_[b] * cr - im_[b] * ci;
                    const float ti = re_[b] * ci + im_[b] * cr;
                    re_[b] = re_[a] - tr; im_[b] = im_[a] - ti;
                    re_[a] += tr;         im_[a] += ti;
                    const float ncr = cr * wr - ci * wi;
                    ci = cr * wi + ci * wr; cr = ncr;
                }
            }
        }
    }

    std::array<std::atomic<float>, kFft> ring_{};
    std::atomic<int> wr_{0};
    std::array<float, kFft> win_{}, re_{}, im_{};
    std::array<int, kBands> lo_{}, hi_{};
    std::array<float, kBands> smooth_{};
    float bassS_ = 0.f;
};

} // namespace nd
