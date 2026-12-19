#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace ks
{
inline const int* scaleSteps (bool minor)
{
    static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int min[7] = { 0, 2, 3, 5, 7, 8, 10 };
    return minor ? min : maj;
}

// Real-time key detector. push() is called from the audio thread; every published value is atomic
// so the editor can read it safely from the message thread.
class KeyDetector
{
public:
    static constexpr int order = 14, N = 1 << order, hop = 4096;

    KeyDetector()
        : fft (order), window ((size_t) N, juce::dsp::WindowingFunction<float>::hann, false)
    {
        ring.assign ((size_t) N, 0.f);
        fd.assign ((size_t) N * 2, 0.f);
        reset();
    }

    void prepare (double sr) { sampleRate = sr; reset(); }

    void reset()
    {
        acc.fill (0.0);
        sig = 0; shown = -1; streak = 0; sinceHop = 0; writePos = 0;
        std::fill (ring.begin(), ring.end(), 0.f);
        for (auto& c : chroma) c.store (0.f);
        for (int i = 0; i < 4; ++i) { candI[(size_t) i].store (-1); candP[(size_t) i].store (0.f); }
        keyOut.store (-1); conf.store (0.f); level.store (0.f); learn.store (0.f);
    }

    void setParams (float tauSeconds, float a4Hz) { tau = juce::jmax (1.0f, tauSeconds); a4 = a4Hz; }
    void setHold (bool h) { hold = h; }

    void push (const float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            ring[(size_t) writePos] = x[i];
            writePos = (writePos + 1) & (N - 1);
            if (++sinceHop >= hop) { sinceHop = 0; frame(); }
        }
    }

    int shownKey() const { return keyOut.load(); }

    // Published results. Key index = root * 2 + (minor ? 1 : 0).
    std::array<std::atomic<float>, 12> chroma {};
    std::array<std::atomic<int>, 4> candI {};
    std::array<std::atomic<float>, 4> candP {};
    std::atomic<int> keyOut { -1 };
    std::atomic<float> conf { 0.f }, level { 0.f }, learn { 0.f };

private:
    static double pearson (const double* x, const double* y)
    {
        double mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += x[i]; my += y[i]; }
        mx /= 12; my /= 12;
        double n = 0, a = 0, b = 0;
        for (int i = 0; i < 12; ++i) { const double u = x[i] - mx, v = y[i] - my; n += u * v; a += u * u; b += v * v; }
        const double d = std::sqrt (a * b);
        return d > 1e-12 ? n / d : 0.0;
    }

    void frame()
    {
        for (int i = 0; i < N; ++i) fd[(size_t) i] = ring[(size_t) ((writePos + i) & (N - 1))];
        std::fill (fd.begin() + N, fd.end(), 0.f);
        window.multiplyWithWindowingTable (fd.data(), (size_t) N);
        fft.performFrequencyOnlyForwardTransform (fd.data(), true);

        const double hz = sampleRate / N;
        const int lo = juce::jmax (2, (int) (60.0 / hz));
        const int hi = juce::jmin (N / 2 - 2, (int) std::ceil (2400.0 / hz));

        float mx = 0.f;
        for (int i = lo; i <= hi; ++i) mx = juce::jmax (mx, fd[(size_t) i]);

        const float ampDb = 20.f * std::log10 (mx / (N * 0.25f) + 1e-9f);
        level.store (juce::jlimit (0.f, 1.f, (ampDb + 80.f) / 70.f));
        if (ampDb < -66.f) return; // silence: keep what was learned

        double fr[12] = {}; double tot = 0;
        const float thr = mx * 0.0079f; // 42 dB below the loudest peak
        for (int i = lo + 1; i <= hi; ++i)
        {
            const float b = fd[(size_t) i];
            if (b < thr || b < fd[(size_t) i - 1] || b < fd[(size_t) i + 1]) continue;
            const float la = std::log (fd[(size_t) i - 1] + 1e-12f), lb = std::log (b + 1e-12f), lc = std::log (fd[(size_t) i + 1] + 1e-12f);
            const float den = la - 2.f * lb + lc;
            const float p = juce::jlimit (-0.5f, 0.5f, std::abs (den) > 1e-9f ? 0.5f * (la - lc) / den : 0.f);
            const double m = 69.0 + 12.0 * std::log2 ((i + p) * hz / a4);
            const double r = std::round (m);
            if (std::abs (m - r) > 0.4) continue; // not close to a note: skip
            const int pc = (((int) r) % 12 + 12) % 12;
            const double w = std::sqrt ((double) b / mx);
            fr[pc] += w; tot += w;
        }
        if (tot <= 0) return;

        const double dt = (double) hop / sampleRate, d = std::exp (-dt / tau);
        for (int k = 0; k < 12; ++k) acc[(size_t) k] = acc[(size_t) k] * d + (fr[k] / tot) * (1.0 - d);
        sig += dt;
        learn.store (juce::jmin (1.f, (float) (sig / 3.0)));
        analyse();
    }

    void analyse()
    {
        static const double MAJ[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double MIN[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

        double mxv = 1e-9;
        for (int k = 0; k < 12; ++k) mxv = std::max (mxv, acc[(size_t) k]);
        for (int k = 0; k < 12; ++k) chroma[(size_t) k].store ((float) (acc[(size_t) k] / mxv));
        if (hold) return;

        double r[24], x[12]; int best = 0;
        for (int root = 0; root < 12; ++root)
        {
            for (int k = 0; k < 12; ++k) x[k] = acc[(size_t) ((root + k) % 12)];
            r[root * 2] = pearson (x, MAJ);
            r[root * 2 + 1] = pearson (x, MIN);
        }
        for (int i = 1; i < 24; ++i) if (r[i] > r[best]) best = i;

        double p[24], sum = 0;
        for (int i = 0; i < 24; ++i) { p[i] = std::exp (12.0 * (r[i] - r[best])); sum += p[i]; }
        for (int i = 0; i < 24; ++i) p[i] /= sum;

        if (sig >= 3.0)
        {
            if (shown < 0) shown = best;
            else if (best == shown) streak = 0;
            else if (++streak >= 10) { shown = best; streak = 0; }
        }

        int idx[24]; for (int i = 0; i < 24; ++i) idx[i] = i;
        std::partial_sort (idx, idx + 4, idx + 24, [&] (int a, int b) { return p[a] > p[b]; });
        for (int i = 0; i < 4; ++i) { candI[(size_t) i].store (idx[i]); candP[(size_t) i].store ((float) p[idx[i]]); }
        keyOut.store (shown);
        conf.store (shown >= 0 ? (float) p[shown] : 0.f);
    }

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::vector<float> ring, fd;
    std::array<double, 12> acc {};
    double sampleRate = 44100.0, sig = 0.0;
    float tau = 12.f, a4 = 440.f;
    int writePos = 0, sinceHop = 0, shown = -1, streak = 0;
    bool hold = false;
};
} // namespace ks
