cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()

if(NOT DEFINED PICO_SDK_PATH)
    message(FATAL_ERROR
        "PICO_SDK_PATH is not set. Point it to Raspberry Pi pico-sdk 2.1 or newer.")
endif()

include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")

project(umweltfuhler C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

pico_sdk_init()

add_executable(umweltfuhler
    src/main.cpp
    src/protocol.cpp
)

target_include_directories(umweltfuhler PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/include"
    "${CMAKE_CURRENT_LIST_DIR}/src"
)

target_compile_definitions(umweltfuhler PRIVATE
    UMWELTFUHLER_FW_VERSION_MAJOR=0
    UMWELTFUHLER_FW_VERSION_MINOR=1
    UMWELTFUHLER_FW_VERSION_PATCH=0
    PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=1
)

target_link_libraries(umweltfuhler PRIVATE
    pico_stdlib
    pico_btstack_ble
    pico_btstack_cyw43
    pico_cyw43_arch_none
    pico_rand
    pico_unique_id
)

pico_btstack_make_gatt_header(
    umweltfuhler
    PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/src/umweltfuhler.gatt"
)

pico_enable_stdio_usb(umweltfuhler 1)
pico_enable_stdio_uart(umweltfuhler 0)
pico_add_extra_outputs(umweltfuhler)
