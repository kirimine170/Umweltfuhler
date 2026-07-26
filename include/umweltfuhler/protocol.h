#ifndef UMWELTFUHLER_PROTOCOL_H
#define UMWELTFUHLER_PROTOCOL_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace stadtgeist {

constexpr std::size_t kCompactFrameSize = 20;
constexpr std::size_t kPayloadSize = 8;
constexpr std::uint8_t kProtocolVersion = 1;

using CompactFrame = std::array<std::uint8_t, kCompactFrameSize>;
using Payload = std::array<std::uint8_t, kPayloadSize>;

enum class MessageType : std::uint8_t {
    kTelemetry = 0x10,
    kStatus = 0x20,
    kEvent = 0x30,
};

enum class SensorKind : std::uint8_t {
    kCounter = 0x01,
    kArchangelName = 0x02,
};

enum class ValueEncoding : std::uint8_t {
    kInt32 = 0x01,
    kUint32 = 0x02,
    kFloat32 = 0x03,
    kFixedPoint = 0x04,
};

enum class UnitCode : std::uint8_t {
    kCount = 0x01,
};

constexpr std::uint8_t kFrameFlagValid = 1u << 0;
constexpr std::uint8_t kQualityFlagValid = 1u << 0;

std::uint16_t crc16_ccitt_false(const std::uint8_t* data, std::size_t size);

bool encode_compact_frame(
    MessageType message_type,
    std::uint8_t flags,
    std::uint16_t sequence,
    std::uint32_t uptime_ms,
    const std::uint8_t* payload,
    std::uint8_t payload_len,
    CompactFrame* output);

Payload encode_scalar_uint32(
    SensorKind sensor_kind,
    std::uint32_t value,
    std::uint8_t quality_flags,
    UnitCode unit_code);

bool encode_archangel_name(
    const char* name,
    std::size_t name_length,
    Payload* output);

}  // namespace stadtgeist

#endif
