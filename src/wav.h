#pragma once

#include <string>
#include <vector>

struct WavData {
    std::vector<float> samples;  // mono, range -1..1 (multi-channel files are averaged)
    int sampleRate = 0;
    int channels = 0;            // channel count in the file
};

// Reads 16-bit PCM, 24-bit PCM, or 32-bit float WAV. Throws std::runtime_error on failure.
WavData readWav(const std::string& path);

// Writes 16-bit mono PCM. Samples are clamped to -1..1. Throws std::runtime_error on failure.
void writeWav(const std::string& path, const std::vector<float>& samples, int sampleRate);
