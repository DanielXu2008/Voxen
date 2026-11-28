#pragma once

#include <span>
#include <vector>
#include <complex>

struct PitchEstimate {
    double hz = 0.0;          // 0 when unvoiced
    double confidence = 0.0;  // 0..1: share of in-band energy that sits on the harmonics
    bool voiced = false;
};

struct HpsConfig {
    double sampleRate = 48000.0;
    int fftSize = 4096;          // 2048-sample Hann window, zero-padded 2x
    double minHz = 80.0;         // low male voice
    double maxHz = 1000.0;       // high soprano
    int numHarmonics = 5;
    double gridCents = 5.0;      // spacing of f0 candidates
    double floorRatio = 0.01;    // magnitudes under 1% of the peak count as "nothing here"
    double minConfidence = 0.9;  // voiced/unvoiced threshold: tune on real recordings
    double minPeak = 1e-3;       // silence gate: depends on input level
};

class HpsDetector {
public:
    explicit HpsDetector(const HpsConfig& config);

    // spectrum: full FFT output (fftSize values) of a Hann-windowed, zero-padded frame.
    PitchEstimate estimate(std::span<const std::complex<float>> spectrum);

private:
    // Magnitude at a fractional bin position (linear interpolation between neighbors).
    double magnitudeAt(double bin) const;

    // Mean log magnitude at h*f0. A log-sum is a product in disguise, without overflow.
    // The floor stops one empty harmonic (e.g. a missing fundamental) from vetoing the candidate.
    double score(double f0, double floorMag) const;

    // Returns a bin that is a genuine local maximum within +/- radius of `bin`, or -1.
    int localMaxNear(double bin, int radius) const;

    // Log-magnitude parabolic interpolation around a local maximum. Returns a fractional bin.
    double interpolatePeakBin(int k) const;

    // The coarse f0 is within a few cents, so h*f0 lands within a fraction of a bin of the
    // real harmonic. That makes the harmonic number unambiguous (unlike assigning h by
    // which search window a peak happens to fall in).
    double refine(double f0) const;

    // Share of energy between 0.5*f0 and (H + 0.5)*f0 that lies within +/-2 bins of a harmonic.
    // A heuristic: near 1 for a clean voice, low for breath noise. Threshold must be tuned.
    double harmonicEnergyShare(double f0) const;

    HpsConfig config_;
    double binHz_ = 0.0;
    std::vector<double> candidates_;  // precomputed once
    std::vector<double> mag_;         // reused every frame: no allocation per call
};
