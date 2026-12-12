# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pimoroni_pico_plus2_rp2350 CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(picocalc-reversi C CXX ASM)

project(picocalc-reversi VERSION 2.0.20)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

set(SOURCES
    picocalc-reversi.c
    picocalc-reversi.h
    external/picocalc-gameboard/gameboard.c
    external/picocalc-gameboard/gameboard.h
    external/picocalc-gameboard/colors.c
    external/picocalc-gameboard/colors.h
    external/picocalc-gameboard/reversiboard.c
    external/picocalc-gameboard/checkerboard.c
    external/picocalc-gameboard/battleshipboard.c
    external/picocalc-text-starter/drivers/audio.c
    external/picocalc-text-starter/drivers/audio.h
    external/picocalc-text-starter/drivers/clib.c
    external/picocalc-text-starter/drivers/diskio.c
    external/picocalc-text-starter/drivers/display.c
    external/picocalc-text-starter/drivers/display.h
    external/picocalc-text-starter/drivers/filesystem.c
    external/picocalc-text-starter/drivers/filesystem.h
    external/picocalc-text-starter/drivers/font-5x10.c
    external/picocalc-text-starter/drivers/font-8x10.c
    external/picocalc-text-starter/drivers/font.h
    external/picocalc-text-starter/drivers/keyboard.c
    external/picocalc-text-starter/drivers/keyboard.h
    external/picocalc-text-starter/drivers/lcd.c
    external/picocalc-text-starter/drivers/lcd.h
    external/picocalc-text-starter/drivers/onboard_led.c
    external/picocalc-text-starter/drivers/onboard_led.h
    external/picocalc-text-starter/drivers/picocalc.c
    external/picocalc-text-starter/drivers/picocalc.h
    external/picocalc-text-starter/drivers/sdcard.c
    external/picocalc-text-starter/drivers/sdcard.h
    external/picocalc-text-starter/drivers/southbridge.c
    external/picocalc-text-starter/drivers/southbridge.h
)

if(PICO_BOARD STREQUAL "pico2" OR PICO_BOARD STREQUAL "pimoroni_pico_plus2_rp2350")
    list(APPEND SOURCES screenshot/lcdshot.c screenshot/lcdshot.h)
endif()

# ChaN's FatFs (http://elm-chan.org/fsw/ff/) for the SD card. The Pico SDK
# carries a copy for TinyUSB. ff.h includes "ffconf.h" from its own
# directory, so the sources are copied into the build tree beside our
# drivers/fatfs/ffconf.h rather than compiled in place (which would find
# TinyUSB's configuration).
set(FATFS_SRC ${PICO_SDK_PATH}/lib/tinyusb/lib/fatfs/source)
set(FATFS_DIR ${CMAKE_BINARY_DIR}/fatfs)
foreach(f ff.c ff.h ffunicode.c diskio.h)
    if (NOT EXISTS ${FATFS_SRC}/${f})
        message(FATAL_ERROR "FatFs ${f} not found in ${FATFS_SRC}")
    endif()
    configure_file(${FATFS_SRC}/${f} ${FATFS_DIR}/${f} COPYONLY)
endforeach()
configure_file(external/picocalc-text-starter/drivers/fatfs/ffconf.h ${FATFS_DIR}/ffconf.h COPYONLY)

add_library(fatfs STATIC
        ${FATFS_DIR}/ff.c
        ${FATFS_DIR}/ffunicode.c
        )
target_include_directories(fatfs PUBLIC ${FATFS_DIR})

# Add executable. Default name is the project name, version 0.1

add_executable(${PROJECT_NAME} ${SOURCES})

pico_set_program_name(${PROJECT_NAME} "Reversi for the PicoCalc")
pico_set_program_version(${PROJECT_NAME} "${PROJECT_VERSION}")

# Generate PIO header
pico_generate_pio_header(${PROJECT_NAME} ${CMAKE_CURRENT_LIST_DIR}/external/picocalc-text-starter/drivers/audio.pio)

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_enable_stdio_usb(${PROJECT_NAME} 1)

# Add the standard library to the build
target_link_libraries(${PROJECT_NAME}
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(${PROJECT_NAME} PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/screenshot
        ${CMAKE_CURRENT_LIST_DIR}/external/picocalc-shell
        ${CMAKE_CURRENT_LIST_DIR}/external/picocalc-gameboard
        ${CMAKE_CURRENT_LIST_DIR}/external/picocalc-text-starter/drivers
)

set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY ADDITIONAL_CLEAN_FILES
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.elf.map"
)

# set_target_properties(${PROJECT_NAME} PROPERTIES
#         OUTPUT_NAME "${PROJECT_NAME}-v${PROJECT_VERSION}"
# )

# The PicoCalc shell's clock, for file dates, is in the RP2350's always-on
# timer (POWMAN). The RP2040 has none, and its files are left undated.
if (TARGET hardware_powman)
    target_link_libraries(${PROJECT_NAME} hardware_powman)
endif()
MESSAGE( STATUS "cmake current list dir: ${CMAKE_CURRENT_LIST_DIR}" )

# Add any user requested libraries
target_link_libraries(${PROJECT_NAME}
        fatfs
        pico_printf
        pico_float
        pico_status_led
        pico_rand
        hardware_gpio
        hardware_i2c
        hardware_spi
        hardware_pio
        hardware_clocks
        )

pico_add_extra_outputs(${PROJECT_NAME})
