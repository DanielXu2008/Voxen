#include "fft.h"
#include "hps.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <span>
#include <stdexcept>
#include <vector>

std::vector<std::complex<float>> frame(double f0, const std::vector<double>& amps, double noise, unsigned seed) {
    std::vector<std::complex<float>> x(4096, {0, 0});
    unsigned s = seed;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double(1 << 24) - 0.5; };
    for (int n = 0; n < 2048; ++n) {
        double v = noise * rnd();
        for (std::size_t h = 0; h < amps.size(); ++h)
            v += 0.4 * amps[h] * std::sin(2 * std::numbers::pi * (h + 1) * f0 * n / 48000.0);
        const double w = 0.5 * (1 - std::cos(2 * std::numbers::pi * n / 2048));
        x[n] = {float(v * w), 0};
    }
    return x;
}

int main() {
    GpuFft fft(4096);
    HpsDetector hps(HpsConfig{});
    std::vector<std::complex<float>> spec(4096);

    struct Case { const char* name; std::vector<double> amps; double noise; };
    const Case cases[] = {
        {"weak fundamental", {0.3, 1.0, 0.6, 0.3}, 0.0},
        {"missing fundamental", {0.0, 1.0, 0.6, 0.3}, 0.0},
        {"missing fund + noise", {0.0, 1.0, 0.6, 0.3}, 0.2},
    };
    for (const auto& c : cases) {
        int fails = 0, unvoiced = 0, count = 0;
        double worst = 0, sum = 0, minConf = 1;
        for (int f = 80; f <= 1000; ++f) {
            const auto x = frame(f, c.amps, c.noise, f);
            fft.forward(x.data(), spec.data());
            const auto p = hps.estimate(spec);
            minConf = std::min(minConf, p.confidence);
            if (!p.voiced) { ++unvoiced; continue; }
            const double cents = 1200 * std::log2(p.hz / f);
            if (std::abs(cents) > 50) { ++fails; continue; }
            worst = std::max(worst, std::abs(cents)); sum += std::abs(cents); ++count;
        }
        std::printf("%-22s fails %d, unvoiced %d, worst %.2f c, mean %.3f c, min conf %.2f\n",
                    c.name, fails, unvoiced, worst, count ? sum / count : 0.0, minConf);
    }
    // Pure noise should come out unvoiced
    int noiseVoiced = 0;
    double maxConf = 0;
    for (int i = 0; i < 200; ++i) {
        const auto x = frame(100, {}, 0.5, 1000 + i);
        fft.forward(x.data(), spec.data());
        const auto p = hps.estimate(spec);
        noiseVoiced += p.voiced;
        maxConf = std::max(maxConf, p.confidence);
    }
    std::printf("pure noise: %d / 200 frames called voiced, max confidence %.2f\n", noiseVoiced, maxConf);
}
