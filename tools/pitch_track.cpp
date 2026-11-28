#include "fft.h"
#include "wav.h"
#include "hps.h"

#include <fstream>
#include <iostream>
#include <cstdlib>
#include <vector>
#include <iomanip>
#include <numbers>
#include <cmath>
#include <complex>

namespace {

constexpr int SAMPLE_RATE = 44100;

constexpr int WINDOW_LEN = 4096;
constexpr int SAMPLE_LEN = 2048;
constexpr int SAMPLE_OVERLAP = 256;

}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: pitch_track input.wav\n";
        return EXIT_FAILURE;
    }

    WavData wav = readWav(argv[1]);

    if (wav.sampleRate != SAMPLE_RATE) {
        std::cerr << "pitch_track: expected " << SAMPLE_RATE << " Hz, got " << wav.sampleRate << " Hz\n";
        return EXIT_FAILURE;
    }

    GpuFft fft(WINDOW_LEN);
    HpsDetector hps(HpsConfig{44100.0});
    std::vector<std::complex<float>> signal(WINDOW_LEN, {0.0f, 0.0f});
    std::vector<std::complex<float>> spectrum(WINDOW_LEN);

    std::ofstream csv("pitch.csv");
    if (csv) {
        csv << std::fixed << std::setprecision(4);
        csv << "time,hz,confidence,voiced\n";
    }

    std::vector<double> hannWindow(SAMPLE_LEN);
    for (int n = 0; n < SAMPLE_LEN; n++) {
        hannWindow[n] =  0.5 * (1 - std::cos(2 * std::numbers::pi * n / SAMPLE_LEN));
    }

    int samplesWritten = 0;
    const int numSamples = wav.samples.size();
    for (int i = 0; i + SAMPLE_LEN <= numSamples; i += SAMPLE_OVERLAP) {
        for (int n = 0; n < SAMPLE_LEN; n++) {
            signal[n] = static_cast<float>(wav.samples[i + n] * hannWindow[n]);
        }
        fft.forward(signal.data(), spectrum.data());
        auto pitch = hps.estimate(spectrum);
        const double time = (i + (SAMPLE_LEN - 1) / 2.0) / SAMPLE_RATE;
        if (csv) {
            csv << time << ',' << pitch.hz << ',' << pitch.confidence << ',' << pitch.voiced << '\n';
        }
        samplesWritten++;
    }

    std::cout << samplesWritten << " samples written\n";

    return EXIT_SUCCESS;
}
