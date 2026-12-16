// LaWawaBby - NIGHT DRIVE
// Cadena de efectos DSP. C++ puro (sin Qt) para poder probarla en cualquier PC
// y ejecutarla en el hilo de audio sin asignar memoria ni usar locks.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace nd {

constexpr float kPi = 3.14159265358979323846f;

// ---------------------------------------------------------------- Biquad ----
// Filtro bicuadrático (cookbook de Robert Bristow-Johnson), forma TDF-II, estéreo.
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] = {0, 0}, z2[2] = {0, 0};

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0.f; }

    void setLowpass(float fs, float f, float q) {
        const float w = 2.f * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.f * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHighpass(float fs, float f, float q) {
        const float w = 2.f * kPi * f / fs, c = std::cos(w), al = std::sin(w) / (2.f * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setLowShelf(float fs, float f, float gainDb) {
        const float A = std::pow(10.f, gainDb / 40.f);
        const float w = 2.f * kPi * f / fs, c = std::cos(w), s = std::sin(w);
        const float beta = 2.f * std::sqrt(A) * (s / std::sqrt(2.f)); // pendiente S = 1
        set(A * ((A + 1) - (A - 1) * c + beta),
            2 * A * ((A - 1) - (A + 1) * c),
            A * ((A + 1) - (A - 1) * c - beta),
            (A + 1) + (A - 1) * c + beta,
            -2 * ((A - 1) + (A + 1) * c),
            (A + 1) + (A - 1) * c - beta);
    }

    inline float process(int ch, float x) {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

private:
    void set(float B0, float B1, float B2, float A0, float A1, float A2) {
        const float inv = 1.f / A0;
        b0 = B0 * inv; b1 = B1 * inv; b2 = B2 * inv; a1 = A1 * inv; a2 = A2 * inv;
    }
};

// --------------------------------------------------------------- Reverb -----
// Freeverb (Jezar): 8 combs en paralelo + 4 allpass en serie por canal.
class Reverb {
public:
    void prepare(float sr) {
        static const int combT[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
        static const int apT[4] = {556, 441, 341, 225};
        const float k = sr / 44100.f;
        for (int c = 0; c < 2; ++c) {
            const int spread = c * 23;
            for (int i = 0; i < 8; ++i) comb_[c][i].init(int((combT[i] + spread) * k));
            for (int i = 0; i < 4; ++i) ap_[c][i].init(int((apT[i] + spread) * k));
        }
        setSize(0.8f);
    }
    void reset() {
        for (auto& ch : comb_) for (auto& c : ch) c.clear();
        for (auto& ch : ap_) for (auto& a : ch) a.clear();
    }
    void setSize(float s) { // 0..1
        feedback_ = 0.70f + 0.28f * std::clamp(s, 0.f, 1.f);
        damp_ = 0.35f;
    }
    // Entrada mono, salida estéreo "húmeda" (sin mezclar).
    inline void process(float in, float& outL, float& outR) {
        const float x = in * 0.015f;
        float l = 0, r = 0;
        for (int i = 0; i < 8; ++i) {
            l += comb_[0][i].process(x, feedback_, damp_);
            r += comb_[1][i].process(x, feedback_, damp_);
        }
        for (int i = 0; i < 4; ++i) {
            l = ap_[0][i].process(l);
            r = ap_[1][i].process(r);
        }
        outL = l * 3.f;
        outR = r * 3.f;
    }

private:
    struct Comb {
        std::vector<float> buf; int idx = 0; float store = 0;
        void init(int n) { buf.assign(std::max(n, 1), 0.f); idx = 0; store = 0; }
        void clear() { std::fill(buf.begin(), buf.end(), 0.f); store = 0; }
        inline float process(float x, float fb, float damp) {
            const float o = buf[idx];
            store = o * (1.f - damp) + store * damp;
            buf[idx] = x + store * fb;
            if (++idx >= int(buf.size())) idx = 0;
            return o;
        }
    };
    struct Allpass {
        std::vector<float> buf; int idx = 0;
        void init(int n) { buf.assign(std::max(n, 1), 0.f); idx = 0; }
        void clear() { std::fill(buf.begin(), buf.end(), 0.f); }
        inline float process(float x) {
            const float b = buf[idx];
            const float o = -x + b;
            buf[idx] = x + b * 0.5f;
            if (++idx >= int(buf.size())) idx = 0;
            return o;
        }
    };
    Comb comb_[2][8];
    Allpass ap_[2][4];
    float feedback_ = 0.9f, damp_ = 0.35f;
};

// ------------------------------------------------------------- FxChain ------
// Parámetros compartidos entre hilo de UI (escribe) e hilo de audio (lee).
struct FxParams {
    std::atomic<float> filter{0.f};      // -1 (paso-bajo) .. 0 (bypass) .. +1 (paso-alto)
    std::atomic<float> echo{0.f};        // 0..1  envío al delay
    std::atomic<float> echoTime{0.375f}; // segundos (0.05 .. 1.0)
    std::atomic<float> reverb{0.f};      // 0..1  mezcla
    std::atomic<float> reverbSize{0.8f}; // 0..1
    std::atomic<float> bassDb{0.f};      // -6 .. +12 dB
    std::atomic<float> width{1.f};       // 0 (mono) .. 2 (ultra ancho)
};

class FxChain {
public:
    FxParams p;

    void prepare(float sampleRate) {
        sr_ = sampleRate;
        delayLen_ = int(sr_ * 1.1f);
        dl_.assign(delayLen_, 0.f);
        dr_.assign(delayLen_, 0.f);
        reverb_.prepare(sr_);
        lpFb_ = 1.f - std::exp(-2.f * kPi * 3500.f / sr_); // eco oscuro: LP 3.5 kHz en realimentación
        delayS_ = p.echoTime.load() * sr_;
        reset();
    }

    void requestReset() { resetRequested_.store(true, std::memory_order_relaxed); }

    // Procesa `n` frames in-place. Llamar solo desde el hilo de audio.
    void process(float* L, float* R, int n) {
        if (resetRequested_.exchange(false, std::memory_order_relaxed)) reset();

        // --- parámetros suavizados (una vez por bloque)
        const float fT = p.filter.load(std::memory_order_relaxed);
        const float bT = p.bassDb.load(std::memory_order_relaxed);
        const float eT = p.echo.load(std::memory_order_relaxed);
        const float rT = p.reverb.load(std::memory_order_relaxed);
        const float wT = p.width.load(std::memory_order_relaxed);
        const float tT = p.echoTime.load(std::memory_order_relaxed);
        reverb_.setSize(p.reverbSize.load(std::memory_order_relaxed));

        filterS_ += (fT - filterS_) * 0.3f;
        bassS_ += (bT - bassS_) * 0.3f;
        delayS_ += (tT * sr_ - delayS_) * 0.05f;
        const float echo0 = echoS_, reverb0 = reverbS_, width0 = widthS_;
        echoS_ += (eT - echoS_) * 0.4f;
        reverbS_ += (rT - reverbS_) * 0.4f;
        widthS_ += (wT - widthS_) * 0.3f;

        // --- 1) graves (low shelf @110 Hz)
        if (std::fabs(bassS_) > 0.05f) {
            bass_.setLowShelf(sr_, 110.f, bassS_);
            for (int i = 0; i < n; ++i) { L[i] = bass_.process(0, L[i]); R[i] = bass_.process(1, R[i]); }
            bassActive_ = true;
        } else if (bassActive_) { bass_.reset(); bassActive_ = false; }

        // --- 2) filtro DJ (barrido): LP a la izquierda, HP a la derecha
        if (filterS_ < -0.01f) {
            const float a = -filterS_;
            lp_.setLowpass(sr_, 20000.f * std::pow(0.01f, a), 0.7f + 1.6f * a * a);
            for (int i = 0; i < n; ++i) { L[i] = lp_.process(0, L[i]); R[i] = lp_.process(1, R[i]); }
            hp_.reset();
        } else if (filterS_ > 0.01f) {
            const float a = filterS_;
            hp_.setHighpass(sr_, 20.f * std::pow(400.f, a), 0.7f + 1.6f * a * a);
            for (int i = 0; i < n; ++i) { L[i] = hp_.process(0, L[i]); R[i] = hp_.process(1, R[i]); }
            lp_.reset();
        } else { lp_.reset(); hp_.reset(); }

        // --- 3) eco ping-pong oscuro  4) reverb  5) ancho estéreo  6) limitador suave
        const float invN = 1.f / float(std::max(n, 1));
        const float fb = 0.48f, ret = 0.75f;
        const int d = std::clamp(int(delayS_), 64, delayLen_ - 1);
        for (int i = 0; i < n; ++i) {
            const float t = float(i) * invN;
            const float send = echo0 + (echoS_ - echo0) * t;
            const float rv = reverb0 + (reverbS_ - reverb0) * t;
            const float w = width0 + (widthS_ - width0) * t;

            float l = L[i], r = R[i];

            int rp = wp_ - d; if (rp < 0) rp += delayLen_;
            const float el = dl_[rp], er = dr_[rp];
            fbL_ += lpFb_ * (el - fbL_);
            fbR_ += lpFb_ * (er - fbR_);
            dl_[wp_] = l * send + fbR_ * fb;   // cruzado = ping-pong
            dr_[wp_] = r * send + fbL_ * fb;
            if (++wp_ >= delayLen_) wp_ = 0;
            l += el * ret;
            r += er * ret;

            float rl, rr;
            reverb_.process((l + r) * 0.5f, rl, rr);
            l += rl * rv;
            r += rr * rv;

            const float m = (l + r) * 0.5f, s = (l - r) * 0.5f * w;
            l = m + s; r = m - s;

            L[i] = softClip(l);
            R[i] = softClip(r);
        }
    }

private:
    static inline float softClip(float x) {
        // lineal hasta 0.8, curva suave hasta ±1 (evita distorsión dura al sumar efectos)
        const float ax = std::fabs(x);
        if (ax <= 0.8f) return x;
        const float o = 0.8f + 0.2f * std::tanh((ax - 0.8f) / 0.2f);
        return x < 0 ? -o : o;
    }

    void reset() {
        std::fill(dl_.begin(), dl_.end(), 0.f);
        std::fill(dr_.begin(), dr_.end(), 0.f);
        reverb_.reset();
        bass_.reset(); lp_.reset(); hp_.reset();
        fbL_ = fbR_ = 0.f;
    }

    float sr_ = 44100.f;
    Biquad bass_, lp_, hp_;
    Reverb reverb_;
    std::vector<float> dl_, dr_;
    int delayLen_ = 1, wp_ = 0;
    float fbL_ = 0, fbR_ = 0, lpFb_ = 0.3f;
    float filterS_ = 0, bassS_ = 0, echoS_ = 0, reverbS_ = 0, widthS_ = 1, delayS_ = 16537.f;
    bool bassActive_ = false;
    std::atomic<bool> resetRequested_{false};
};

} // namespace nd
