#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "server.h"

#include <cstdint>
#include <cstring>
#include <format>
#include <iostream>
#include <string>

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
