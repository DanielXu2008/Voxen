#include "engine.h"

#include <cmath>
#include <cstring>
#include <numbers>

void PitchRing::push(const PitchRecord& rec) noexcept {
    const auto h = head.load(std::memory_order_relaxed);
    const auto t = tail.load(std::memory_order_acquire);
    if (h - t >= RING_CAP) { 
        return;
    }
    slots[h & (RING_CAP - 1)] = rec;
    head.store(h + 1, std::memory_order_release);
}

void PitchRing::drain(std::vector<PitchRecord>& out) {
    out.clear();
    const auto t = tail.load(std::memory_order_relaxed);
    const auto h = head.load(std::memory_order_acquire);
    for (std::size_t i = t; i != h; i++) {
        out.push_back(slots[i & (RING_CAP - 1)]);
    }
    tail.store(h, std::memory_order_release);
}

AudioEngine::AudioEngine() {
    for (std::size_t i = 0; i < WINDOW_SIZE; ++i) {
        hann[i] = 0.5f * (1.0f - std::cos(2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(WINDOW_SIZE - 1)));
    }
}

void AudioEngine::processBlock(const float* input, float* output, std::size_t frameCount) noexcept {
    std::memcpy(output, input, frameCount * sizeof(float));

    if (frameCount < WINDOW_SIZE) {
        std::memmove(history.data(), history.data() + frameCount, (WINDOW_SIZE - frameCount) * sizeof(float));
        std::memcpy(history.data() + (WINDOW_SIZE - frameCount), input, frameCount * sizeof(float));
    }

    fftIn.fill({0.0f, 0.0f});
    for (std::size_t i = 0; i < WINDOW_SIZE; ++i) {
        fftIn[i] = {history[i] * hann[i], 0.0f};
    }

    fft.forward(fftIn.data(), fftOut.data());
    const PitchEstimate est = detector.estimate(fftOut);

    ring.push({static_cast<float>(est.hz), static_cast<float>(est.confidence), est.voiced ? 1.0f : 0.0f});
}

