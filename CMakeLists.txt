cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Required for the Raspberry Pi Pico VS Code extension.
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()

set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)

set(picoVscode
    ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake
)

if(EXISTS ${picoVscode})
    include(${picoVscode})
endif()

set(PICO_BOARD pico2 CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(composite_video C CXX ASM)

pico_sdk_init()

add_executable(composite_video
    firmware/main.c
    src/video_signal.c
)

pico_set_program_name(composite_video "composite_video")
pico_set_program_version(composite_video "0.1")

pico_enable_stdio_uart(composite_video 0)
pico_enable_stdio_usb(composite_video 1)

pico_generate_pio_header(
    composite_video
    ${CMAKE_CURRENT_LIST_DIR}/firmware/dac_writer.pio
)

target_link_libraries(composite_video
    pico_stdlib
    hardware_pio
    hardware_dma
)

target_include_directories(composite_video PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/src
    ${CMAKE_CURRENT_LIST_DIR}/firmware
    ${CMAKE_CURRENT_LIST_DIR}/helper
)

pico_add_extra_outputs(composite_video)