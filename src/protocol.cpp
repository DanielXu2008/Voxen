#pragma once

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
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

void encodePitchBatch(std::vector<std::uint8_t>& out, std::uint32_t sequence, std::uint64_t sampleIndex, std::span<const PitchRecord> records) {
    const MessageHeader header{
        .type        = MessageType::PITCH_BATCH,
        .version     = PROTOCOL_VERSION,
        .sequence    = sequence,
        .sampleIndex = sampleIndex,
        .count       = static_cast<std::uint32_t>(records.size()),
        .stride      = 3,
    };

    const std::size_t payloadBytes = records.size_bytes();
    out.resize(sizeof(MessageHeader) + payloadBytes);

    std::memcpy(out.data(), &header, sizeof(MessageHeader));
    if (payloadBytes > 0) {
        std::memcpy(out.data() + sizeof(MessageHeader), records.data(), payloadBytes);
    }
}
