#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstdio>
#include <cstring>

#include "btstack.h"
#include "pico/btstack_cyw43.h"
#include "pico/cyw43_arch.h"
#include "pico/rand.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"

#include "umweltfuhler.h"
#include "umweltfuhler/protocol.h"

#ifndef UMWELTFUHLER_FW_VERSION_MAJOR
#define UMWELTFUHLER_FW_VERSION_MAJOR 0
#endif
#ifndef UMWELTFUHLER_FW_VERSION_MINOR
#define UMWELTFUHLER_FW_VERSION_MINOR 0
#endif
#ifndef UMWELTFUHLER_FW_VERSION_PATCH
#define UMWELTFUHLER_FW_VERSION_PATCH 0
#endif

namespace {

constexpr std::uint16_t kDefaultTelemetryIntervalMs = 30000;
constexpr std::uint16_t kMinimumTelemetryIntervalMs = 20;
constexpr std::uint16_t kMaximumTelemetryIntervalMs = 60000;
constexpr std::uint32_t kStatusIntervalMs = 5000;
constexpr std::uint8_t kIdentityVersion = 1;
constexpr std::uint8_t kIdentitySize = 20;
constexpr std::uint16_t kCapabilities = 0x0007;
constexpr std::uint8_t kStatusVersion = 1;

constexpr std::uint8_t kControlSetInterval = 0x01;
constexpr std::uint8_t kControlSampleNow = 0x02;
constexpr std::uint8_t kControlPause = 0x03;
constexpr std::uint8_t kControlResume = 0x04;

constexpr std::uint8_t kPendingTelemetry = 1u << 0;
constexpr std::uint8_t kPendingStatus = 1u << 1;

constexpr std::array<const char*, 4> kArchangelNames = {
    "Michael",
    "Gabriel",
    "Raphael",
    "Uriel",
};

static_assert(PICO_UNIQUE_BOARD_ID_SIZE_BYTES == 8);

// UUID bytes in Bluetooth advertising order (least-significant octet first).
constexpr std::array<std::uint8_t, 16> kServiceUuidAdvertising = {
    0x00, 0x00, 0xd1, 0xc0, 0x2a, 0x2d, 0x1b, 0xa3,
    0x2e, 0x4b, 0x74, 0x7c, 0x00, 0x10, 0x3a, 0x8f,
};

std::array<std::uint8_t, kIdentitySize> identity{};
std::array<std::uint8_t, 30> advertising_data{};
std::array<char, 8> short_name{};

hci_con_handle_t connection_handle = HCI_CON_HANDLE_INVALID;
bool telemetry_notifications_enabled = false;
bool status_notifications_enabled = false;
bool transmission_paused = false;
bool can_send_now_requested = false;
std::uint8_t pending_notifications = 0;
std::uint8_t last_control_result = 0;
std::uint16_t telemetry_interval_ms = kDefaultTelemetryIntervalMs;
std::uint16_t sequence = 0;
std::uint16_t local_drop_count = 0;
std::size_t current_archangel_index = 0;
bool archangel_selected = false;

btstack_timer_source_t telemetry_timer{};
btstack_timer_source_t status_timer{};
btstack_packet_callback_registration_t hci_event_callback_registration{};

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

std::uint32_t uptime_ms() {
    return static_cast<std::uint32_t>(to_ms_since_boot(get_absolute_time()));
}

void initialise_identity() {
    pico_unique_board_id_t board_id{};
    pico_get_unique_board_id(&board_id);

    identity.fill(0);
    identity[0] = kIdentityVersion;
    identity[1] = kIdentitySize;
    std::copy_n(board_id.id, PICO_UNIQUE_BOARD_ID_SIZE_BYTES, identity.begin() + 2);
    write_le16(&identity[10], kCapabilities);
    identity[12] = UMWELTFUHLER_FW_VERSION_MAJOR;
    identity[13] = UMWELTFUHLER_FW_VERSION_MINOR;
    identity[14] = UMWELTFUHLER_FW_VERSION_PATCH;
    write_le32(&identity[16], get_rand_32());

    std::snprintf(
        short_name.data(),
        short_name.size(),
        "AO-%02X%02X",
        board_id.id[PICO_UNIQUE_BOARD_ID_SIZE_BYTES - 2],
        board_id.id[PICO_UNIQUE_BOARD_ID_SIZE_BYTES - 1]);
}

void initialise_advertising_data() {
    std::size_t index = 0;
    advertising_data[index++] = 0x02;
    advertising_data[index++] = BLUETOOTH_DATA_TYPE_FLAGS;
    advertising_data[index++] = 0x06;

    advertising_data[index++] = 0x11;
    advertising_data[index++] =
        BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS;
    std::copy(
        kServiceUuidAdvertising.begin(),
        kServiceUuidAdvertising.end(),
        advertising_data.begin() + static_cast<std::ptrdiff_t>(index));
    index += kServiceUuidAdvertising.size();

    advertising_data[index++] = 0x08;
    advertising_data[index++] = BLUETOOTH_DATA_TYPE_SHORTENED_LOCAL_NAME;
    std::copy_n(
        reinterpret_cast<const std::uint8_t*>(short_name.data()),
        7,
        advertising_data.begin() + static_cast<std::ptrdiff_t>(index));
}

void start_advertising() {
    bd_addr_t null_address{};
    constexpr std::uint16_t kAdvertisingInterval = 160;  // 100 ms in 0.625 ms units.
    gap_advertisements_set_params(
        kAdvertisingInterval,
        kAdvertisingInterval,
        0,
        0,
        null_address,
        0x07,
        0x00);
    gap_advertisements_set_data(
        static_cast<std::uint8_t>(advertising_data.size()),
        advertising_data.data());
    gap_advertisements_enable(1);
    std::printf("advertising name=%s\n", short_name.data());
}

stadtgeist::Payload make_status_payload() {
    stadtgeist::Payload payload{};
    payload[0] = kStatusVersion;
    payload[1] =
        (connection_handle != HCI_CON_HANDLE_INVALID ? 1u : 0u) |
        (telemetry_notifications_enabled ? 1u << 1 : 0u) |
        (status_notifications_enabled ? 1u << 2 : 0u) |
        (transmission_paused ? 1u << 3 : 0u);
    write_le16(&payload[2], telemetry_interval_ms);
    write_le16(&payload[4], local_drop_count);
    payload[6] = last_control_result;
    return payload;
}

stadtgeist::CompactFrame make_status_frame(std::uint16_t frame_sequence) {
    const auto payload = make_status_payload();
    stadtgeist::CompactFrame frame{};
    stadtgeist::encode_compact_frame(
        stadtgeist::MessageType::kStatus,
        stadtgeist::kFrameFlagValid,
        frame_sequence,
        uptime_ms(),
        payload.data(),
        static_cast<std::uint8_t>(payload.size()),
        &frame);
    return frame;
}

void request_can_send_now() {
    if (connection_handle == HCI_CON_HANDLE_INVALID || can_send_now_requested ||
        pending_notifications == 0) {
        return;
    }
    can_send_now_requested = true;
    att_server_request_can_send_now_event(connection_handle);
}

void queue_telemetry() {
    if (!telemetry_notifications_enabled ||
        connection_handle == HCI_CON_HANDLE_INVALID) {
        return;
    }
    if ((pending_notifications & kPendingTelemetry) != 0) {
        ++local_drop_count;
    }
    pending_notifications |= kPendingTelemetry;
    request_can_send_now();
}

void queue_status() {
    if (!status_notifications_enabled ||
        connection_handle == HCI_CON_HANDLE_INVALID) {
        return;
    }
    pending_notifications |= kPendingStatus;
    request_can_send_now();
}

const char* select_next_archangel() {
    if (!archangel_selected) {
        current_archangel_index = get_rand_32() % kArchangelNames.size();
        archangel_selected = true;
    } else {
        const std::size_t offset =
            1 + (get_rand_32() % (kArchangelNames.size() - 1));
        current_archangel_index =
            (current_archangel_index + offset) % kArchangelNames.size();
    }
    return kArchangelNames[current_archangel_index];
}

void send_pending_notification() {
    can_send_now_requested = false;

    if ((pending_notifications & kPendingTelemetry) != 0 &&
        telemetry_notifications_enabled) {
        pending_notifications &= static_cast<std::uint8_t>(~kPendingTelemetry);
        const char* archangel_name = select_next_archangel();
        stadtgeist::Payload payload{};
        const bool encoded = stadtgeist::encode_archangel_name(
            archangel_name,
            std::strlen(archangel_name),
            &payload);
        if (!encoded) {
            ++local_drop_count;
            request_can_send_now();
            return;
        }
        stadtgeist::CompactFrame frame{};
        stadtgeist::encode_compact_frame(
            stadtgeist::MessageType::kTelemetry,
            stadtgeist::kFrameFlagValid,
            sequence,
            uptime_ms(),
            payload.data(),
            static_cast<std::uint8_t>(payload.size()),
            &frame);
        if (att_server_notify(
                connection_handle,
                ATT_CHARACTERISTIC_8F3A1002_7C74_4B2E_A31B_2D2AC0D10000_01_VALUE_HANDLE,
                frame.data(),
                static_cast<std::uint16_t>(frame.size())) == ERROR_CODE_SUCCESS) {
            std::printf(
                "telemetry archangel=%s sequence=%" PRIu16 "\n",
                archangel_name,
                sequence);
            ++sequence;
        } else {
            ++local_drop_count;
        }
    } else if ((pending_notifications & kPendingStatus) != 0 &&
               status_notifications_enabled) {
        pending_notifications &= static_cast<std::uint8_t>(~kPendingStatus);
        auto frame = make_status_frame(sequence);
        if (att_server_notify(
                connection_handle,
                ATT_CHARACTERISTIC_8F3A1003_7C74_4B2E_A31B_2D2AC0D10000_01_VALUE_HANDLE,
                frame.data(),
                static_cast<std::uint16_t>(frame.size())) == ERROR_CODE_SUCCESS) {
            ++sequence;
        } else {
            ++local_drop_count;
        }
    } else {
        pending_notifications = 0;
    }

    request_can_send_now();
}

void telemetry_timer_handler(btstack_timer_source_t* timer) {
    if (!transmission_paused) {
        queue_telemetry();
    }
    btstack_run_loop_set_timer(timer, telemetry_interval_ms);
    btstack_run_loop_add_timer(timer);
}

void status_timer_handler(btstack_timer_source_t* timer) {
    queue_status();
    btstack_run_loop_set_timer(timer, kStatusIntervalMs);
    btstack_run_loop_add_timer(timer);
}

void reschedule_telemetry_timer() {
    btstack_run_loop_remove_timer(&telemetry_timer);
    btstack_run_loop_set_timer(&telemetry_timer, telemetry_interval_ms);
    btstack_run_loop_add_timer(&telemetry_timer);
}

std::uint16_t att_read_callback(
    hci_con_handle_t,
    std::uint16_t attribute_handle,
    std::uint16_t offset,
    std::uint8_t* buffer,
    std::uint16_t buffer_size) {
    if (attribute_handle ==
        ATT_CHARACTERISTIC_8F3A1001_7C74_4B2E_A31B_2D2AC0D10000_01_VALUE_HANDLE) {
        return att_read_callback_handle_blob(
            identity.data(),
            static_cast<std::uint16_t>(identity.size()),
            offset,
            buffer,
            buffer_size);
    }
    if (attribute_handle ==
        ATT_CHARACTERISTIC_8F3A1003_7C74_4B2E_A31B_2D2AC0D10000_01_VALUE_HANDLE) {
        const auto frame = make_status_frame(sequence);
        return att_read_callback_handle_blob(
            frame.data(),
            static_cast<std::uint16_t>(frame.size()),
            offset,
            buffer,
            buffer_size);
    }
    return 0;
}

int handle_control_write(
    const std::uint8_t* buffer,
    std::uint16_t buffer_size) {
    if (buffer_size < 1) {
        return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
    }

    switch (buffer[0]) {
        case kControlSetInterval: {
            if (buffer_size != 3) {
                return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
            }
            const auto requested_interval =
                static_cast<std::uint16_t>(buffer[1]) |
                static_cast<std::uint16_t>(buffer[2] << 8);
            if (requested_interval < kMinimumTelemetryIntervalMs ||
                requested_interval > kMaximumTelemetryIntervalMs) {
                return ATT_ERROR_VALUE_NOT_ALLOWED;
            }
            telemetry_interval_ms = requested_interval;
            reschedule_telemetry_timer();
            break;
        }
        case kControlSampleNow:
            if (buffer_size != 1) {
                return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
            }
            queue_telemetry();
            break;
        case kControlPause:
            if (buffer_size != 1) {
                return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
            }
            transmission_paused = true;
            break;
        case kControlResume:
            if (buffer_size != 1) {
                return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
            }
            transmission_paused = false;
            break;
        default:
            return ATT_ERROR_VALUE_NOT_ALLOWED;
    }

    last_control_result = buffer[0];
    queue_status();
    return 0;
}

int att_write_callback(
    hci_con_handle_t write_connection_handle,
    std::uint16_t attribute_handle,
    std::uint16_t transaction_mode,
    std::uint16_t offset,
    std::uint8_t* buffer,
    std::uint16_t buffer_size) {
    if (transaction_mode != ATT_TRANSACTION_MODE_NONE || offset != 0) {
        return ATT_ERROR_REQUEST_NOT_SUPPORTED;
    }

    if (attribute_handle ==
        ATT_CHARACTERISTIC_8F3A1002_7C74_4B2E_A31B_2D2AC0D10000_01_CLIENT_CONFIGURATION_HANDLE) {
        if (buffer_size != 2) {
            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        }
        telemetry_notifications_enabled =
            little_endian_read_16(buffer, 0) ==
            GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION;
        connection_handle = write_connection_handle;
        if (telemetry_notifications_enabled) {
            reschedule_telemetry_timer();
            queue_telemetry();
        }
        return 0;
    }

    if (attribute_handle ==
        ATT_CHARACTERISTIC_8F3A1003_7C74_4B2E_A31B_2D2AC0D10000_01_CLIENT_CONFIGURATION_HANDLE) {
        if (buffer_size != 2) {
            return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        }
        status_notifications_enabled =
            little_endian_read_16(buffer, 0) ==
            GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION;
        connection_handle = write_connection_handle;
        if (status_notifications_enabled) {
            queue_status();
        }
        return 0;
    }

    if (attribute_handle ==
        ATT_CHARACTERISTIC_8F3A1004_7C74_4B2E_A31B_2D2AC0D10000_01_VALUE_HANDLE) {
        connection_handle = write_connection_handle;
        return handle_control_write(buffer, buffer_size);
    }

    return ATT_ERROR_WRITE_NOT_PERMITTED;
}

void packet_handler(
    std::uint8_t packet_type,
    std::uint16_t,
    std::uint8_t* packet,
    std::uint16_t) {
    if (packet_type != HCI_EVENT_PACKET) {
        return;
    }

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) {
                bd_addr_t local_address{};
                gap_local_bd_addr(local_address);
                std::printf(
                    "btstack ready address=%s boot_nonce=%08" PRIx32 "\n",
                    bd_addr_to_str(local_address),
                    little_endian_read_32(identity.data(), 16));
                start_advertising();
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            connection_handle = HCI_CON_HANDLE_INVALID;
            telemetry_notifications_enabled = false;
            status_notifications_enabled = false;
            can_send_now_requested = false;
            pending_notifications = 0;
            std::printf("disconnected; restarting advertising\n");
            start_advertising();
            break;
        case ATT_EVENT_CAN_SEND_NOW:
            send_pending_notification();
            break;
        default:
            break;
    }
}

}  // namespace

int main() {
    stdio_init_all();
    sleep_ms(100);
    initialise_identity();
    initialise_advertising_data();

    if (cyw43_arch_init() != 0) {
        std::printf("cyw43 init failed\n");
        return 1;
    }

    l2cap_init();
    sm_init();
    att_server_init(profile_data, att_read_callback, att_write_callback);

    hci_event_callback_registration.callback = &packet_handler;
    hci_add_event_handler(&hci_event_callback_registration);
    att_server_register_packet_handler(packet_handler);

    telemetry_timer.process = &telemetry_timer_handler;
    btstack_run_loop_set_timer(&telemetry_timer, telemetry_interval_ms);
    btstack_run_loop_add_timer(&telemetry_timer);

    status_timer.process = &status_timer_handler;
    btstack_run_loop_set_timer(&status_timer, kStatusIntervalMs);
    btstack_run_loop_add_timer(&status_timer);

    hci_power_control(HCI_POWER_ON);

    while (true) {
        async_context_poll(cyw43_arch_async_context());
        async_context_wait_for_work_until(
            cyw43_arch_async_context(),
            at_the_end_of_time);
    }
}
