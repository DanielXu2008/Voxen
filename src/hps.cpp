#include "hps.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

HpsDetector::HpsDetector(const HpsConfig& config) : config_(config) {
    if (config.maxHz * config.numHarmonics >= config.sampleRate / 2) {
        throw std::invalid_argument("HpsDetector: highest harmonic would pass Nyquist");
    }
    binHz_ = config.sampleRate / config.fftSize;
    mag_.resize(config.fftSize / 2 + 1);

    // Log-spaced candidates: equal spacing in cents means equal precision at every note.
    const double step = std::exp2(config.gridCents / 1200.0);
    for (double f = config.minHz; f <= config.maxHz; f *= step) candidates_.push_back(f);
}

PitchEstimate HpsDetector::estimate(std::span<const std::complex<float>> spectrum) {
    if (static_cast<int>(spectrum.size()) != config_.fftSize) {
        throw std::invalid_argument("HpsDetector: spectrum size doesn't match fftSize");
    }

    double peak = 0.0;
    for (std::size_t k = 0; k < mag_.size(); ++k) {
        mag_[k] = std::abs(spectrum[k]);
        peak = std::max(peak, mag_[k]);
    }
    if (peak < config_.minPeak) return {};  // silence

    // 1. Coarse search: which f0 lines up best with the harmonic peaks?
    const double floorMag = peak * config_.floorRatio;
    double bestF0 = candidates_.front();
    double bestScore = -1e300;
    for (double f0 : candidates_) {
        const double s = score(f0, floorMag);
        if (s > bestScore) {
            bestScore = s;
            bestF0 = f0;
        }
    }

    // 2. Refine: interpolate the strongest harmonic, divide by its harmonic number.
    const double f0 = refine(bestF0);

    // 3. Voicing: is the energy concentrated on the harmonics, or spread out like noise?
    const double confidence = harmonicEnergyShare(f0);
    const bool voiced = confidence >= config_.minConfidence;
    return {voiced ? f0 : 0.0, confidence, voiced};
}

double HpsDetector::magnitudeAt(double bin) const {
    const int i = static_cast<int>(bin);
    const double frac = bin - i;
    return mag_[i] * (1.0 - frac) + mag_[i + 1] * frac;
}

double HpsDetector::score(double f0, double floorMag) const {
    double sum = 0.0;
    int count = 0;
    for (int h = 1; h <= config_.numHarmonics; ++h) {
        const double bin = h * f0 / binHz_;
        if (bin >= mag_.size() - 1) break;
        sum += std::log(std::max(magnitudeAt(bin), floorMag));
        ++count;
    }
    return count > 0 ? sum / count : -1e300;
}

int HpsDetector::localMaxNear(double bin, int radius) const {
    const int last = static_cast<int>(mag_.size()) - 2;
    const int center = static_cast<int>(std::lround(bin));
    const int lo = std::max(1, center - radius);
    const int hi = std::min(last, center + radius);
    if (lo > hi) return -1;

    int best = lo;
    for (int k = lo + 1; k <= hi; ++k) {
        if (mag_[k] > mag_[best]) best = k;
    }
    const bool isPeak = mag_[best] >= mag_[best - 1] && mag_[best] >= mag_[best + 1];
    return isPeak ? best : -1;
}

double HpsDetector::interpolatePeakBin(int k) const {
    const double a = std::log(mag_[k - 1] + 1e-12);
    const double b = std::log(mag_[k] + 1e-12);
    const double g = std::log(mag_[k + 1] + 1e-12);
    const double denom = a - 2.0 * b + g;
    if (denom >= -1e-12) return k;  // flat top: no usable curvature
    return k + std::clamp(0.5 * (a - g) / denom, -0.5, 0.5);
}

double HpsDetector::refine(double f0) const {
    int bestK = -1;
    int bestH = 1;
    for (int h = 1; h <= config_.numHarmonics; ++h) {
        const int k = localMaxNear(h * f0 / binHz_, 2);
        if (k >= 0 && (bestK < 0 || mag_[k] > mag_[bestK])) {
            bestK = k;
            bestH = h;
        }
    }
    if (bestK < 0) return f0;  // no clean peak anywhere: keep the coarse estimate
    return interpolatePeakBin(bestK) * binHz_ / bestH;
}

double HpsDetector::harmonicEnergyShare(double f0) const {
    const int last = static_cast<int>(mag_.size()) - 1;
    const int lo = std::max(1, static_cast<int>(0.5 * f0 / binHz_));
    const int hi = std::min(last, static_cast<int>((config_.numHarmonics + 0.5) * f0 / binHz_));

    double band = 0.0;
    for (int k = lo; k <= hi; ++k) band += mag_[k] * mag_[k];

    double onHarmonics = 0.0;
    for (int h = 1; h <= config_.numHarmonics; ++h) {
        const int c = static_cast<int>(std::lround(h * f0 / binHz_));
        for (int k = std::max(lo, c - 2); k <= std::min(hi, c + 2); ++k) onHarmonics += mag_[k] * mag_[k];
    }
    return band > 0.0 ? onHarmonics / band : 0.0;
}
