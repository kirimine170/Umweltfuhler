#include "umweltfuhler/protocol.h"

#include <algorithm>

namespace stadtgeist {
namespace {

void write_le16(std::uint8_t* destination, std::uint16_t value) {
    destination[0] = static_cast<std::uint8_t>(value);
    destination[1] = static_cast<std::uint8_t>(value >> 8);
}

void write_le32(std::uint8_t* destination, std::uint32_t value) {
    destination[0] = static_cast<std::uint8_t>(value);
    destination[1] = static_cast<std::uint8_t>(value >> 8);
    destination[2] = static_cast<std::uint8_t>(value >> 16);
    destination[3] = static_cast<std::uint8_t>(value >> 24);
}

}  // namespace

std::uint16_t crc16_ccitt_false(const std::uint8_t* data, std::size_t size) {
    std::uint16_t crc = 0xffff;
    for (std::size_t index = 0; index < size; ++index) {
        crc ^= static_cast<std::uint16_t>(data[index]) << 8;
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000u) != 0
                      ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021u)
                      : static_cast<std::uint16_t>(crc << 1);
        }
    }
    return crc;
}

bool encode_compact_frame(
    MessageType message_type,
    std::uint8_t flags,
    std::uint16_t sequence,
    std::uint32_t uptime_ms,
    const std::uint8_t* payload,
    std::uint8_t payload_len,
    CompactFrame* output) {
    if (output == nullptr || payload_len > kPayloadSize ||
        (payload == nullptr && payload_len != 0)) {
        return false;
    }

    output->fill(0);
    (*output)[0] = kProtocolVersion;
    (*output)[1] = static_cast<std::uint8_t>(message_type);
    (*output)[2] = flags;
    write_le16(&(*output)[3], sequence);
    write_le32(&(*output)[5], uptime_ms);
    (*output)[9] = payload_len;
    if (payload_len != 0) {
        std::copy_n(payload, payload_len, output->begin() + 10);
    }
    write_le16(&(*output)[18], crc16_ccitt_false(output->data(), 18));
    return true;
}

Payload encode_scalar_uint32(
    SensorKind sensor_kind,
    std::uint32_t value,
    std::uint8_t quality_flags,
    UnitCode unit_code) {
    Payload payload{};
    payload[0] = static_cast<std::uint8_t>(sensor_kind);
    payload[1] = static_cast<std::uint8_t>(ValueEncoding::kUint32);
    write_le32(&payload[2], value);
    payload[6] = quality_flags;
    payload[7] = static_cast<std::uint8_t>(unit_code);
    return payload;
}

bool encode_archangel_name(
    const char* name,
    std::size_t name_length,
    Payload* output) {
    constexpr std::size_t kMaximumNameLength = kPayloadSize - 1;
    if (name == nullptr || output == nullptr || name_length == 0 ||
        name_length > kMaximumNameLength) {
        return false;
    }

    output->fill(0);
    (*output)[0] = static_cast<std::uint8_t>(SensorKind::kArchangelName);
    std::copy_n(
        reinterpret_cast<const std::uint8_t*>(name),
        name_length,
        output->begin() + 1);
    return true;
}

}  // namespace stadtgeist
