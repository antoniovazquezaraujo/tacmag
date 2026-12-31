# TacMag maestro RP2354 / Pico 2 (RP2350, Cortex-M33).
# Ver README.md para instalar SDK/toolchain en tools/ y compilar.
cmake_minimum_required(VERSION 3.13)

# Raiz del repo: firmware/rp2354-master/pico -> ../../..
get_filename_component(TACMAG_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

# Pico SDK oficial en tools/pico-sdk salvo que PICO_SDK_PATH diga otra cosa.
if(NOT PICO_SDK_PATH)
    if(DEFINED ENV{PICO_SDK_PATH})
        set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
    else()
        set(PICO_SDK_PATH "${TACMAG_ROOT}/tools/pico-sdk")
    endif()
endif()
# Toolchain Arm en tools/arm-gcc/bin salvo PICO_TOOLCHAIN_PATH/PATH.
if(NOT DEFINED ENV{PICO_TOOLCHAIN_PATH} AND
   EXISTS "${TACMAG_ROOT}/tools/arm-gcc/bin/arm-none-eabi-gcc")
    set(ENV{PICO_TOOLCHAIN_PATH} "${TACMAG_ROOT}/tools/arm-gcc/bin")
endif()

set(PICO_BOARD pico2 CACHE STRING "Board type")
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(tacmag_master_pico C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

# --- Lua 5.4.7 vendorizado en tools/lua/src ---
# Solo core + librerias que el sandbox del binding abre
# (base/table/string/math). Fuera: lua.c/luac.c (programas),
# linit.c (abre todo), liolib/loslib/ldblib/loadlib/lcorolib/
# lutf8lib (sin os/io/debug/package en el sandbox).
set(LUA_SRC "${TACMAG_ROOT}/tools/lua/src")
set(LUA_SOURCES
    ${LUA_SRC}/lapi.c ${LUA_SRC}/lauxlib.c ${LUA_SRC}/lbaselib.c
    ${LUA_SRC}/lcode.c ${LUA_SRC}/lctype.c ${LUA_SRC}/ldebug.c
    ${LUA_SRC}/ldo.c ${LUA_SRC}/ldump.c ${LUA_SRC}/lfunc.c
    ${LUA_SRC}/lgc.c ${LUA_SRC}/llex.c ${LUA_SRC}/lmathlib.c
    ${LUA_SRC}/lmem.c ${LUA_SRC}/lobject.c ${LUA_SRC}/lopcodes.c
    ${LUA_SRC}/lparser.c ${LUA_SRC}/lstate.c ${LUA_SRC}/lstring.c
    ${LUA_SRC}/lstrlib.c ${LUA_SRC}/ltable.c ${LUA_SRC}/ltablib.c
    ${LUA_SRC}/ltm.c ${LUA_SRC}/lundump.c ${LUA_SRC}/lvm.c
    ${LUA_SRC}/lzio.c
)
# Sin LUA_32BITS a proposito: luaconf.h lo define a 0 y los id de
# nodo son u32; con enteros Lua de 32 bits un id > 2^31 se veria
# negativo en las apps. El RP2350 tiene coprocesador double (DCP)
# y RAM de sobra (520 KB); el coste es algo de flash.

add_executable(tacmag_master
    main.c
    ../tacmag_files.c
    ../tacmag_master.c
    ../tacmag_lua.c
    ../tacmag_app_package.c
    ../../common/tacmag_protocol.c
    ${LUA_SOURCES}
)

pico_generate_pio_header(tacmag_master ${CMAKE_CURRENT_LIST_DIR}/tacmag.pio)

target_include_directories(tacmag_master PRIVATE
    ..
    ../../common
    ${LUA_SRC}
)

target_compile_definitions(tacmag_master PRIVATE TACMAG_WITH_LUA PICO_STACK_SIZE=32768)
# Velocidad de enlace: 19200 por defecto (docs/actual/protocolo-v0.md).
# Probar 115200: ./build.sh -DTACMAG_LINK_BAUD=115200
if(TACMAG_LINK_BAUD)
    target_compile_definitions(tacmag_master PRIVATE
        TACMAG_LINK_BAUD=${TACMAG_LINK_BAUD})
endif()

target_compile_options(tacmag_master PRIVATE -Wall -Wextra)

target_link_libraries(tacmag_master
    pico_stdlib
    pico_unique_id
    hardware_adc
    hardware_clocks
    hardware_flash
    hardware_sync
    hardware_gpio
    hardware_irq
    hardware_pio
    m
)

# Consola por USB CDC; sin UART (los pines serie son los enlaces).
pico_enable_stdio_usb(tacmag_master 1)
pico_enable_stdio_uart(tacmag_master 0)

pico_add_extra_outputs(tacmag_master) # .uf2, .bin, .hex, .map

# Un solo núcleo. Reservar 32 KiB para la pila de Lua y las ISR fuera del heap.
file(READ "${PICO_SDK_PATH}/src/rp2_common/pico_crt0/rp2350/memmap_default.ld" layout)
string(REPLACE "LENGTH = 512k" "LENGTH = 480k" layout "${layout}")
string(REPLACE "0x20081000, LENGTH = 4k" "0x20078000, LENGTH = 32k" layout "${layout}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/master.ld" "${layout}
ASSERT(LENGTH(SCRATCH_Y) == 32k && LENGTH(RAM) == 480k, \"Unexpected SDK memory layout\")
")
pico_set_linker_script(tacmag_master "${CMAKE_CURRENT_BINARY_DIR}/master.ld")
option(TACMAG_APP_FLASH "Reservar los últimos 280 KiB de flash para aplicaciones" OFF)
if(TACMAG_APP_FLASH)
    target_compile_definitions(tacmag_master PRIVATE TACMAG_APP_FLASH=1)
    file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/master.ld" "ASSERT(__flash_binary_end <= ORIGIN(FLASH)+LENGTH(FLASH)-280k, \"Firmware overlaps app storage\")
")
endif()
