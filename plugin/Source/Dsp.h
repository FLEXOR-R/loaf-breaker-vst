// LOAF BREAKER VST: what stays outside the engine's sound (3 Dec 2026, FLEXOR: "met tout", within his rule: the VST
// sounds as the FM-1 does). SincResampler: the core's 44.1 kHz output to the host's rate (the JUCE Lagrange
// interpolator's four points dulled the highs and let images through); Loudness: the master's loudness (ITU-R BS.1770:
// K-weighted, momentary 400 ms, short-term 3 s, integrated gated) and its true peak (4x oversampled), shown only.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>

// a windowed-sinc (Kaiser) interpolator: 2H taps, PH phases linearly interpolated; cutoff below the lower Nyquist
struct SincResampler
{
    static constexpr int H = 24, PH = 512, T = 2 * H;
    std::vector<float> table;            // (PH + 1) phases of T taps
    std::vector<float> x[2];             // the input not consumed yet, H - 1 samples of history before pos
    double pos = 0.0;

    static double bessel0(double v)
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 30; ++k) {
            t *= (v / (2.0 * k)) * (v / (2.0 * k));
            s += t;
        }
        return s;
    }
    // ratio: input samples per output sample; maxIn: the most input a block may hold (no allocation in the audio thread)
    void prepare(double ratio, int maxIn)
    {
        const double fc = std::min(1.0, 1.0 / ratio) * 0.95, beta = 8.6, pi = 3.14159265358979323846;
        table.assign((size_t) (PH + 1) * T, 0.0f);
        for (int p = 0; p <= PH; ++p) {
            const double frac = (double) p / PH;
            double sum = 0.0;
            std::vector<double> h(T);
            for (int k = 0; k < T; ++k) {
                const double t = (double) (k - (H - 1)) - frac, u = t / H;
                const double w = std::abs(u) >= 1.0 ? 0.0 : bessel0(beta * std::sqrt(1.0 - u * u)) / bessel0(beta);
                const double s = std::abs(t) < 1e-9 ? fc : std::sin(pi * fc * t) / (pi * t);
                h[(size_t) k] = s * w;
                sum += h[(size_t) k];
            }
            for (int k = 0; k < T; ++k)
                table[(size_t) p * T + k] = (float) (h[(size_t) k] / sum);   // (each phase unity at DC)
        }
        for (auto& c : x) {
            c.clear();
            c.reserve((size_t) maxIn + 4 * T);
            c.assign((size_t) H - 1, 0.0f);
        }
        pos = H - 1;
    }
    // the input wanted before n outputs can be made
    int needed(double ratio, int n) const
    {
        const int last = (int) std::floor(pos + (n - 1) * ratio) + H + 1;
        return std::max(0, last - (int) x[0].size());
    }
    void push(const float* lr, int n)    // interleaved stereo
    {
        for (int i = 0; i < n; ++i) {
            x[0].push_back(lr[2 * i]);
            x[1].push_back(lr[2 * i + 1]);
        }
    }
    void pushPair(const float* src, int n, int stride, int a, int b)   // two channels of a wider interleaved input
    {
        for (int i = 0; i < n; ++i) {
            x[0].push_back(src[stride * i + a]);
            x[1].push_back(src[stride * i + b]);
        }
    }
    void process(double ratio, float* outL, float* outR, int n)
    {
        for (int i = 0; i < n; ++i) {
            const int i0 = (int) pos;
            const double fp = (pos - i0) * PH;
            const int p = (int) fp;
            const float a = (float) (fp - p);
            const float* t0 = table.data() + (size_t) p * T;
            const float* t1 = t0 + T;
            const float* xl = x[0].data() + i0 - (H - 1);
            const float* xr = x[1].data() + i0 - (H - 1);
            float l = 0.0f, r = 0.0f;
            for (int k = 0; k < T; ++k) {
                const float c = t0[k] + a * (t1[k] - t0[k]);
                l += xl[k] * c;
                r += xr[k] * c;
            }
            outL[i] = l;
            if (outR) outR[i] = r;
            pos += ratio;
        }
        const int drop = (int) pos - (H - 1);   // (what no output needs any more)
        if (drop > 0) {
            for (auto& c : x)
                c.erase(c.begin(), c.begin() + drop);
            pos -= drop;
        }
    }
    static int latency() { return H; }   // in input samples
};

