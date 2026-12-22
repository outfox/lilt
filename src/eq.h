#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <emmintrin.h>
#include <numbers>

namespace lilt {
using Levels = std::array<double, 8>;
constexpr Levels warm{7.5, 5.75, 1, 0, -0.75, -3.5, -6.5, -8.75};
constexpr Levels original{7.5, 5.75, 1, 0, -0.25, -1.25, -3, -8.75};
constexpr std::array<double, 7> hz{40, 100, 250, 630, 1600, 4000, 10000};
constexpr int preamp = 7;

struct Shelf {
    double b0, b1, b2, a1, a2;

    void advance(const Shelf& d) {
        b0 += d.b0;
        b1 += d.b1;
        b2 += d.b2;
        a1 += d.a1;
        a2 += d.a2;
    }

    Shelf stepTo(const Shelf& end, double scale) const {
        return {(end.b0 - b0) * scale, (end.b1 - b1) * scale, (end.b2 - b2) * scale,
                (end.a1 - a1) * scale, (end.a2 - a2) * scale};
    }
};

// Low shelf that changes the level below `frequency` by `db`, with slope S = 1 from the RBJ Audio EQ Cookbook.
// At 0 dB the output equals the input exactly.
inline Shelf shelf(double frequency, double db, double rate) {
    const double w = 2 * std::numbers::pi * frequency / rate;
    const double a = std::pow(10., db / 40);
    const double c = std::cos(w);
    const double s = std::sqrt(2 * a) * std::sin(w);
    const double p = a + 1, m = a - 1;
    const double d = p + m * c + s;
    return {a * (p - m * c + s) / d, 2 * a * (m - p * c) / d, a * (p - m * c - s) / d,
            -2 * (m + p * c) / d, (p + m * c - s) / d};
}

struct Curve {
    std::array<Shelf, 6> filters{};
    double gain{};

    Curve() = default;
    Curve(const Levels& db, double rate) {
        gain = std::pow(10., (db[6] + db[preamp]) / 20);
        for (int i = 0; i < 6; ++i) {
            double split = std::min(std::sqrt(hz[i] * hz[i + 1]), rate * 0.45);
            filters[i] = shelf(split, db[i] - db[i + 1], rate);
        }
    }
};

class Processor {
    struct History {
        __m128d x1{}, x2{}, y1{}, y2{};
        __m128d tick(__m128d x, const Shelf& f) {
            const auto feed = _mm_add_pd(_mm_mul_pd(x1, _mm_set1_pd(f.b1)), _mm_mul_pd(x2, _mm_set1_pd(f.b2)));
            const auto back = _mm_add_pd(_mm_mul_pd(y1, _mm_set1_pd(f.a1)), _mm_mul_pd(y2, _mm_set1_pd(f.a2)));
            const auto y = _mm_add_pd(_mm_mul_pd(x, _mm_set1_pd(f.b0)), _mm_sub_pd(feed, back));
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };
    History history[6]{};
    Levels last{};
    Curve current{}, target{}, step{};
    double sampleRate{};
    int remaining{};

    void update(const Levels& levels, double rate) {
        if (rate == sampleRate && levels == last) return;
        target = Curve(levels, rate);
        last = levels;
        if (rate != sampleRate) {
            sampleRate = rate;
            current = target;
            remaining = 0;
            for (auto& h : history) h = {};
        } else {
            remaining = static_cast<int>(rate * .015);
            const double scale = 1. / remaining;
            step.gain = (target.gain - current.gain) * scale;
            for (int i = 0; i < 6; ++i)
                step.filters[i] = current.filters[i].stepTo(target.filters[i], scale);
        }
    }

public:
    void reset() { sampleRate = 0; }

    void process(const Levels& levels, double rate, float** in, float** out, int frames, bool add) {
        update(levels, rate);
        const auto mode = _mm_getcsr();
        // Set FTZ and DAZ so denormals count as zero here. The caller's mode is restored before returning.
        _mm_setcsr(mode | 0x8040);
        alignas(16) __m128d buffer[128];
        for (int pos = 0; pos < frames;) {
            const int count = std::min(128, frames - pos);
            const int ramp = std::min(remaining, count);
            for (int n = 0; n < count; ++n) {
                if (n < ramp) current.gain += step.gain;
                buffer[n] = _mm_mul_pd(_mm_set_pd(in[1][pos + n], in[0][pos + n]), _mm_set1_pd(current.gain));
            }
            for (int i = 0; i < 6; ++i) {
                auto& f = current.filters[i];
                auto& h = history[i];
                for (int n = 0; n < ramp; ++n) {
                    f.advance(step.filters[i]);
                    buffer[n] = h.tick(buffer[n], f);
                }
                for (int n = ramp; n < count; ++n) buffer[n] = h.tick(buffer[n], f);
            }
            if (ramp && !(remaining -= ramp)) current = target;
            for (int n = 0; n < count; ++n) {
                const auto pair = _mm_cvtpd_ps(buffer[n]);
                const float left = _mm_cvtss_f32(pair);
                const float right = _mm_cvtss_f32(_mm_shuffle_ps(pair, pair, 0x55));
                out[0][pos+n] = add ? out[0][pos+n] + left : left;
                out[1][pos+n] = add ? out[1][pos+n] + right : right;
            }
            pos += count;
        }
        _mm_setcsr(mode);
    }
};
} // namespace lilt
