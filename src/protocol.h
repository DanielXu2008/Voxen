#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

static_assert(std::endian::native == std::endian::little, "Protocol requires little-endian host");

constexpr std::uint16_t PROTOCOL_VERSION = 1;

enum class MessageType : std::uint16_t {
    PITCH_BATCH = 1,
};

struct MessageHeader {
    MessageType   type;
    std::uint16_t version;
    std::uint32_t sequence;
    std::uint64_t sampleIndex;
    std::uint32_t count;
    std::uint32_t stride;
};

static_assert(sizeof(MessageHeader) == 24);
static_assert(offsetof(MessageHeader, type) == 0);
static_assert(offsetof(MessageHeader, version) == 2);
static_assert(offsetof(MessageHeader, sequence) == 4);
static_assert(offsetof(MessageHeader, sampleIndex) == 8);
static_assert(offsetof(MessageHeader, count) == 16);
static_assert(offsetof(MessageHeader, stride) == 20);

struct PitchRecord {
    float hz;
    float confidence;
    float voiced; 
};

static_assert(sizeof(PitchRecord) == 12);
static_assert(offsetof(PitchRecord, hz) == 0);
static_assert(offsetof(PitchRecord, confidence) == 4);
static_assert(offsetof(PitchRecord, voiced) == 8);

void encodePitchBatch(std::vector<std::uint8_t>& out, std::uint32_t sequence, std::uint64_t sampleIndex, std::span<const PitchRecord> records);