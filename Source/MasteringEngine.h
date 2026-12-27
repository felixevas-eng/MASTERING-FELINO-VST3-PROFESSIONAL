#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

namespace felino {

struct Settings {
    float lowCut = 20, highCut = 18000, comp = 40, bright = 55, width = 70,
          ceiling = -0.5f, output = 0;
    bool bypass = false, multiband = false;
};

struct Meters {
    std::atomic<float> peakL{0}, peakR{0}, rms{0}, truePeak{0},
                       lufsM{-100}, lufsS{-100}, lufsI{-100}, reduction{0};
    std::atomic<bool> resetRequest{false};
};

// Detector de pico real: interpolación x4 (sinc con ventana, 12 coeficientes por fase)
struct TruePeak {
    static constexpr int N = 12, delay = 6;
    std::array<double, N> h{};
    std::array<std::array<double, N>, 3> fir{};
    double previous = 0;
    TruePeak() {
        const double pi = juce::MathConstants<double>::pi;
        for (int p = 0; p < 3; ++p) {
            double sum = 0;
            for (int i = 0; i < N; ++i) {
                const double t = i - 5 - (p + 1) * 0.25;
                fir[p][i] = std::sin(pi * t) / (pi * t) * (0.5 + 0.5 * std::cos(pi * t / 6.0));
                sum += fir[p][i];
            }
            for (auto& c : fir[p]) c /= sum;
        }
    }
    void reset() { h.fill(0); previous = 0; }
    // devuelve el pico alrededor de la muestra que entró hace `delay` muestras
    double push(double x) {
        for (int i = 0; i < N - 1; ++i) h[i] = h[i + 1];
        h[N - 1] = x;
        double inter = 0;
        for (auto& phase : fir) {
            double y = 0;
            for (int i = 0; i < N; ++i) y += phase[i] * h[i];
            inter = std::max(inter, std::abs(y));
        }
        const double result = std::max({std::abs(h[5]), inter, previous});
        previous = inter;
        return result;
    }
};

// Limitador con anticipación: mínimo deslizante + liberación + media móvil
class Limiter {
public:
    void prepare(double sr) {
        L = std::max(8, (int) std::round(sr * 0.0015));
        rel = 1.0 - std::exp(-1.0 / (sr * 0.08));
        qv.assign((size_t) L + 1, 1.0); qi.assign((size_t) L + 1, 0);
        box.assign((size_t) L, 1.0);
        for (auto& d : line) d.assign((size_t) latency() + 1, 0.0);
        reset();
    }
    void reset() {
        for (auto& d : line) std::fill(d.begin(), d.end(), 0.0);
        std::fill(box.begin(), box.end(), 1.0);
        sum = L; env = 1; head = count = 0; n = 0; bp = wp = 0;
        for (auto& t : tp) t.reset();
    }
    int latency() const { return L - 1 + TruePeak::delay; }
    double process(double& l, double& r, double ceil) {
        const double peak = std::max(tp[0].push(l), tp[1].push(r));
        const double req = peak > ceil ? ceil / peak : 1.0;
        const int cap = L + 1;
        while (count > 0 && qv[(size_t) ((head + count - 1) % cap)] >= req) --count;
        qv[(size_t) ((head + count) % cap)] = req; qi[(size_t) ((head + count) % cap)] = n; ++count;
        while (qi[(size_t) head] <= n - L) { head = (head + 1) % cap; --count; }
        ++n;
        env = std::min(qv[(size_t) head], env + (1.0 - env) * rel);
        sum += env - box[(size_t) bp]; box[(size_t) bp] = env; bp = (bp + 1) % L;
        const double g = std::min(1.0, sum / L);
        const int size = (int) line[0].size();
        line[0][(size_t) wp] = l; line[1][(size_t) wp] = r;
        wp = (wp + 1) % size;                       // wp apunta a la muestra más antigua
        l = juce::jlimit(-ceil, ceil, line[0][(size_t) wp] * g);
        r = juce::jlimit(-ceil, ceil, line[1][(size_t) wp] * g);
        return g;
    }
private:
    int L = 64, head = 0, count = 0, bp = 0, wp = 0;
    long long n = 0;
    double rel = 0.001, env = 1, sum = 64;
    std::vector<double> qv, box, line[2];
    std::vector<long long> qi;
    TruePeak tp[2];
};

// Loudness ITU-R BS.1770: ponderación K, momentáneo, corto plazo e integrado con puertas
class Loudness {
public:
    void prepare(double sr) {
        const double pi = juce::MathConstants<double>::pi;
        double K = std::tan(pi * 1681.974450955533 / sr), Q = 0.7071752369554196;
        const double Vh = std::pow(10.0, 3.999843853973347 / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
        double a0 = 1 + K / Q + K * K;
        shelf = {(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0};
        K = std::tan(pi * 38.13547087602444 / sr); Q = 0.5003270373238773; a0 = 1 + K / Q + K * K;
        hp = {1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0};
        blockLength = (int) std::round(sr * 0.1);
        reset();
    }
    void reset() {
        for (auto& c : z) for (auto& v : c) v = 0;
        blocks.fill(0); histN.fill(0); histE.fill(0);
        acc = 0; pos = 0; done = 0; m = s = i = -100;
    }
    void push(double l, double r) {
        const double a = run(hp, run(shelf, l, z[0]), z[1]);
        const double b = run(hp, run(shelf, r, z[2]), z[3]);
        acc += a * a + b * b;
        if (++pos >= blockLength) finishBlock();
    }
    float m = -100, s = -100, i = -100;
private:
    struct Biquad { double b0, b1, b2, a1, a2; };
    static double run(const Biquad& c, double x, std::array<double, 2>& st) {
        const double y = c.b0 * x + st[0];
        st[0] = c.b1 * x - c.a1 * y + st[1];
        st[1] = c.b2 * x - c.a2 * y;
        return y;
    }
    static float lufs(double e) { return e > 1e-10 ? (float) (-0.691 + 10 * std::log10(e)) : -100.0f; }
    double mean(int count) const {
        double e = 0;
        for (int k = 0; k < count; ++k) e += blocks[(size_t) ((done - 1 - k) % 30)];
        return e / count;
    }
    void finishBlock() {
        blocks[(size_t) (done % 30)] = acc / blockLength; ++done; acc = 0; pos = 0;
        if (done < 4) return;
        const double e = mean(4);
        m = lufs(e); if (done >= 30) s = lufs(mean(30));
        if (m <= -70) return;
        const auto bin = (size_t) juce::jlimit(0, 799, (int) ((m + 70) * 10));
        ++histN[bin]; histE[bin] += e;
        double total = 0; long long num = 0;
        for (size_t k = 0; k < 800; ++k) { total += histE[k]; num += histN[k]; }
        const int gate = juce::jlimit(0, 799, (int) ((lufs(total / (double) num) - 10 + 70) * 10));
        total = 0; num = 0;
        for (size_t k = (size_t) gate; k < 800; ++k) { total += histE[k]; num += histN[k]; }
        if (num > 0) i = lufs(total / (double) num);
    }
    Biquad shelf{}, hp{};
    std::array<std::array<double, 2>, 4> z{};
    std::array<double, 30> blocks{};
    std::array<long long, 800> histN{};
    std::array<double, 800> histE{};
    double acc = 0; int pos = 0, blockLength = 4800; long long done = 0;
};

class Engine {
    using Smooth = juce::SmoothedValue<double>;
    using LR = juce::dsp::LinkwitzRileyFilter<double>;
public:
    Meters meters;

    void prepare(double sr, const Settings& s) {
        rate = sr;
        const juce::dsp::ProcessSpec spec{sr, 512, 2};
        using T = juce::dsp::StateVariableTPTFilterType;
        low.prepare(spec); low.setType(T::highpass);
        high.prepare(spec); high.setType(T::lowpass);
        shelf.prepare(spec); shelf.setType(juce::dsp::FirstOrderTPTFilterType::highpass);
        shelf.setCutoffFrequency(std::min(7000.0, sr * 0.4));
        side.prepare({sr, 512, 1}); side.setType(juce::dsp::FirstOrderTPTFilterType::lowpass);
        side.setCutoffFrequency(120.0);
        for (auto* f : {&x1, &x2, &ap}) f->prepare(spec);
        x1.setCutoffFrequency(200.0); x2.setCutoffFrequency(3000.0); ap.setCutoffFrequency(3000.0);
        ap.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
        limiter.prepare(sr); loudness.prepare(sr); meterTp[0].reset(); meterTp[1].reset();
        for (auto& d : dry) d.assign((size_t) limiter.latency() + 1, 0.0);
        dryPos = 0; envelope.fill(0); rmsAcc = 0;
        attack = 1 - std::exp(-1.0 / (sr * 0.02));
        release = 1 - std::exp(-1.0 / (sr * 0.15));
        for (auto* v : {&lo, &hi, &comp, &bright, &width, &ceil, &out, &wet, &multi})
            v->reset(sr, 0.03);
        set(s, true);
    }
    int latency() const { return limiter.latency(); }

    void set(const Settings& s, bool now = false) {
        auto apply = [now](Smooth& v, double x) { now ? v.setCurrentAndTargetValue(x) : v.setTargetValue(x); };
        apply(lo, s.lowCut); apply(hi, std::min((double) s.highCut, rate * 0.45));
        apply(comp, s.comp / 100.0); apply(bright, (s.bright - 50.0) * 0.12);
        apply(width, s.width <= 50 ? s.width / 50.0 : 1.0 + (s.width - 50.0) / 100.0);
        apply(ceil, juce::Decibels::decibelsToGain((double) s.ceiling));
        apply(out, juce::Decibels::decibelsToGain((double) s.output));
        apply(wet, s.bypass ? 0.0 : 1.0); apply(multi, s.multiband ? 1.0 : 0.0);
    }

    template <typename F>
    void process(F* left, F* right, int numSamples) {
        if (meters.resetRequest.exchange(false)) loudness.reset();
        double pl = 0, pr = 0, tpk = 0, gr = 1;
        const double rmsCoeff = 1 - std::exp(-1.0 / (rate * 0.3));
        for (int k = 0; k < numSamples; ++k) {
            const double inL = std::isfinite(left[k]) ? (double) left[k] : 0.0;
            const double inR = right == nullptr ? inL : (std::isfinite(right[k]) ? (double) right[k] : 0.0);
            const double f1 = lo.getNextValue(), f2 = hi.getNextValue();
            if ((tick++ & 15) == 0) { low.setCutoffFrequency(f1); high.setCutoffFrequency(f2); }
            const double c = comp.getNextValue(), mb = multi.getNextValue();
            const double shelfGain = juce::Decibels::decibelsToGain(bright.getNextValue()) - 1.0;
            double x[2] = {inL, inR};
            for (int ch = 0; ch < 2; ++ch) {
                x[ch] = high.processSample(ch, low.processSample(ch, x[ch]));
                x[ch] += shelfGain * shelf.processSample(ch, x[ch]);
            }

            // compresor de banda ancha y de 3 bandas, con fundido entre ambos
            double band[3][2], single[2] = {x[0], x[1]};
            for (int ch = 0; ch < 2; ++ch) {
                double rest = 0;
                x1.processSample(ch, x[ch], band[0][ch], rest);
                x2.processSample(ch, rest, band[1][ch], band[2][ch]);
                band[0][ch] = ap.processSample(ch, band[0][ch]);
            }
            const double wide = compress(3, single, c);
            double sumL = 0, sumR = 0;
            for (int b = 0; b < 3; ++b) {
                const double g = compress(b, band[b], c);
                sumL += band[b][0] * g; sumR += band[b][1] * g;
            }
            double l = single[0] * wide * (1 - mb) + sumL * mb;
            double r = single[1] * wide * (1 - mb) + sumR * mb;

            // anchura M/S: la suma mono (M) no cambia y los graves no se ensanchan
            const double w = width.getNextValue(), mid = 0.5 * (l + r), sd = 0.5 * (l - r);
            const double sideLow = side.processSample(0, sd);
            const double s = w * sd - std::max(0.0, w - 1.0) * sideLow;
            const double gain = out.getNextValue();
            l = (mid + s) * gain; r = (mid - s) * gain;
            gr = std::min(gr, limiter.process(l, r, ceil.getNextValue()));

            const int size = (int) dry[0].size();
            dry[0][(size_t) dryPos] = inL; dry[1][(size_t) dryPos] = inR;
            dryPos = (dryPos + 1) % size;
            const double mix = wet.getNextValue();
            l = l * mix + dry[0][(size_t) dryPos] * (1 - mix);
            r = r * mix + dry[1][(size_t) dryPos] * (1 - mix);

            left[k] = (F) l; if (right != nullptr) right[k] = (F) r;
            pl = std::max(pl, std::abs(l)); pr = std::max(pr, std::abs(r));
            tpk = std::max({tpk, meterTp[0].push(l), meterTp[1].push(r)});
            rmsAcc += rmsCoeff * (0.5 * (l * l + r * r) - rmsAcc);
            loudness.push(l, right != nullptr ? r : 0.0);
        }
        raise(meters.peakL, (float) pl); raise(meters.peakR, (float) pr); raise(meters.truePeak, (float) tpk);
        meters.rms = (float) std::sqrt(rmsAcc);
        meters.lufsM = loudness.m; meters.lufsS = loudness.s; meters.lufsI = loudness.i;
        meters.reduction = (float) juce::Decibels::gainToDecibels(gr);
    }
private:
    static void raise(std::atomic<float>& a, float v) {
        auto old = a.load();
        while (v > old && ! a.compare_exchange_weak(old, v)) {}
    }
    double compress(int b, const double* x, double amount) {
        const double level = std::max(std::abs(x[0]), std::abs(x[1]));
        auto& e = envelope[(size_t) b];
        e += (level > e ? attack : release) * (level - e);
        const double db = juce::Decibels::gainToDecibels(e, -120.0);
        const double over = db - (-6.0 - 24.0 * amount);
        const double ratio = 1.0 + 3.0 * amount;
        // rodilla suave de 6 dB
        const double soft = over <= -3 ? 0 : over >= 3 ? over : (over + 3) * (over + 3) / 12.0;
        return juce::Decibels::decibelsToGain(-soft * (1.0 - 1.0 / ratio) + 3.0 * amount);
    }
    double rate = 48000, attack = 0, release = 0, rmsAcc = 0;
    unsigned tick = 0;
    int dryPos = 0;
    Smooth lo, hi, comp, bright, width, ceil, out, wet, multi;
    juce::dsp::StateVariableTPTFilter<double> low, high;
    juce::dsp::FirstOrderTPTFilter<double> shelf, side;
    LR x1, x2, ap;
    std::array<double, 4> envelope{};
    std::vector<double> dry[2];
    Limiter limiter;
    Loudness loudness;
    TruePeak meterTp[2];
};
} // namespace felino
