#include "protocol.h"

#include <cstring>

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