// the master's loudness and true peak, as a mastering meter reads them (shown only, the sound untouched)
struct Loudness
{
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
        float run(int c, double v)
        {
            const double y = b0 * v + z1[c];
            z1[c] = b1 * v - a1 * y + z2[c];
            z2[c] = b2 * v - a2 * y;
            return (float) y;
        }
    } shelf, hp;
    double rate = 48000.0;
    int blockLen = 4800, blockAt = 0;     // 100 ms blocks (the 400 ms window is four of them, 75 % overlap)
    double blockSum = 0.0;
    std::vector<double> blocks;           // each 100 ms block's mean square, the last 30 (3 s)
    std::vector<double> gated;            // the 400 ms windows' mean squares, for the integrated
    double gsum = 0.0;
    double momentary = -1e9, shortTerm = -1e9, integrated = -1e9, truePeak = 0.0, tpHold = 0.0;
    float tp[2][12] {};                   // the true peak's polyphase history (12 taps a phase)
    std::vector<float> tpTab;             // 4 phases x 12 taps

    void prepare(double sr)
    {
        rate = sr;
        const double pi = 3.14159265358979323846;
        {   // BS.1770's pre-filter (a high shelf, +4 dB) and its RLB high-pass, for any rate (as libebur128 derives them)
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan(pi * f0 / sr), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
            shelf.b1 = 2.0 * (K * K - Vh) / a0;
            shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0;
            shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan(pi * f0 / sr);
            const double a0 = 1.0 + K / Q + K * K;
            hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
            hp.a1 = 2.0 * (K * K - 1.0) / a0;
            hp.a2 = (1.0 - K / Q + K * K) / a0;
        }
        blockLen = std::max(1, (int) std::lround(sr * 0.1));
        reset();
        tpTab.assign(48, 0.0f);           // a 48-tap low-pass at a quarter of the 4x rate, in four phases
        for (int i = 0; i < 48; ++i) {
            const double t = (i - 23.5) / 4.0, w = 0.5 - 0.5 * std::cos(2.0 * pi * (i + 0.5) / 48.0);
            tpTab[(size_t) i] = (float) ((std::abs(t) < 1e-9 ? 1.0 : std::sin(pi * t) / (pi * t)) * w);
        }
    }
    void reset()
    {
        blocks.clear();
        gated.clear();
        gated.reserve(72000);
        blocks.reserve(32);
        gsum = 0.0;
        truePeak = 0.0;
        blockAt = 0;
        blockSum = 0.0;
        momentary = shortTerm = integrated = -1e9;
        tpHold = 0.0;
    }
    static double lufs(double ms) { return ms > 1e-12 ? -0.691 + 10.0 * std::log10(ms) : -1e9; }
    void add(float l, float r)
    {
        const double kl = hp.run(0, shelf.run(0, l)), kr = hp.run(1, shelf.run(1, r));
        blockSum += kl * kl + kr * kr;
        for (int c = 0; c < 2; ++c) {     // the true peak: four points between each two samples (BS.1770 annex 2)
            float* h = tp[c];
            for (int k = 11; k > 0; --k) h[k] = h[k - 1];
            h[0] = c ? r : l;
            for (int ph = 0; ph < 4; ++ph) {
                float v = 0.0f;
                for (int k = 0; k < 12; ++k)
                    v += h[k] * tpTab[(size_t) (k * 4 + ph)];
                truePeak = std::max(truePeak, (double) std::abs(v));
            }
        }
        if (++blockAt >= blockLen) {
            blocks.push_back(blockSum / blockLen);
            if (blocks.size() > 30) blocks.erase(blocks.begin());
            blockAt = 0;
            blockSum = 0.0;
            const size_t n = blocks.size();
            double m = 0.0;
            for (size_t i = n >= 4 ? n - 4 : 0; i < n; ++i) m += blocks[i];
            m /= (double) std::min<size_t>(4, n);
            momentary = lufs(m);
            double s = 0.0;
            for (double b : blocks) s += b;
            shortTerm = lufs(s / (double) n);
            if (n >= 4 && momentary > -70.0) {
                if (gated.size() < gated.capacity()) {   // (two hours of it; no allocation in the audio thread)
                    gated.push_back(m);
                    gsum += m;
                }
                const double rel = gsum / (double) gated.size() * 0.1;   // the relative gate: 10 LU under the mean
                double kept = 0.0;
                size_t kn = 0;
                for (double g : gated)
                    if (g > rel) { kept += g; ++kn; }
                integrated = kn ? lufs(kept / (double) kn) : -1e9;
            }
        }
    }
};
