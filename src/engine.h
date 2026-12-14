#pragma once

#include "fft.h"
#include "hps.h"
#include "protocol.h"

#include <array>
#include <atomic>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

constexpr std::size_t WINDOW_SIZE = 2048;
constexpr std::size_t FFT_SIZE    = 4096;
constexpr std::size_t RING_CAP    = 64; // Must be a power of 2

struct PitchRing {
    alignas(64) std::atomic<std::size_t> head{0};
    alignas(64) std::atomic<std::size_t> tail{0};
    std::array<PitchRecord, RING_CAP> slots{};

    void push(const PitchRecord& rec) noexcept;
    void drain(std::vector<PitchRecord>& out);
};

struct AudioEngine {
    GpuFft fft{FFT_SIZE};
    HpsDetector detector{HpsConfig{.minConfidence = 0.75}};

    std::array<float, WINDOW_SIZE> hann{};
    std::array<float, WINDOW_SIZE> history{};
    std::array<std::complex<float>, FFT_SIZE> fftIn{};
    std::array<std::complex<float>, FFT_SIZE> fftOut{};
    PitchRing ring{};

    AudioEngine();
    void processBlock(const float* input, float* output, std::size_t frameCount) noexcept;
};
