#include "Wave.h"

namespace win::wave
{
// ---- the look ----
static const char* const KEY[3] = { "oneWaveSounds", "oneWaveBreaks", "oneWaveOut" };
static int kept[3] = { -1, -1, -1 };
static uint32_t moves = 1;
int picked(Of o)
{
    if (kept[o] < 0) kept[o] = juce::jlimit(0, (int) ui::WAVE_N - 1, ui::settings().getUserSettings()->getIntValue(KEY[o], ui::WAVE_RGB));
    return kept[o];
}
int style(Of o, int fm1) { const int s = picked(o); return s == ui::WAVE_FM1 ? 1 + juce::jlimit(0, 3, fm1) : s; }
void pick(Of o, int s)
{
    s = juce::jlimit(0, (int) ui::WAVE_N - 1, s);
    if (picked(o) == s) return;
    kept[o] = s, ++moves;
    ui::settings().getUserSettings()->setValue(KEY[o], s);
}
juce::StringArray names() { return { "VST", "RGB", "SERATO", "3 BAND", "BLUE", "AS THE FM-1" }; }
uint32_t stamp() { return moves; }

// ---- columns ----
float Cols::peak() const { float p = 0.0f; for (size_t i = 0; i + 4 < c.size(); i += 5) p = juce::jmax(p, -c[i], c[i + 1]); return p; }
double onset(const LoafBreakerProcessor::Pic& p)
{
    int i = 0;
    while (i < p.n && p.c[(size_t) i * 5 + 1] - p.c[(size_t) i * 5] < juce::jmax(0.00005f, p.peak * 0.001f)) ++i;
    const double t = (double) i * p.ms / juce::jmax(1, p.n);
    return t < 9.0 ? t : 0.0;
}
Cols of(const LoafBreakerProcessor::WaveView& w)
{
    Cols o;
    const size_t n = w.cols.size() / 4;
    const bool mm = w.mm.size() >= n * 2;
    o.c.resize(n * 5);
    for (size_t i = 0; i < n; ++i) {
        float* q = o.c.data() + i * 5;
        q[0] = mm ? w.mm[i * 2] : -w.cols[i * 4], q[1] = mm ? w.mm[i * 2 + 1] : w.cols[i * 4];
        for (size_t j = 0; j < 3; ++j) q[2 + j] = w.cols[i * 4 + 1 + j];
    }
    return o;
}
Cols ofSamples(const int16_t* s, int frames, int n, float rate)
{
    Cols o;
    if (s == nullptr || frames <= 0 || n <= 0) return o;
    o.c.assign((size_t) n * 5, 0.0f);
    // (the bands as everywhere here: under 200 Hz, over 2.5 kHz, what is between)
    const float a = 1.0f - std::exp(-6.2832f * 200.0f / rate), b = 1.0f - std::exp(-6.2832f * 2500.0f / rate);
    float l0 = 0.0f, l1 = 0.0f, m0 = 0.0f;
    int c = 0, next = (int) ((int64_t) frames / n);
    float* q = o.c.data();
    for (int i = 0; i < frames; ++i) {
        if (i >= next && c < n - 1) { ++c, q += 5; next = (int) ((int64_t) (c + 1) * frames / n); q[0] = q[1] = 0.0f; }
        const float x = (float) s[i] * (1.0f / 32768.0f);
        l0 += a * (x - l0), l1 += a * (l0 - l1), m0 += b * (x - m0);
        q[0] = juce::jmin(q[0], x), q[1] = juce::jmax(q[1], x);
        q[2] = juce::jmax(q[2], std::abs(l1)), q[3] = juce::jmax(q[3], std::abs(m0 - l1)), q[4] = juce::jmax(q[4], std::abs(x - m0));
    }
    return o;
}

// ---- a column's colours: waveColumn's own sums ----
struct Tone { juce::Colour c; float k; };
static int tones1(int st, float lo, float mi, float hi, Tone* o)
{
    lo = juce::jmax(0.0f, lo), mi = juce::jmax(0.0f, mi), hi = juce::jmax(0.0f, hi);
    const float m = juce::jmax(lo, mi, hi);
    if (st == ui::WAVE_ACTUEL || m <= 0.0f) { o[0] = { ui::rgb(lo, mi, hi, 1.0f), 1.0f }; return 1; }
    if (st == ui::WAVE_3BAND) {
        o[0] = { juce::Colour(36, 104, 255), juce::jmin(1.0f, lo * 1.5f / m) };
        o[1] = { juce::Colour(255, 150, 40), juce::jmin(1.0f, mi * 0.95f / m) };
        o[2] = { juce::Colour(245, 245, 245), juce::jmin(1.0f, hi * 0.45f / m) };
        return 3;
    }
    if (st == ui::WAVE_SERATO) {
        const float s = 3.0f * lo + mi + hi, hue = s > 0.0f ? (mi * 120.0f + hi * 240.0f) / s : 0.0f;
        float r = 0.0f, g = 0.0f, b = 0.0f;
        if (hue < 60.0f) r = 1.0f, g = hue / 60.0f;
        else if (hue < 120.0f) r = (120.0f - hue) / 60.0f, g = 1.0f;
        else if (hue < 180.0f) g = 1.0f, b = (hue - 120.0f) / 60.0f;
        else g = (240.0f - hue) / 60.0f, b = 1.0f;
        o[0] = { juce::Colour::fromFloatRGBA(r, g, b, 1.0f), 1.0f };
    } else if (st == ui::WAVE_BLUE) {
        const float s = lo + mi + hi, r = s > 0.0f ? juce::jmin(1.0f, hi * 2.2f / s) : 0.0f;
        o[0] = { juce::Colour((juce::uint8) (20 + 150 * r), (juce::uint8) (70 + 155 * r), (juce::uint8) (210 + 45 * r)), 1.0f };
    } else
        o[0] = { juce::Colour::fromFloatRGBA(lo / m, mi / m, hi / m, 1.0f), 1.0f };
    return 1;
}

static int tones(int st, float lo, float mi, float hi, bool light, Tone* o)
{
    const int n = tones1(st, lo, mi, hi, o);
    if (light) for (int i = 0; i < n; ++i) o[i].c = o[i].c.withMultipliedBrightness(0.72f).withMultipliedSaturation(1.25f);   // (PAPER: a pale wave wouldn't be seen on it)
    return n;
}

// ---- the picture's memory ----
Canvas::Canvas(juce::Graphics& gg, juce::Rectangle<float> w) : g(gg), at(w.getSmallestIntegerContainer()), px(juce::jlimit(0.25f, 8.0f, gg.getInternalContext().getPhysicalPixelScaleFactor()))
{
    if (at.isEmpty()) return;
    img = juce::Image(juce::Image::ARGB, juce::jmax(1, juce::roundToInt(std::ceil((float) at.getWidth() * px - 0.01f))), juce::jmax(1, juce::roundToInt(std::ceil((float) at.getHeight() * px - 0.01f))), true);
    d = std::make_unique<juce::Image::BitmapData>(img, juce::Image::BitmapData::readWrite);
}
Canvas::~Canvas()
{
    if (d == nullptr) return;
    d.reset();
    const juce::Graphics::ScopedSaveState keep(g);
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
    g.setOpacity(1.0f);
    g.drawImageTransformed(img, juce::AffineTransform::scale(1.0f / px).translated((float) at.getX(), (float) at.getY()));
}
void Canvas::line(int x, float y0, float y1, juce::Colour c, float a)
{
    if (x < 0 || x >= d->width || a <= 0.0f) return;
    y0 = juce::jmax(0.0f, y0), y1 = juce::jmin((float) d->height, y1);
    if (y1 <= y0) return;
    const float R = (float) c.getRed() * a, G = (float) c.getGreen() * a, B = (float) c.getBlue() * a, A = 255.0f * a;
    const int i0 = (int) y0, i1 = juce::jmin(d->height, (int) std::ceil(y1));
    auto* p = d->getPixelPointer(x, i0);
    for (int y = i0; y < i1; ++y, p += d->lineStride) {
        const float k = juce::jmin(1.0f, y1 - (float) y) - juce::jmax(0.0f, y0 - (float) y), u = 1.0f - a * k;   // (its share of the pixel at both ends)
        auto* q = reinterpret_cast<juce::PixelARGB*>(p);
        q->setARGB((juce::uint8) (A * k + (float) q->getAlpha() * u + 0.5f), (juce::uint8) (R * k + (float) q->getRed() * u + 0.5f),
                   (juce::uint8) (G * k + (float) q->getGreen() * u + 0.5f), (juce::uint8) (B * k + (float) q->getBlue() * u + 0.5f));
    }
}
void Canvas::wave(juce::Rectangle<float> r, const float* c, int n, double from, double to, int st, const Ink& k)
{
    if (d == nullptr || c == nullptr || n <= 0 || r.isEmpty()) return;
    const float L = (r.getX() - (float) at.getX()) * px, W = r.getWidth() * px, mid = (r.getCentreY() - (float) at.getY()) * px, half = r.getHeight() * 0.5f * px * k.gain, top = mid - r.getHeight() * 0.5f * px,
                bot = mid + r.getHeight() * 0.5f * px;
    const int x0 = juce::roundToInt(L), x1 = juce::roundToInt(L + W), w = x1 - x0;
    if (w <= 0) return;
    const double by = (to - from) / (double) w;
    // each pixel's own column: all of those it covers, or what is between two
    t.assign((size_t) w * 5, 0.0f);
    for (int i = 0; i < w; ++i) {
        double a = from + by * i, b = a + by;
        if (a > b) std::swap(a, b);
        float* o = t.data() + (size_t) i * 5;
        if (b <= 0.0 || a >= (double) n) continue;
        const int j0 = juce::jmax(0, (int) a), j1 = juce::jmin(n, juce::jmax(j0 + 1, (int) std::ceil(b)));
        if (b - a < 1.0) {               // (closer than its columns: from one to the next)
            const double m = juce::jlimit(0.0, (double) (n - 1), (a + b) * 0.5 - 0.5);
            const int j = (int) m, h = juce::jmin(n - 1, j + 1);
            const float f = (float) (m - j);
            for (int q = 0; q < 5; ++q) o[q] = c[j * 5 + q] + (c[h * 5 + q] - c[j * 5 + q]) * f;
            continue;
        }
        const float* s = c + j0 * 5;
        for (int q = 0; q < 5; ++q) o[q] = s[q];
        for (int j = j0 + 1; j < j1; ++j) { s += 5; o[0] = juce::jmin(o[0], s[0]); for (int q = 1; q < 5; ++q) o[q] = juce::jmax(o[q], s[q]); }
    }
    std::vector<float> lev;
    if (k.body > 0.0f) {                 // the level's shape: each side as far as the crests around it reach
        const int reach = juce::jmax(1, juce::roundToInt(k.msPerPx > 0.0f ? k.bodyMs * 0.5f / k.msPerPx * px : 3.0f * px));
        std::vector<float> pk((size_t) w);
        for (int i = 0; i < w; ++i) pk[(size_t) i] = juce::jmax(-t[(size_t) i * 5], t[(size_t) i * 5 + 1]);
        lev.assign((size_t) w, 0.0f);
        std::vector<int> dq;             // (the largest in a window that slides: each looked at once)
        size_t head = 0;
        for (int i = 0, in = 0; i < w; ++i) {
            for (; in < w && in <= i + reach; ++in) { while (dq.size() > head && pk[(size_t) dq.back()] <= pk[(size_t) in]) dq.pop_back(); dq.push_back(in); }
            while (dq[head] < i - reach) ++head;
            lev[(size_t) i] = pk[(size_t) dq[head]];
        }
        float run = 0.0f;                // (its corners rounded, by the same reach)
        std::vector<float> sm((size_t) w);
        const int q = juce::jmax(1, reach / 2);
        for (int i = -q; i < w; ++i) {
            if (i + q < w) run += lev[(size_t) (i + q)];
            if (i - q - 1 >= 0) run -= lev[(size_t) (i - q - 1)];
            if (i >= 0) sm[(size_t) i] = run / (float) (juce::jmin(w - 1, i + q) - juce::jmax(0, i - q) + 1);
        }
        for (int i = 0; i < w; ++i) lev[(size_t) i] = juce::jmax(pk[(size_t) i], sm[(size_t) i]);
    }
    Tone tn[6];
    const bool light = col(Role::well).getPerceivedBrightness() > 0.5f;
    for (int i = 0; i < w; ++i) {
        const float* o = t.data() + (size_t) i * 5;
        float hi = o[1], lo = o[0];
        if (k.solid) hi = juce::jmax(0.0f, hi), lo = juce::jmin(0.0f, lo);
        else {                           // (a steep wave's columns touch)
            if (i > 0) hi = juce::jmax(hi, o[-5]), lo = juce::jmin(lo, o[-4]);
        }
        float y0 = juce::jlimit(top, bot, mid - hi * half), y1 = juce::jlimit(top, bot, mid - lo * half);
        const int x = x0 + i;
        int m = 0;
        if (k.parts) {
            float sh[6];
            juce::Colour cc[6];
            k.parts(i, sh, cc, m);
            float sum = 0.0f, u = 0.0f;
            for (int j = 0; j < m; ++j) sum += sh[j];
            if (sum <= 0.0f) m = 0;
            for (int j = 0; j < m; ++j) u += sh[j] / juce::jmax(1.0e-9f, sum), tn[m - 1 - j] = { cc[j], u };   // (the outermost laid first)
        }
        if (m == 0) { if (k.flat.isTransparent()) m = tones(st, o[2], o[3], o[4], light, tn); else tn[0] = { k.flat, 1.0f }, m = 1; }
        if (k.body > 0.0f && lev[(size_t) i] > 0.0f) {
            const float h = juce::jmin((mid - top) * 0.97f, lev[(size_t) i] * half);
            line(x, mid - h, mid + h, tn[k.parts ? m - 1 : m > 1 ? 1 : 0].c, k.body * k.alpha);
        }
        if (y1 - y0 < px) { const float q = (y0 + y1) * 0.5f; y0 = q - px * 0.5f, y1 = q + px * 0.5f; if (o[1] - o[0] <= 0.00002f && k.solid) continue; }
        for (int j = 0; j < m; ++j) if (tn[j].k > 0.0f) line(x, mid + (y0 - mid) * tn[j].k, mid + (y1 - mid) * tn[j].k, tn[j].c, k.alpha);
    }
}
}
