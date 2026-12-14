#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "server.h"
#include "protocol.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <iostream>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

constexpr std::uint32_t SAMPLE_RATE = 48000;
constexpr std::uint32_t PERIOD_FRAMES = 256;

// Runs on miniaudio's audio thread every period. Keep it fast: no printing, no allocation.
// Whatever is written to `output` is what the playback device plays.
void dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount) {
    (void)device;
    std::memcpy(output, input, frameCount * sizeof(float)); // mono f32: 1 float per frame
}

// Calls the matching uninit function when it goes out of scope, including on early return.
struct ContextGuard {
    ma_context* context;
    ~ContextGuard() { ma_context_uninit(context); }
};

struct DeviceGuard {
    ma_device* device;
    ~DeviceGuard() { ma_device_uninit(device); }
};

std::uint32_t pickDevice(const std::string& label, const ma_device_info* infos, std::uint32_t count) {
    std::cout << label << " devices:\n";
    for (std::uint32_t i = 0; i < count; ++i)
        std::cout << std::format("  [{}] {}{}\n", i, infos[i].name, infos[i].isDefault ? " (default)" : "");

    while (true) {
        std::cout << "Pick " << label << ": ";
        std::string line;
        if (!std::getline(std::cin, line))
            return 0;
        try {
            unsigned long index = std::stoul(line);
            if (index < count)
                return static_cast<std::uint32_t>(index);
        } catch (const std::exception&) {
            // not a number: ask again
        }
        std::cout << std::format("Enter a number from 0 to {}.\n", count - 1);
    }
}

int main() {
    AppServer appServer(8080, "127.0.0.1");
    appServer.start();

    std::jthread telemetryThread([&appServer](std::stop_token stoken) {
        using clock = std::chrono::steady_clock;
        constexpr auto sendInterval = std::chrono::microseconds(33'333); // ~30 Hz
        constexpr double sampleRate = static_cast<double>(SAMPLE_RATE);
        constexpr std::uint64_t hop = PERIOD_FRAMES;

        std::uint32_t sequence = 0;
        std::uint64_t sampleIndex = 0;
        double hopAccumulator = 0.0;

        std::vector<PitchRecord> batch;
        std::vector<std::uint8_t> packet;
        auto lastTick = clock::now();

        while (!stoken.stop_requested()) {
            std::this_thread::sleep_until(lastTick + sendInterval);
            const auto now = clock::now();
            const double elapsedSec = std::chrono::duration<double>(now - lastTick).count();
            lastTick = now;

            // 1. Fractional hop accumulator prevents long-term drift
            hopAccumulator += elapsedSec * (sampleRate / static_cast<double>(hop));
            const auto count = static_cast<std::uint32_t>(hopAccumulator);
            hopAccumulator -= static_cast<double>(count);

            if (count == 0) continue;

            // 2. Generate records from audio sample time (t = index / 48000.0)
            batch.resize(count);
            for (std::uint32_t i = 0; i < count; ++i) {
                const std::uint64_t idx = sampleIndex + (i + 1) * hop; // window end
                const double t = static_cast<double>(idx) / sampleRate;
                const double period = 16.0;
                const double cycle = std::fmod(t, period);

                const bool voiced = (cycle < 12.0);
                const double norm = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * (cycle / period)));

                const float hz = voiced ? static_cast<float>(110.0 + 330.0 * norm) : 0.0f;

                batch[i] = PitchRecord{
                    .hz = hz,
                    .confidence = voiced ? 0.95f : 0.10f,
                    .voiced = voiced ? 1.0f : 0.0f,
                };
            }

            // 3. Encode batch (first record's window end is sampleIndex + hop) and send
            encodePitchBatch(packet, sequence++, sampleIndex + hop, batch);
            appServer.broadcastBinary(packet);

            sampleIndex += static_cast<std::uint64_t>(count) * hop;
        }
    });

    ma_context context;
    if (ma_result result = ma_context_init(nullptr, 0, nullptr, &context); result != MA_SUCCESS) {
        std::cerr << "ma_context_init failed: " << ma_result_description(result) << '\n';
        return 1;
    }
    ContextGuard contextGuard{&context};

    ma_device_info* playbackInfos;
    ma_uint32 playbackCount;
    ma_device_info* captureInfos;
    ma_uint32 captureCount;
    if (ma_result result = ma_context_get_devices(&context, &playbackInfos, &playbackCount, &captureInfos, &captureCount);
        result != MA_SUCCESS) {
        std::cerr << "ma_context_get_devices failed: " << ma_result_description(result) << '\n';
        return 1;
    }
    if (captureCount == 0 || playbackCount == 0) {
        std::cerr << "No capture or playback devices found.\n";
        return 1;
    }

    std::uint32_t captureIndex = pickDevice("capture", captureInfos, captureCount);
    std::uint32_t playbackIndex = pickDevice("playback", playbackInfos, playbackCount);

    ma_device_config config = ma_device_config_init(ma_device_type_duplex);
    config.capture.pDeviceID = &captureInfos[captureIndex].id;
    config.capture.format = ma_format_f32;
    config.capture.channels = 1;
    config.playback.pDeviceID = &playbackInfos[playbackIndex].id;
    config.playback.format = ma_format_f32;
    config.playback.channels = 1;
    config.sampleRate = SAMPLE_RATE;
    config.periodSizeInFrames = PERIOD_FRAMES;
    config.dataCallback = dataCallback;

    ma_device device;
    if (ma_result result = ma_device_init(&context, &config, &device); result != MA_SUCCESS) {
        std::cerr << "ma_device_init failed: " << ma_result_description(result) << '\n';
        return 1;
    }
    DeviceGuard deviceGuard{&device};

    std::cout << std::format("Backend: {}, period: {} frames\n", ma_get_backend_name(context.backend), device.playback.internalPeriodSizeInFrames);

    if (ma_result result = ma_device_start(&device); result != MA_SUCCESS) {
        std::cerr << "ma_device_start failed: " << ma_result_description(result) << '\n';
        return 1;
    }

    std::cout << "Running. Press Enter to quit.\n";
    std::string line;
    std::getline(std::cin, line);
    return 0; // deviceGuard, then contextGuard, run their uninit calls here
}
