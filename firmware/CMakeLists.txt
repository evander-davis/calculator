cmake_minimum_required(VERSION 3.20)

if(NOT PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}" CACHE PATH "Pico SDK directory")
endif()
if(NOT PICO_SDK_PATH)
    message(FATAL_ERROR "Set PICO_SDK_PATH to the Pico SDK directory, for example C:/tmp/pico-sdk")
endif()

set(PICO_BOARD seeed_xiao_rp2350 CACHE STRING "Pico board")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE MinSizeRel CACHE STRING "Build type" FORCE)
endif()

include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")

project(calc_tether_firmware C CXX ASM)

pico_sdk_init()

option(CALC_USE_FLOAT "Use lower precision float math instead of double" OFF)
option(CALC_FIRMWARE_LTO "Optimize firmware across translation units" ON)
option(CALC_USE_GUARDED_DCP "Accelerate normal RP2350 double arithmetic with IEEE fallbacks" ON)

set(CALCULATOR_CORE_SOURCES
    ../src/core/calculator.cpp
    ../src/core/evaluator.cpp
    ../src/core/distributions.cpp
    ../src/core/integration.cpp
    ../src/core/differentiation.cpp
    ../src/core/extrema.cpp
    ../src/core/graph.cpp
    ../src/core/renderer.cpp
    ../src/core/statistics.cpp
    ../src/core/number_format.cpp
)
add_executable(calc_tether tether_main.cpp ${CALCULATOR_CORE_SOURCES})

target_include_directories(calc_tether PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../include
)

target_compile_features(calc_tether PRIVATE cxx_std_17)

target_compile_options(calc_tether PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fstack-usage>
)

if(CALC_FIRMWARE_LTO)
    # Keep Pico SDK wrapper functions as normal objects. Whole-target LTO can
    # discard __wrap_* definitions before the linker's --wrap pass sees them.
    set_source_files_properties(${CALCULATOR_CORE_SOURCES} PROPERTIES COMPILE_OPTIONS "-flto")
    target_link_options(calc_tether PRIVATE -flto)
endif()
target_link_options(calc_tether PRIVATE -Wl,--print-memory-usage)

if(CALC_USE_FLOAT)
    target_compile_definitions(calc_tether PRIVATE CALC_USE_FLOAT=1)
endif()

target_compile_definitions(calc_tether PRIVATE
    PICO_CORE1_STACK_SIZE=0
    PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0
    PICO_STDIO_USB_DEFAULT_CRLF=0
)

target_link_libraries(calc_tether PRIVATE
    pico_stdlib
    pico_multicore
    pico_stdio_usb
)

# Pico's scientific functions and bare DCP operations flush subnormals. Use
# compiler libm, comparisons, and conversions to preserve the portable core's
# full range. Pico printf stays selected; core decimal formatting is independent
# of it and never allocates. Single-precision arithmetic still uses the Arm FPU.
pico_set_float_implementation(calc_tether compiler)
pico_set_double_implementation(calc_tether compiler)
if(CALC_USE_GUARDED_DCP AND PICO_RP2350 AND NOT PICO_RISCV AND NOT PICO_HARD_FLOAT_ABI)
    # AEABI arithmetic helpers use the base PCS; this adapter is compiled with
    # the RP2350 SDK's default softfp ABI. Other ABIs retain compiler math only.
    target_sources(calc_tether PRIVATE dcp_math.cpp dcp_raw.S)
    target_include_directories(calc_tether PRIVATE "${PICO_SDK_PATH}/src/rp2_common/pico_double")
    target_link_libraries(calc_tether PRIVATE pico_double_headers hardware_dcp)
    foreach(operation __aeabi_dadd __aeabi_dsub __aeabi_drsub __aeabi_dmul __aeabi_ddiv sqrt)
        target_link_options(calc_tether PRIVATE "LINKER:--wrap=${operation}")
    endforeach()
endif()

pico_enable_stdio_usb(calc_tether 1)
pico_enable_stdio_uart(calc_tether 0)
pico_add_extra_outputs(calc_tether)
