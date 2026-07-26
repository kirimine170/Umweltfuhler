#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

#include "umweltfuhler/protocol.h"

namespace {

void test_crc_reference() {
    constexpr std::array<std::uint8_t, 9> input = {
        '1', '2', '3', '4', '5', '6', '7', '8', '9',
    };
    assert(stadtgeist::crc16_ccitt_false(input.data(), input.size()) == 0x29b1);
}

void test_golden_counter_frame() {
    const auto payload = stadtgeist::encode_scalar_uint32(
        stadtgeist::SensorKind::kCounter,
        0x12345678,
        stadtgeist::kQualityFlagValid,
        stadtgeist::UnitCode::kCount);
    stadtgeist::CompactFrame frame{};
    assert(stadtgeist::encode_compact_frame(
        stadtgeist::MessageType::kTelemetry,
        stadtgeist::kFrameFlagValid,
        42,
        123456,
        payload.data(),
        static_cast<std::uint8_t>(payload.size()),
        &frame));

    constexpr stadtgeist::CompactFrame expected = {
        0x01, 0x10, 0x01, 0x2a, 0x00, 0x40, 0xe2, 0x01, 0x00, 0x08,
        0x01, 0x02, 0x78, 0x56, 0x34, 0x12, 0x01, 0x01, 0xa8, 0x1f,
    };
    assert(frame == expected);
}

void test_golden_archangel_frame() {
    stadtgeist::Payload payload{};
    assert(stadtgeist::encode_archangel_name("Michael", 7, &payload));

    constexpr stadtgeist::Payload expected_payload = {
        0x02, 'M', 'i', 'c', 'h', 'a', 'e', 'l',
    };
    assert(payload == expected_payload);

    stadtgeist::CompactFrame frame{};
    assert(stadtgeist::encode_compact_frame(
        stadtgeist::MessageType::kTelemetry,
        stadtgeist::kFrameFlagValid,
        42,
        123456,
        payload.data(),
        static_cast<std::uint8_t>(payload.size()),
        &frame));

    constexpr stadtgeist::CompactFrame expected = {
        0x01, 0x10, 0x01, 0x2a, 0x00, 0x40, 0xe2, 0x01, 0x00, 0x08,
        0x02, 0x4d, 0x69, 0x63, 0x68, 0x61, 0x65, 0x6c, 0xf1, 0x31,
    };
    assert(frame == expected);
}

void test_rejects_invalid_archangel_name() {
    stadtgeist::Payload payload{};
    assert(!stadtgeist::encode_archangel_name("", 0, &payload));
    assert(!stadtgeist::encode_archangel_name("Metatron", 8, &payload));
    assert(!stadtgeist::encode_archangel_name(nullptr, 7, &payload));
    assert(!stadtgeist::encode_archangel_name("Michael", 7, nullptr));
}

void test_rejects_oversized_payload() {
    std::array<std::uint8_t, 9> payload{};
    stadtgeist::CompactFrame frame{};
    assert(!stadtgeist::encode_compact_frame(
        stadtgeist::MessageType::kTelemetry,
        0,
        0,
        0,
        payload.data(),
        static_cast<std::uint8_t>(payload.size()),
        &frame));
}

}  // namespace

int main() {
    test_crc_reference();
    test_golden_counter_frame();
    test_golden_archangel_frame();
    test_rejects_invalid_archangel_name();
    test_rejects_oversized_payload();
    std::cout << "protocol tests passed\n";
}
