#!/bin/sh
# Build the same Lua 5.4.7 and portable firmware used by host tests.
set -eu
cd "$(dirname "$0")/../../.."
test -f tools/lua/src/lua.h || {
  echo "Download Lua 5.4.7 as in firmware/host-lua/README.md" >&2; exit 1;
}
command -v emcc >/dev/null || { echo "Activate Emscripten 3.1.74 first" >&2; exit 1; }
LUA=tools/lua/src
SOURCES=$(find "$LUA" -maxdepth 1 -name '*.c' ! -name lua.c ! -name luac.c | sort)
emcc -std=c99 -O2 -DTACMAG_WITH_LUA \
  -I"$LUA" -Ifirmware/host-lua -Ifirmware/host-sim -Ifirmware/common \
  -Ifirmware/rp2354-master -Ifirmware/ch32v203-node \
  simulator/studio/runtime/bridge.c $SOURCES \
  firmware/host-lua/tacmag_lua_host.c firmware/host-lua/tacmag_app_store.c \
  firmware/host-sim/tacmag_mesh_sim.c firmware/common/tacmag_protocol.c \
  firmware/rp2354-master/tacmag_master.c firmware/rp2354-master/tacmag_lua.c \
  firmware/rp2354-master/tacmag_app_package.c firmware/ch32v203-node/tacmag_node.c \
  firmware/ch32v203-node/tacmag_light.c \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web,worker,node \
  -sEXPORTED_FUNCTIONS='["_studio_reset","_studio_add","_studio_remove","_studio_step","_studio_touch","_studio_led","_studio_shape_count","_studio_log","_studio_error","_studio_package_ptr","_studio_package_size","_studio_run","_malloc","_free"]' \
  -sEXPORTED_RUNTIME_METHODS='["cwrap","UTF8ToString"]' \
  -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=16777216 -sSTACK_SIZE=524288 \
  -sFILESYSTEM=0 --no-entry -o simulator/studio/runtime/tacmag-runtime.mjs

# Normalize generated JS whitespace and binary file mode.
sed -i 's/[[:blank:]]*$//' simulator/studio/runtime/tacmag-runtime.mjs
chmod 644 simulator/studio/runtime/tacmag-runtime.wasm
