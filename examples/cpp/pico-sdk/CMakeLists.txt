# xelp C++ example, Raspberry Pi Pico SDK.
# PICO_SDK_PATH must point at the SDK; XELP_DIR at xelp (default: this checkout).
cmake_minimum_required(VERSION 3.13)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)
project(xelp_example C CXX ASM)
set(CMAKE_CXX_STANDARD 11)
pico_sdk_init()

set(XELP_DIR ${CMAKE_CURRENT_LIST_DIR}/../../.. CACHE PATH "xelp checkout")

add_executable(xelp_example platform.cpp commands.cpp ${XELP_DIR}/src/xelp.c)
target_include_directories(xelp_example PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${XELP_DIR}/src)
target_compile_options(xelp_example PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
target_link_libraries(xelp_example pico_stdlib)

# PORT: console on USB (1) or UART (0)
pico_enable_stdio_usb(xelp_example 1)
pico_enable_stdio_uart(xelp_example 0)

pico_add_extra_outputs(xelp_example)
